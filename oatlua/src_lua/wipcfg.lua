local bearer_mt = { }

function bearer_mt.__newindex (b, opt, val)
   --set option
end

local function bearer_mt.__index (b, opt)
   --get option
end

function wip.bearer (name)
   local self = { name=name; ud=internal.bearer_create (name) }
   function self:start(opt)
      return internal.bearer_start (self.ud, opts)
      local _, e = wip.wait(ud.name, {"open", "error"})
      return e=="open"
   end
   function self:stop()
      return internal.bearer_stop (self.ud)
   end
   return setmetatable(self, bearer_mt)
end

function wip.stack:start()
end

function wip.stack:stop()
end

function stack_mt.__newindex()
end

function stack_mt.__index()
end

function 