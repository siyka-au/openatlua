flash = rawget(_G, "flash") or { }

local LOOKUP_IDX      = 0
local SPARSE_FREE     = 1
local FREE_FROM       = 2
-- local FIRST_REAL_CELL = 3

------------------------------------------------------------------------------
--  Local function   :  get()                                               --
------------------------------------------------------------------------------
--  Object : Retrieve an entry form a flash table                           --
--  Return : the value associated with the key                              --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- self               | x |   |   |  a flash table                          --
-- k                  | x |   |   |  the key                                --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function flash.get (t, k)
   local self = t.__self
   --trace "Flash get"
   assert (type (k) == "string" or type (k) == "number", "Invalid flash table key")
   local i = self.lookup_table[k]
   if not i then return nil end
   local src = internal.flash_get (self.handle, i)
   return loadstring(src)()
end

------------------------------------------------------------------------------
--  Local function   : reify()                                              --
------------------------------------------------------------------------------
--  Object :  Reify a table, i.e. generates a real table with the same keys --
--            and values as this flash table. The interest is that it       --
--            supports all table operators: #, next, etc. But it has to be  --
--            put entirely in RAM.                                          --
--                                                                          --
--  This is to be bound to the __call metamethod, i.e. the way fot the user --
--  to access the reified table of [x] is to do [x()].                      --
--                                                                          --
--  Return :  The reified table.                                            --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- seld               | x |   |   | a flash table                           --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function flash.reify (t)
   local self = t.__self
   local result = { }
   for k, i in pairs(self.lookup_table) do
      result[k] = loadstring(internal.flash_get(self.handle, i))()
   end
  return result
end

internal.flash_metatable = { __index = flash.get }

------------------------------------------------------------------------------
--  Function  :  flash.load()                                               --
------------------------------------------------------------------------------
--  Object : Create and return a proxy, which can be manipulated as a       --
--           normal table, but acts on a flash object and thus resists to   --
--           reboots.                                                       --
--  Return : The proxy.                                                     --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
--  h                 | x |   |   |  The name under which the table is      --
--                    |   |   |   |  registered in flash.                   --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function flash.load (h)
   local self = { handle = h }
   local x = internal.flash_get (h, LOOKUP_IDX) 
   if not x then return nil end
   self.lookup_table = loadstring(x)()
   x = internal.flash_get (h, SPARSE_FREE)
   self.sparse_free_idx = x and loadstring(x)() or error "Bad flash obj"
   x = internal.flash_get (h, FREE_FROM)
   self.free_from = x and tonumber(x) or  error "Bad flash obj"
   self.last_idx = internal.flash_get_nbcells (h)
   -- FIXME: I can probably get rid of 3 closures here!
   --local proxy_mt = { __self = self }
   --function proxy_mt.__index(_, key) return flash.get (self, key) end
   --function proxy_mt.__newindex(_, key, val) return flash.set (self, key, val) end
   --return setmetatable ({ }, proxy_mt)
   return setmetatable({ __self = self }, internal.flash_metatable)
end


