LOCAL_ADDR        = "192.168.1.4"
PEER_ADDR         = "192.168.1.5"
LAST_LOADED_FILES = nil
BOOT              = nil

------------------------------------------------------------------------------
--  Local function   : loadboot()                                           --
------------------------------------------------------------------------------
--  Object :  load all the variables stored in flash table "wiplua.boot"    --
--            as global variables. It's called at boot time, and users can  --
--            call it again whenever they want.                             --
--                                                                          --
--  Design hint: The simplest way to traverse the table would have been to  --
--               reify it. However, this might prove memory hungry if a lot --
--               of big variables are stored in it, hence the use of the    --
--               private lookup table.                                      --
--                                                                          --
--  Return : the [boot] flash table.                                        --
------------------------------------------------------------------------------
function loadboot()
   local BOOT = flash.load "wiplua.boot"
   if BOOT then 
      for k, i in pairs (BOOT.__self.lookup_table) do
         rawset(_G, k, BOOT[k])
      end
      return BOOT
   else
      return flash.create "wiplua.boot"
   end
end

function save(...)
   if not BOOT then error "no boot flash object" end
   for _, name in ipairs{...} do 
      BOOT[name] = _G[name] 
   end
end

function l(...)
   local filenames = {...}
   if next(filenames) then 
      LAST_LOADED_FILES = filenames
      save 'LAST_LOADED_FILES'
   else 
      filenames = LAST_LOADED_FILES or { } 
   end
   if #filenames==1 and filenames[1]:find" " then
      local x=filenames[1]; filenames = { }
      for name in x:gmatch "([^ ]+)" do table.insert(filenames, name) end
   end
   local ftpcx, filech
   LAST_LOADED_FILES = filenames

   -----------------------------------------------------------------------------
   -- We want to be sure that we won't let a channel open, so we
   -- run the actual downlaod in a separate thread for error containment
   -----------------------------------------------------------------------------
   local function tryit ()
      ftpcx = wip.ftp_client (PEER_ADDR)--, {passive=true})
      for i=1, #filenames do
         local name = filenames[i]
         if not name:match "%.luac?$" then name=name..".lua" end
         print ("Loading "..name)      
         gc()
         filech = ftpcx:get (name)
         local func, msg = loadbuffer (filech:read"*ab", "@"..name, true)
         filech:close(); filech=nil
         if not func then error ("Can't compile: "..(msg or "???")) end
         -- close before last eval, in case the last eval wouldn't return
         if i==#filenames then 
            ftpcx:close(); ftpcx=nil
         end
         print "Loaded. Eval..."
         func()
      end
   end

   wait (run (tryit), "die")
   if filech then filech:close() end
   if ftpcx  then ftpcx:close()  end
   print ("Done. Lua VM uses "..gc().." bytes.")
end

sms       = { send        = internal.sms_send }
watchdog  = { sleep       = internal.watchdog_sleep;
              awake       = internal.watchdog_awake }
varispeed = { boost       = internal.varispeed_boost;
              standard    = internal.varispeed_standard;
              unsubscribe = internal.varispeed_unsubscribe }

function printf(...) return print(string.format(...)) end

do -- Load BOOT and run BOOT.main
   local r
   r, BOOT = pcall(loadboot)
   if r and BOOT then
      local main = BOOT.main
      --trace("type(main)=="..type(main))
      if type(main) == "function" then run(main)
      elseif type(main) == "table" then
         run(function() 
                for _,x in ipairs(main) do
                   if type(x) == "function" then x() end
                end
             end)
      end
   end
end
