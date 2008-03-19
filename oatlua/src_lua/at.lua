--------------------------------------------------------------------------------
--                                                                            --
--  AT commands through Lua  -  Copyright Wavecom S.A. (c) 2007               --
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


------------------------------------------------------------------------------
-- By default, enable reporting of unsolicited as signals.
------------------------------------------------------------------------------
internal.at_signalunso(true)

------------------------------------------------------------------------------
-- function internal.evh_unso()
------------------------------------------------------------------------------
--  Object: parse an unsolicited AT event, and format it as a proper signal.
------------------------------------------------------------------------------

--[[ now handled directlly from C
function internal.evh_unso (rspid, dest, string)
   local event, arg = string:match "^\r\n%+([^:]+): (.-)\r\n$"
   if not event then 
      trace (string.format ("Warning: AT unsolicited format mismatch: %q", string))
   end
   return signal ("at", event, tonumber(arg) or arg)
end
]]


at = { }
setmetatable(at,at)
function at.__call(_, ...) return at.run(...) end

------------------------------------------------------------------------------
-- function at()
------------------------------------------------------------------------------
--  Object: run an arbitrary AT command
--  Return: a table of every lines generated as an answer to the command.
------------------------------------------------------------------------------
function at.run(fmt, ...)

   -- Wait for pending AT commands to terminate, then reserve my turn
   while proc.at_cmd_running do wait ("at", "done") end
   proc.at_cmd_running = true

   -- Perform call
   internal.at_cmd (string.format (fmt, ...))

   -- Collect results
   local result = { }
   repeat
      local _, event, _, _, resp = wait ("atresponse", { "intermediate", "final"})
      resp = resp:match "(.*)\r\n$" or resp
      --if #resp > 0 then table.insert (result, resp) end
      table.insert (result, resp)
   until event == "final"

   --if at.parsing_enabled then at.parse (result) end
         
   -- Release the reservation, signal other waiting commands.
   proc.at_cmd_running = false
   signal ("at", "done")
   return result
end

local at_handlers = { }
internal.at_handlers = at_handlers

-- Cut lines into separate arguments
function at.parse(result)
   for k=1, #result do
      local resp = result[k]
      local a, i = resp:match "^%+([^:]+):()"
      if not a then result[k] = resp:match"(.*)\r\n" or resp else
         local parsed_args = { a }
         repeat
            i=i+1 -- skip the space after ":", or "," between args
            local s = resp:sub(i,i)
            if s=='"' then -- string arg
               local j = resp:find('"',i+1, true)
               table.insert (parsed_args, resp:sub(i+1, j-1))
               i=j+1
            elseif s:match "%d" then -- numeric arg
               a, i = resp:match("^(%d+)()", i)
               table.insert (parsed_args, tonumber(a))
            else
               assert (s:match"^[,\r\n]?$")
               table.insert (parsed_args, false)
            end
         until resp:sub(i,i) ~= ","
         result[k] = parsed_args
      end
   end
   return result
end


function at.subscribe (name, o, handler)
   -- Translate options into a bitfield integer [type]
   if type(o)=='string' then o={[o]=true} end
   local type = 0
   for k, v in ipairs(o) do o[v] = true end
   if o.min then
      assert (o,min<16, "min number of args must be in 0...15")
      type = type + o.min
   end
   if o.max then
      assert (o.max<16, "max number of args must be in 0...15")
      type = type + 16*o.max
   else
      type = type + 15*16
   end
   if o.para then type=type+256  end
   if o.test then type=type+512  end
   if o.read then type=type+1024 end
   if o.act  then type=type+2048 end
   if o.root then error "Root commands not implemented"; type=type+4096 end

   local r = internal.at_subscribe(name, type)

   at_handlers[name:lower()] = handler
   if r~= 0 then error("AT command subscription error #"..r) end
end

at.unsubscribe = internal.at_unsubscribe

local portname2num = {
   NONE  = 0,
   UART1 = 1,
   UART2 = 2,
   USB   = 3,
   UART11 = 17,
   UART12 = 18,
   UART13 = 19,
   UART14 = 20,
   UART21 = 21,
   UART22 = 22,
   UART23 = 23,
   UART24 = 24
}

-- e.g. at.response('UART1', 'RSP', "x=%i\r\n", x)
function at.response(portname, t, fmt, ...)
   local msg = string.format(fmt, ...)
   local port = portname2num[portname] or error "Unknown port"
   port=port*256  -- port <<= 8
   if     t=='rsp' then port=port+1
   elseif t=='uns' then port=port+2
   elseif t=='int' then port=port+4
   else   error("bad response type "..t) end
   internal.at_send_response(port, msg)
end

function internal.at_subscribe_evh (p)
   p.name = p.str:match"^([^?=\r\n\s;]+)":lower()
   local f = at_handlers[p.name]
   if type(f)=='table' then f=f[p.type] end
   if not f then error ("No AT parser for command "..p.name) end
   f(p, unpack(p.params or { }))
end

