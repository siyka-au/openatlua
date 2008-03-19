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

local SHELL = {
   state    = "dead",
   channel  = nil,
   snatch   = true, 
   prompt   = "$ ",
   prompt2  = "+ ",
   greeting = "Lua interactive shell\r\n" }

-- Regexp which matche telnet negociation commands
--[[
local esc_IAC_regexp = ("X[Y-Z]?.")
  :gsub('X', string.char(255))
  :gsub('Y', string.char(251))
  :gsub('Z', string.char(254))
]]

local esc_IAC_regexp = ("\255[\251-\254]?.")

local function write_prompt(p)
   p=p or SHELL.prompt
   if type(p)=='function' then p=p() end
   SHELL.channel:write(p)
end

local function try_to_compile_and_run()

   -- Parse first special character --
   if #SHELL.lines==1 then
      if SHELL.lines[1]:match "^ *=" then -- print expression value
         SHELL.lines[1] = "return " .. SHELL.lines[1]:sub(2, -1) 
      elseif SHELL.lines[1]:match "^ *&" then -- Execute in //
         SHELL.parallel = true
         SHELL.lines[1] = SHELL.lines[1]:sub(2, -1) 
      end
   end

   -- Attempt to compile and run --
   local code, msg = loadbuffer (SHELL.lines, "@shell")

   -- can't compile --
   if not code then 
      if msg:match "<eof>" then -- incomplete
         write_prompt(SHELL.prompt2)
      else -- compile error
         SHELL.channel:write ("Compilation error: ", msg, "\r\n")
         write_prompt()
         SHELL.lines    = { }
         SHELL.parallel = false
      end
      
   -- compiled successfully --
   else 
      local results = { }
      local task = run (function() 
                           -- Push all results of code() in upval results
                           for i, x in ipairs{code()} do results[i] = x end
                        end)
      if SHELL.parallel then 
         write_prompt()
      else
         SHELL.foreground = task 
      end
      SHELL.parallel = false
      SHELL.lines    = { }
      --sighook (task, 'die', signal, 'shell', 'done', task, results)
      sighook (task, 'die', 
               function() signal('shell', 'done', task, results) end)
   end
end

local function action_loop()
   local parallel = false
   write_prompt()
   while true do
      local _, ev, task, results = wait('shell', 
         { 'interrupt', 'background', 'eof', 'line', 'done' })

      if ev == 'interrupt' then
         if SHELL.foreground then 
            kill(SHELL.foreground)
            SHELL.channel:write ("Interrupt task ", 
                                 tostring(SHELL.foreground),
                                 "!\r\n")
         end
         write_prompt()
         SHELL.foreground = nil
         SHELL.lines      = { }
         SHELL.parallel   = false

      elseif ev == 'background' and SHELL.foreground then
         SHELL.channel:write ("Put task ", tostring(SHELL.foreground),
                              " in background\r\n");
         write_prompt()
         SHELL.foreground = nil
         SHELL.lines = { }

      elseif ev == 'eof' then
         SHELL.quit()
         SHELL.lines = { }
         SHELL.parallel = false
         
      elseif ev == 'line' and not SHELL.foreground then
         try_to_compile_and_run()

      elseif ev == 'done' and task == SHELL.foreground then
         SHELL.foreground = nil
         for _,x in ipairs(results) do
            SHELL.channel:write "= "
            SHELL.print(x)
         end
         write_prompt()
         if #SHELL.lines > 0 then try_to_compile_and_run() end
      end
   end         
end

local function read_loop()
   while true do
      local line = SHELL.channel:read'*l':gsub(esc_IAC_regexp, "")
      local s = nil
      if line:match'\3'  then s=1; signal('shell', 'interrupt')  end -- Ctrl-C
      if line:match'\4'  then s=1; signal('shell', 'eof')        end -- Ctrl-D
      if line:match'\26' then s=1; signal('shell', 'background') end -- Ctrl-Z
      if not s then
         table.insert(SHELL.lines, line)
         signal('shell', 'line')
      end
   end
end

------------------------------------------------------------------------------
--  Function   :  SHELL.run()                                               --
------------------------------------------------------------------------------
--  Object :  Runs a shell on a channel. The shell will die when the        --
--            channel closes.                                               --
--  Return :  -                                                             --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- channel            | x |   |   | Where commands are read, and prompts/   --
--                    |   |   |   | prints are sent.                        --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function SHELL.run (channel)
   if SHELL.channel then
      if SHELL.snatch then 
         SHELL.channel:write("\r\nShell snatched!\r\n")
         channel:write("(Snatching channel)\r\n")
         SHELL.channel:close()
      else error "There's already a shell running" end
   end

   SHELL.channel = channel
   SHELL.lines    = { }
   if not SHELL.authenticate() then 
      SHELL.quit (channel);
      return
   else
      SHELL.channel:write(SHELL.greeting or "")
      run(read_loop)
      run(action_loop)
   end
end

function SHELL.authenticate ()
   local user, password
   local a, c = SHELL.auth, SHELL.channel
   if not a then return true end
   local method = a.method or 'open'
   if a.users then 
      c:write "login   : "
      user = c:read"*l":match"^(.-)[\r\n]*$"
      password = a.users[user]
      if type(password)=='table' then password=password.password end
   elseif a.password then 
      user, password = "", a.password
   elseif method ~= 'open' then
      c:write "misconfigured shell\r\n"
      return a.on_misconfig
   end

   if method=='challenge' then
      local challenge = string.printf("%08i", internal.random())
      c:write(string.format( "Challenge = %q; Response: ", challenge))
      local response = c:read'*l':match"^(.-)[\r\n]*$"
      if not password then return false end
      local check = internal.b64md5(user..":"..password..":"..challenge)
      return response==check

   elseif method=='basic' then
      c:write "password: "
      local response = c:read'*l':match"^(.-)[\r\n]*$"
      trace(string.format("%q==%q?", response, password))
      return response == password

   elseif method=='open' then
      return true

   else
      c:write "unknown identification method\r\n"
      return a.on_misconfig

   end
end

function SHELL.quit (channel)
   -- FIXME: it should be done in a more gentle way, i.e. properly signaling
   -- SHELL and letting it close cleanly.
   trace "Closing shell"
   local still_registered = not channel or channel == SHELL.channel
   channel = channel or SHELL.channel
   assert (channel, "No shell to stop")
   channel:shutdown("read", "write")
   channel:close()
   if still_registered then
      SHELL.channel = nil
      SHELL.state   = "dead"
      SHELL.lines   = nil
   end
end

function SHELL.telnet_server (port)
   trace "Starting telnet server"
   local function on_accept(client, server)
      trace("client = "..tostring(client))
      trace("server = "..tostring(server))
      client:hook({"peer_close", "error"}, function() SHELL.quit (client) end)
      --run (function() SHELL.run (client) end)
      SHELL.run(client)
   end
   wip.tcp_server (port, on_accept)   
end

function SHELL.fcm (name)
   local client = wip.fcm (name)
   client:hook({"peer_close", "error"}, function() SHELL.quit (client) end)
   run (function() SHELL.run (client) end)
end

function SHELL.print(...)
   local args = {...}

   if not SHELL.channel then
      trace (table.concat(args, "\t"))
      return
   end

   for i=1, #args-1 do
      -- Change LF into CRLF
      local txt = tostring(args[i]):gsub("([^\r])\n","%1\r\n")
      SHELL.channel:write (txt)
      SHELL.channel:write ("\t")
   end
   if #args>0 then 
      local txt = tostring(args[#args]):gsub("([^\r])\n","%1\r\n")
      SHELL.channel:write (txt)
      SHELL.channel:write ("\r\n")
   end
end

print=SHELL.print
wip.shell=SHELL