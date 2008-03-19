
local BEARER = { }
internal.bearers_methods = BEARER
proc.bearers = { }
internal.bearer_metatable.__newindex = internal.bearer_setopt

function internal.bearer_metatable.__index(b,k)
   return BEARER[k] or internal.bearer_getopt(b,k)
end

function wip.bearer_client(name, opts)
   opts = opts or { }

   -- Set PIN code and wait for WIND4
   if opts.pin then
      print "setting PIN code"
      internal.sim_init (opts.pin)
      wait("sim", "FULL_INIT")
      -- FIXME: ca altere la structure de l'utilisateur, c'est mal!
      opts.pin = nil
      print "SIM ready"
   end
   
   -- Open if not already there
   local b = proc.bearers[name] or internal.bearer_open(name)
   if type(b) ~= "userdata" then error(b) end
   -- Set initial options befroe starting
   for copt, val in pairs(opts) do 
      local r=internal.bearer_setopt(b, copt, val) 
      if r~=0 then error ("Invalid bearer option "..copt.."="..val) end
   end
   -- Check state: if I'm not disconnected, I barf
   local e = debug.getfenv(b)
   if e.state ~= "IP_DISCONNECTED" then 
      error ("Bearer in wrong state before start: "..e.state)
   end
   
   local r = internal.bearer_start(b)
   -- -27 == WIP_BERR_OK_INPROGRESS
   if r ~= 0 and r ~= -27 then error(r) end
   e.state = "CONNECTING"
   local _, ev = wait (name, {"IP_CONNECTED", "CONN_FAILED"})
   if ev ~= "IP_CONNECTED" then 
      e.state = "IP_DISCONNECTED"
      error "Bearer connection failure"
   end
   e.state = "IP_CONNECTED"
   return b
end

function wip.bearer_server(name, opts)

   local auth_table = opts.auth_table or error "No auth table"
   opts.auth_table = nil -- don't spoil the setOpts() loop

   -- Open if not already there
   local b = proc.bearers[name] or internal.bearer_open(name)
   if type(b) ~= "userdata" then error(b) end
   -- Set initial options befroe starting
   for copt, val in pairs(opts) do 
      local r=internal.bearer_setopt(b, copt, val) 
      if r~=0 then error ("Invalid bearer option "..copt.."="..val) end
   end
   -- Check state: if I'm not disconnected, I barf
   local e = debug.getfenv(b)
   if e.state ~= "IP_DISCONNECTED" then 
      error ("Bearer in wrong state before start_server: "..e.state)
   end
   e.auth_table = auth_table
   
   local r = internal.bearer_start_server(b)
   -- -27 == WIP_BERR_OK_INPROGRESS
   if r ~= 0 and r ~= -27 then error(r) end
   e.state = "LISTENING"
   return b
end

function BEARER:close()
   if debug.getfenv(self).state == "IP_CONNECTED" then 
      internal.bearer_stop(self)
      wait(self.name, "STOPPED")
   end
   internal.bearer_close(self)
end

