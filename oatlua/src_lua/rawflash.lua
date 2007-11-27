--------------------------------------------------------------------------------
-- Raw flash access. Keys have to be integers, values have to be strings,
-- but the mapping with adl_flhXxx() functions is direct, so communication
-- between C and ADL is seamless.
--------------------------------------------------------------------------------

rawflash = {
   load = function(h)
             return setmetatable({ __handle=h }, rawflash.metatable)
          end;
   create = function(h,n) 
               internal.flash_create(h,n)
               return rawflash.load(h)
            end ;
   metatable = { 
      __index = function(f,k)
                   local h=f.__handle
                   if k==nil then return internal.flash_reset(h, k)
                   else return internal.flash_get(h, k) end
                end;
      __newindex = function(f,k,v)
                      return internal.flash_set(f.__handle, k, v) 
                   end } }

   
