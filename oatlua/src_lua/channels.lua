--------------------------------------------------------------------------------
--                                                                            --
--  Lua interface with WIP data channels -  Copyright Wavecom S.A. (c) 2007   --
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

wip = { }
wip.EOL_PATTERN = "\n"

internal.channel_methods = { }
local CHANNEL = internal.channel_methods

internal.channel_metatable.__newindex = internal.ch_setopt

function internal.channel_metatable.__index(c,k)
   return CHANNEL[k] or internal.ch_getopt(c,k)
end

function internal.add_wait_open (f)
   return function (...)
      local c = f(...)
      local _, e, a = c:wait{ "open", "error" }
      if e == "error" then error (a) end
      return c
   end
end

--function wip.pipe (dst, src)
--   repeat dst:write (src:read "b")
--   until  select(2,src:wait{ "read", "peer_close", "error" }) ~= "read"
--end

-- < and > work as redirections between channels
-- internal.channel_metatable.__lt = wip.pipe

-- When a channel is collected, it's closed
-- Wait, it's never collected unless it's removed from
-- LUA_REGISTRYINDEX.open_channels
-- internal.channel_metatable.__gc = wip.close
   

------------------------------------------------------------------------------
--  Local Function   :  
------------------------------------------------------------------------------
-- Return the buffer associated with a channel.
------------------------------------------------------------------------------
function CHANNEL:_get_buffer()
   return internal.get_channel_env(self).buffer
end

------------------------------------------------------------------------------
--  Local Function   :  
------------------------------------------------------------------------------
-- Put an empty buffer back in a channel; doesn't empty the previous one -->
-- if you have a reference on it, you keep it unchanged.
------------------------------------------------------------------------------
function CHANNEL:_reset_buffer()
   internal.get_channel_env(self).buffer = { }
end

------------------------------------------------------------------------------
--  Local Function   :  
------------------------------------------------------------------------------
--  Object : Read everything it can in the wip_channel_t, put it in buffer  --
--  Return : How many segments have been added or [nil] if nothing was read --
------------------------------------------------------------------------------
function CHANNEL:_fill_buffer ()
   local b1 = self:_get_buffer ()
   local b2 = { internal.read (self) }
   if #b2 == 0 then return nil end
   --trace("_fill_buffer reads "..#b2.." segments")
   -- Insert everything read into the bufffer
   for i=1, #b2 do table.insert (b1, b2[i]) end
   return #b2
end

------------------------------------------------------------------------------
------------------------------------------------------------------------------
-- Wait until a read event arrives, or another event guarantees that no
-- read event will ever happen again on this channel.
------------------------------------------------------------------------------
function CHANNEL:_wait_read()
   local _, ev, x = self:wait{"read", "peer_close", "error"}
   if ev == "error" then error(x) end
   return self:state()~="toclose" and ev=="read"
end

------------------------------------------------------------------------------
------------------------------------------------------------------------------
------------------------------------------------------------------------------
function CHANNEL:peek()
   self:_fill_buffer()
   return self:_get_buffer()
end

local function read_n (c, n, timeout)
-- FIXME: HANDLE TIMTOUT!
   local acc = { }
   local b = c:_get_buffer()
   while true do
      while next(b) do -- As long as buffer [b] isn't empty, flush it
         local seg = b[1]
         if #seg <= n then -- take whole segment
            table.remove(b, 1)
            table.insert(acc, seg)
            n = n - #seg
         else -- last segment to read, maybe partially
            table.insert(acc, seg:sub(1, n))
            b[1] = seg:sub(n+1, -1)
            n = 0
         end
      end
      if n==0 then return acc end
      -- Flushing the buffer wasn't enough:get more data
      c:_fill_buffer()    -- Try to get more from the WIP channel
      if not next(b) then -- Can't get more:
         c:_wait_read()   -- Wait for CEV_READ
         c:_fill_buffer() -- And retry
      end
   end
end


------------------------------------------------------------------------------
--  Local Function   :  
------------------------------------------------------------------------------
--  Object :  Read the channel's content until it closes or crashes.        --
--  Return :  The channel's whole content, as a table of strings.           --
------------------------------------------------------------------------------
local function read_all (c, timeout)
--FIXME: HANDLE TIMEOUT!
   while true do
      c:_fill_buffer()
      if not c:_wait_read() then
         -- Rescheduled not because of a read --> there won't be more
         -- reads: return the buffer, which is now full.
         local result = c:_get_buffer ()
         c:_reset_buffer()
         return result
      end
   end
end

------------------------------------------------------------------------------
--  Local Function   :  
------------------------------------------------------------------------------
--  Object :  Read everything available, return it as a strings table.      --
--  Return :  The channel's whole content, as a table of strings.           --
------------------------------------------------------------------------------
local function read_available (c)
   -- FIXME check that [c] is still a valid channel, and emit a non-scary
   --       error msg when the channel is closed from outside.
   c:_fill_buffer()
   local result = c:_get_buffer ()
   c:_reset_buffer()
   return result
end

------------------------------------------------------------------------------
--  Local Function   :  
------------------------------------------------------------------------------
--  Object : Read one line from the channel, terminated by regular expr.    --
--           [EOL_PATTERN].                                                 --
--                                                                          --
--  Invariant:                                                              --
--  [i] is the index of the buffer segment to examine; the loop -1- is here --
--  to ensure that there is a buffer #i when it is examine, possibly by     --
--  waiting for a [wait] event if there's nothing to read immediately.      --
--                                                                          --
--  Return : The line, as a table of strings.                               --
------------------------------------------------------------------------------
-- FIXME: if EOL_PATTERN is more than one char, we need to handle the
--        case where it spans over several segments.
local function read_line (c, timeout)
   local buffer, i = c:_get_buffer(), 1

--FIXME: HANDLE TIMEOUT!

   -------------------------------------------------------------------
   -- Loop until a line is read or the channel closes
   -------------------------------------------------------------------
   while true do      

      ----------------------------------------------------------------
      -- 1 - If the buffer is empty, refill it; if necessary, wait.
      --     If eventually the channel closes, return everything.
      ----------------------------------------------------------------
      while i > #buffer do
         if c:_fill_buffer() then break 
         elseif not c:_wait_read() then           
            return read_available (c) end
      end

--trace("read_line: buffer has "..#buffer.." segments")
--trace("segment i=#" ..i.. " has:")
--trace(""..#buffer[i].." chars")

      ----------------------------------------------------------------
      -- 2 - Look for EOL. If found, remove the left-part of the 
      --     buffer and return it. When EOL is found:
      --     * [i] is the index of the partially read segment
      --     * [j] is the index of EOL's end within that segment.
      ----------------------------------------------------------------
      local _, j = buffer[i]:find (wip.EOL_PATTERN)
      if j then -- EOL found!
--trace("EOL found!")
         local result = { }
         for k=1, i-1 do -- pop entire buffer segments
            local x = table.remove (buffer, 1)
            table.insert (result, x)
         end
         if j == #buffer[1] then -- the last buffer ends on EOL, dump it
            table.insert (result, table.remove (buffer, 1))
         else -- cut the partially read buffer segment: part of it stays
              -- in the buffer, while another part is returned in the line.
            table.insert (result, buffer[1]:sub(1, j))
            buffer[1] = buffer[1]:sub(j+1, -1)
         end
--trace("Return line: "..table.concat(result))
         return result
      end
      i=i+1
   end -- while true
end


------------------------------------------------------------------------------
--  Function   :  loadchannel()
------------------------------------------------------------------------------
--  Object : Compile a buffer (i.e. a list of strings) into                 --
--           an executable function. As opposed to [loadstring], it doesn't --
--           require to allocate a single string for the whole source,      --
--           and is therefore gentler on memory load. Moreover, if the last --
--           argument is true, the buffer is emptied as it's read, thus     --
--           saving event more memory (but destroying the buffer)           --
--  Return :  The function, or [nil] plus an error message.                 --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
--  c                 | x |   |   |  The channel producing the source       --
--  name              | x |   |   |  An optional name for the chunk         --
--  destroy           | x |   |   |  if true, the buffer is destroyed as    --
--                    |   |   |   |  it's read, thus saving memory.         --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------

function loadbuffer (buffer, name, destroy)
   local function dest_reader() return table.remove(buffer,1) end
   local i = 0
   local function keep_reader() i=i+1; return buffer[i] end
   return load (destroy and dest_reader or keep_reader, name)
end

------------------------------------------------------------------------------
--  Function   :  loadchannel()
------------------------------------------------------------------------------
--  Object :  Load and compile a source file or a chunk from a channel to   --
--            an executable function. Doesn't require to build the whole    --
--            string (it relies on [loadbuffer]).                           --
--  Return :  The function, or [nil] plus an error message.                 --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
--  c                 | x |   |   |  The channel producing the source       --
--  name              | x |   |   |  An optional name for the chunk         --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------

function loadchannel (c, name)
   local  buffer = read_all (c)
   return loadbuffer (buffer, name, "destroy")
end

------------------------------------------------------------------------------
--  Function   :  
------------------------------------------------------------------------------
--  Object :                                                                --
--                                                                          --
--  Return :  -                                                             --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
--                    | x |   |   |                                         --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function CHANNEL:read(x, timeout)
   if x==nil or x==0 then return table.concat (read_available (self))
   elseif x=="*l"    then return table.concat (read_line (self, timeout))
   elseif x=="*a"    then return table.concat (read_all  (self, timeout))
   elseif x=="b"     then return read_available (self)
   elseif x=="*lb"   then return read_line (self, timeout)
   elseif x=="*ab"   then return read_all  (self, timeout)
   elseif type(x) == "number" then 
      if x>0 then return table.concat (read_n (self, x, timeout))
      else return read_n (self, -x, timeout) end
   else   error "channel:read(): invalid parameter" end
end

------------------------------------------------------------------------------
--  Function   :  
------------------------------------------------------------------------------
--  Object :                                                                --
--                                                                          --
--  Return :  -                                                             --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
--                    | x |   |   |                                         --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function CHANNEL:write(...)
   local data = (type(...)=="table") and ... or {...} --FIXME: allow several tables
   local offset, n_segments, done = 0
   while true do
      done, n_segments, offset =
         internal.write (self, offset, unpack (data))
      if done then return end -- Everything has been written
      -- Remove fully written segments
      for i=1, n_segments do table.remove (data, 1) end
      local _, e = self:wait {"write", "peer_close", "error"}
      if e ~= "write" then error "Cannot write" end
   end
end

function CHANNEL:close()
   -- Probably causes errors.
   --proc.tasks.waiting[self] = nil 
   return internal.close (self)
end


function CHANNEL:get(...)
   local file = internal.get(self, ...)
   -- Error can happen on control channel as well as on  data channel
   local _, e, a = wait({self, file}, { "open", "error"})
   if e=="error" then file:close(); error (a) end
   return file
end

function CHANNEL:put(...)
   local file = internal.put(self, ...)
   -- Error can happen on control channel as well as on  data channel
   local _, e, a = wait({self, file}, { "open", "error"})
   if e=="error" then file:close(); error (a) end
   return file
end

--CHANNEL.close    = internal.close -- FIXME: clean waiting threads
CHANNEL.shutdown = internal.shutdown
CHANNEL.abort    = internal.abort
--CHANNEL.get      = internal.add_wait_open (wip.internal.get)
--CHANNEL.put      = internal.add_wait_open (wip.internal.put)
CHANNEL.load     = loadchannel
CHANNEL.wait     = wait
CHANNEL.hook     = sighook
CHANNEL.state    = internal.get_channel_state

-- Old style:
-- internal.channel_metatable.__index = CHANNEL

