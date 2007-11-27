--------------------------------------------------------------------------------
--                                                                            --
-- Interactive Lua shell over WIP channels - Copyright Wavecom S.A. (c) 2007  --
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



--------------------------------------------------------------------------------
-- Minimalist telnet shell
--------------------------------------------------------------------------------
telnet = { }

function telnet.run(c)
   if telnet.running then telnet.running:close() end
   telnet.running = c
   c:hook({'peer_close','error'}, function() c:close() end)
   while true do
      c:write "\r\n$ "
      local line = c
         :read('*l')
         :gsub('\255[\251-\254]?.','')
         :gsub('^ *=', 'return ')
      local code, msg = loadstring(line, '@shell')
      if not code then c:write("Can't compile: ", msg)
      else         
         local task = run(code)
         local _, _, status, r = wait(task, 'die')
         if not status then c:write("Runtime error: ", r)
         elseif r      then c:write(tostring(r)) end
      end
   end         
end

function telnet.server(port)
   if telnet.serving then telnet.serving:close() end
   telnet.serving = wip.tcp_server (port or 23, telnet.run)   
end

function print(...)
   local c = telnet.running
   if not c then trace(...) end
   for _,x in ipairs{...} do c:write(tostring(x)) end
   c:write '\r\n'
end

-- Run it!
telnet.server(23)