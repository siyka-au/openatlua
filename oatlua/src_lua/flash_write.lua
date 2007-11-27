--------------------------------------------------------------------------------
--                                                                            --
-- Lua tables automatically saved in flash - Copyright Wavecom S.A. (c) 2007  --
--                                                                            --
-- DISCLAIMER OF WARRANTY                                                     --
-- ======================                                                     --
-- This Software is provided free of charge on an 'as is' basis. No warranty  --
-- is given by Wavecom S.A. in relation to the Software of the uses to which  --
-- it may be put by you, the user, or its merchantability, fitness or         --
-- suitability for any particular purpose or conditions; and-or that the use  --
-- of the Software and all documentation relating thereto by the Licensee     --
-- will not infringe any third party copyright or other intellectual property --
-- rights. Wavecom S.A. shall furthermore be under no obligation              --
-- to provide support of any nature for the Software and the Documentation.   --
--                                                                            --
-- LIMIT OF LIABILITY                                                         --
-- ==================                                                         --
-- In no event shall Wavecom S.A. be liable for any loss or damages           --
-- whatsoever or howsoever caused arising directly or indirectly in           --
-- connection with this licence, the Software, its use or otherwise except to --
-- the extent that such liability may not be lawfully excluded.               --
-- Notwithstanding the generality of the foregoing, Wavecom S.A. expressly    --
-- excludes liability for indirect, special, incidental or consequential loss --
-- or damage which may arise in respect of the Software or its use, or in     --
-- respect of other equipment or property, or for loss of profit, business,   --
-- revenue, goodwill or anticipated savings.                                  --
--                                                                            --
--------------------------------------------------------------------------------

local LOOKUP_IDX      = 0
local SPARSE_FREE     = 1
local FREE_FROM       = 2
local FIRST_REAL_CELL = 3

------------------------------------------------------------------------------
--  Function   :  serialize()                                               --
------------------------------------------------------------------------------
--  Object :                                                                --
-- Take a value, and return the source of a chunk which generates it.       --
-- It accepts:                                                              --
--  * strings, integers, booleans, nil                                      --
--  * functions, provided that they don't depend on an external local       --
--    variables                                                             --
--  * tables whose keys and values are accepted by [serialize()]. Tables    --
--    can have circular references, which will be handled smartly.          --
--                                                                          --
--  Return :  A string that can be fed to [loadstring], and will then       --
--    Generate an object structurally identical to the one serialized.      --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- c                  | x |   |   | Object to serialize.                    --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
-- FIXME: functions are expensive in RAM, and this implementation creates
-- way too many of them. Replace dispatches to functions with switches.
function serialize (x)

   ---------------------------------------------------------------------------
   -- [cache] keeps table->varname association, so that shared and circular
   --         references are handled correctly
   -- [acc]   keeps lines of code generated.
   -- [gensym_idx] is the index of the last generated variable.
   ---------------------------------------------------------------------------
   local cache, acc, gensym_idx = { }, { }, 0
   
   ---------------------------------------------------------------------------
   -- Serialize a value, dispatching by data type. Recursive on tables.
   ---------------------------------------------------------------------------
   local function parse (x)
      local t = type(x)
      if     t=="number"   then return tostring(x)
      elseif t=="string"   then return string.format("%q", x)
      elseif t=="boolean"  then return x and "true" or "false"
      elseif t=="function" then
         return string.format ("loadstring(%q,'@flash')", string.dump (x))
      elseif t=="table" then
         if cache [x] then return cache[x] end
         gensym_idx=gensym_idx+1
         local st = "v"..gensym_idx
         cache [x] = st
         table.insert (acc, st.."={}\n")
         for k, v in pairs(x) do
            table.insert(acc, st.."["..parse(k).."]="..parse(v).."\n")
         end
         return st
      else
         error ("Type "..t.." can't be serialised")
      end
   end

   ---------------------------------------------------------------------------
   -- Perform serialization.
   ---------------------------------------------------------------------------
   local r = parse (x)

   -- FIXME there should be an optimization for functions at toplevel

   ---------------------------------------------------------------------------
   -- If not local variable is needed, return directly the result
   ---------------------------------------------------------------------------
   if gensym_idx == 0 then return "return " .. r end

   ---------------------------------------------------------------------------
   -- Collect all generated variables as a single piece of source.
   ---------------------------------------------------------------------------
   local local_decl = { }
   for i = 1, gensym_idx do local_decl[i] = "v"..i end
   table.insert(acc, 1, "local ".. table.concat(local_decl, ",").."\n")
   table.insert(acc, "\nreturn " .. r) 
   cache, local_decl, r = nil, nil, nil
   gc()
   return string.dump(loadbuffer (acc, "@flash", true))
end

------------------------------------------------------------------------------
--  Local function   : reserve_free_idx                                     --
------------------------------------------------------------------------------
--  Object :  Reserve and return a flash index currenlty free. Updates      --
--            free_idx both in RAM and in ROM.                              --
--                                                                          --
--  Return :  A free id in the flash object                                 --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
--  self              |   |   | x |  Structure representing a flash table   --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
local function reserve_free_idx (self)
   local i
   -- Create a new entry by recycling a sparse free index
   i = next(self.sparse_free_idx)
   if i then
      --trace("Found a sparse entry: "..i)
      self.sparse_free_idx[i] = nil
      -- save sparse_free_idx to flash
      internal.flash_set (self.handle, SPARSE_FREE, 
                          serialize (self.sparse_free_idx))
   else
      -- No sparse free idx: create a new entry with a brand new idx
      i = self.free_from
      --trace("No sparse entry -> free_from becomes "..i+1)
      if i > self.last_idx then error "No more free flash slots" end
      self.free_from = i+1
      internal.flash_set (self.handle, FREE_FROM, tostring (self.free_from))
   end
   return i
end

------------------------------------------------------------------------------
--  Local function   : reset()                                              --
------------------------------------------------------------------------------
--  Object : Suppress entry with key [k] from flash                         --
--  Return : -                                                              --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- self               |   |   | x |  a flash table                          --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function flash.reset (t, k)
   local self=t.__self
   --trace "Flash reset"
   local h, i = self.handle, self.lookup_table[k]
   if not i then return end -- Allready nil
   if i == self.free_from then
      ------------------------------------------------------------------------
      -- Suppress sparse free_idx entries on the right of the table
      -- [i] idx of the freed cell
      -- [j]..[i] free indexes, to be removed from [sparse_free_idx] and marked
      --          by changing [free_from]
      ------------------------------------------------------------------------
      local j=i-1; while self.sparse_free_idx[j-1] do j=j-1 end
      for n=j, self.free_from do self.sparse_free_idx[n] = nil end
      if j < i-1 then
         -- We removed some sparse free indexes --> update flash
         internal.flash_set (h, SPARSE_FREE, serialize (self.sparse_free_idx))
      end
      self.free_from = j
      internal.flash_set (h, FREE_FROM, tostring (self.free_from))
   else -- [i] becomes a sparse free index; update flash
      self.sparse_free_idx[i] = true 
      internal.flash_set (h, SPARSE_FREE, serialize (self.sparse_free_idx))
   end
   -- Remove the index from lookup
   self.lookup_table[k] = nil
   internal.flash_set (h, LOOKUP_IDX, serialize (self.lookup_table))
   -- Actually erase the cell from flash
   internal.flash_reset (i)
end

------------------------------------------------------------------------------
--  Local function   : set()                                                --
------------------------------------------------------------------------------
--  Object :  Associate value [v] to key [k] in a flash table.              --
--  Return :  -                                                             --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- self               |   |   | x |  a flash table                          --
-- k                  | x |   |   |  the key                                --
-- v                  | x |   |   |  the value                              --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function flash.set (t, k, v)
   local self=t.__self
   --trace "Flash set"
   assert (type (k) == "string" or type (k) == "number", "Invalid flash table key")
   if v == nil then return flash.reset (self, k) end
   ---------------------------------------------------------------------------
   -- v is not nil --> this is an actual set
   -- Serialization is done first, so that we don't touch the flash on
   -- serialization failure.
   ---------------------------------------------------------------------------
   local sv = serialize(v)
   local i  = self.lookup_table[k]
   --trace ("i = " .. tostring(i) .. ", k = " .. tostring(k))
   if not i then
      --trace "No i --> reserve_free_idx()"
      i = reserve_free_idx(self)
      --trace("i = "..i)
      self.lookup_table[k] = i
      internal.flash_set (self.handle, LOOKUP_IDX, 
                          serialize (self.lookup_table))
   end
   --trace("i = "..i)
   internal.flash_set (self.handle, i, sv)
end

assert(flash, "flash_read mmust be loaded before flash_write!")
internal.flash_metatable.__newindex = flash.set

------------------------------------------------------------------------------
--  Function  : flash.collect()                                             --
------------------------------------------------------------------------------
--  Object : Removes any hole in the table's lookup, thus saving FLASH and  --
--           RAM memory                                                     --
--                                                                          --
--  Design hints: Works in two passes.                                      --
--                                                                          --
--  * First pass: go through entries to count holes. Invariant: if there    --
--    are [n] holes between [free_from] and [i], then [j] points to the     --
--    [n]th occupied index.                                                 --
--                                                                          --
--  * 2nd pass: swap these [n] last elements with the [n] holes.            --
--                                                                          --
--  Return : -                                                              --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- self               |   |   | x |  a flash table                          --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function flash.collect (t)
   local self=t.__self
   error  "Not implemented"
   assert (not next(self.sparse_free_idx))
end

--done in flash_read
--internal.flash_metatable.__newindex = flash.set

------------------------------------------------------------------------------
--  Local function   : flash.create()                                       --
------------------------------------------------------------------------------
--  Object : Create a new empty flash table, with up to [nbcells] entries   --
--           (Defaults to 256). Fails if an object with this name already   --
--           exists.                                                        --
--                                                                          --
--  Return : The newly created flash table.                                 --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- handle             | x |   |   |  name of the ADL flash object           --
-- nbcells            | x |   |   |  max number of entries in the table.    --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function flash.create (handle, nbcell)
   if not nbcell then nbcell = 256 end
   local r = internal.flash_create (handle, nbcell + FIRST_REAL_CELL)
   if r ~= 0 then error "Object already existing" end
   local write = internal.flash_set
   write(handle, LOOKUP_IDX,  "return { }")
   write(handle, SPARSE_FREE, "return { }")
   write(handle, FREE_FROM,    tostring(FIRST_REAL_CELL))
   return flash.load (handle)
end

