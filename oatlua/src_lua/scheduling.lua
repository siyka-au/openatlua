--------------------------------------------------------------------------------
--                                                                            --
--  WIPLUA Kernel: task scheduler -  Copyright Wavecom S.A. (c) 2007          --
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
-- When this magic token is passed to a resumed task, it's expected to
-- kill itself with an [error "KILL"].
-- Used by [kill] to order suicide, and [wait] to execute it.
--------------------------------------------------------------------------------
local SUICIDE_TOKEN = { }

local CLEANUP_REQUIRED = false

------------------------------------------------------------------------------
--  Global variable  : proc.tasks.ready                                     --
------------------------------------------------------------------------------
--  Object :  FIFO queue of all tasks which are ready to execute. This      --
--  queue is filled:                                                        --
--                                                                          --
--  * by [run()] when we try to run a new task while another one was        --
--    already running, or if we ask to run several tasks in a single call.  --
--                                                                          --
--  * by [signal()] when a task was waiting for a signal, and that          --
--    signal just happened.                                                 --
--                                                                          --
--  * by [yield()], when a task gives up the PC just to give a feeling      --
--    of fair multithreading to the application.                            --
--                                                                          --
--  Tasks can be represented either:                                        --
--                                                                          --
--  * By a (suspended) coroutine;                                           --
--                                                                          --
--  * Or by a table { suspended_coroutine, args }. In this case, [args]     --
--    are arguments to be passed when the coroutine will be woken up.       --
--    (This mechanism allows [wait()] to return the signal which ended      --
--    the waiting).                                                         --
--                                                                          --
------------------------------------------------------------------------------
assert (proc)
proc.tasks       = { }
proc.tasks.ready = { }

------------------------------------------------------------------------------
--  Global variable  : proc.tasks.waiting                                   --
------------------------------------------------------------------------------
--  Object  :  Table of tasks and callbacks waiting for signals.            --
--  This is a 2D matrix of lists:                                           --
--  * 1st dimension's index is the expected emitter of the signal;          --
--  * 2nd dimension's index is the event being waited for.                  --
--                                                                          --
--  Associated to every (signal, event) is a list of suspended coroutines   --
--  and callbacks:                                                          --
--  * coroutines are encoded as [{ thread = <coroutine> }]                  --
--  * callbacks are encoded as [{ hook = <function>, data = <args> }]       --
--                                                                          --
--  It's important that threads and callbacks are kept in a cell, keeping   --
--  an indirection: this way, a cell can wait for several events, the       --
--  first one to be triggered will empty the cell, thus preventing a        --
--  second run.                                                             --
--                                                                          --
--  If no event is associated to a given emitter, there's no column at all  --
--  for that emitter.                                                       --
--                                                                          --
--  This 2D table of queues is filled by [wait()] and [sighook()],          --
--  and emptied by [signal()]. The latter is also in charge of removing     --
--  empty lists and matrix rows.                                            --
--                                                                          --
------------------------------------------------------------------------------
proc.tasks.waiting = { }

------------------------------------------------------------------------------
--  Global variable  : proc.tasks.running                                   --
------------------------------------------------------------------------------
--  Object :  hold the coroutine which is currently running, or [nil] if    --
--  no task is currently running. This allows [run()] to know whether       --
--  it should actually run its arguments, or merely queue it in             --
--  [proc.tasks.ready].                                                     --
--                                                                          --
------------------------------------------------------------------------------
proc.tasks.running = nil

------------------------------------------------------------------------------
--  Function   :  run()                                                     --
------------------------------------------------------------------------------
--  Object : Take a list of tasks, queue them in [proc.tasks.ready], and/or --
--  actually run one of them if there isn't a task currently running.       --
--                                                                          --
--  The function therefore serves two distinct purposes:                    --
--  * Enlist candidates for running                                         --
--  * Resume Lua tasks scheduling if it was paused.                         --
--                                                                          --
--  The tasks can be represented either:                                    --
--  * By a (suspended) coroutine;                                           --
--  * Or by a table { suspended_coroutine, args }. In this case, [args]     --
--    are arguments to be passed when the coroutine will be woken up.       --
--    (This mechanism allows [signal()] to return the signal which ended    --
--    the waiting).                                                         --
--  * Or by a parameterless function, which is then wrapped into a          --
--    coroutine.                                                            --
--                                                                          --
--  Return :  -                                                             --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- ...                | x |   |   | Tasks to launch and/or resume           --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
-- FIXME: only accept one thread to run per call, and consider extra args
--        to be parameters to a function: taht will save some closures in
--        user code.
function run (x, ...)
   local wt, ptr = proc.tasks, proc.tasks.ready

   --------------------------------------------------------------------
   -- 1 - Put the thread in [c]
   --------------------------------------------------------------------
   local xtype = type (x)
   --trace("RUN: type(x) = "..xtype)
   local result
   if xtype=="function" then  
      result = coroutine.create(x)
      table.insert (ptr, ... and {result, {...}} or result)
      trace ("RUN "..tostring(result))
   elseif xtype=="thread" or xtype=="table" then   
      result = x
      table.insert (ptr, x)
   elseif xtype=="nil" then  
      -- Nothing: just go straight to scheduling loop
   else  
      error "run() can only run a thread or a function" 
   end

   -- If scheduling already runs, don't relaunch it
   if wt.running then return result end 

   --------------------------------------------------------------------
   -- 2 - If there are no task currently running, resume scheduling by
   --     going through [proc.tasks.ready] until it's empty.
   --------------------------------------------------------------------
   while true do
      --trace(tostring(#ptr).." tasks ready")
      local r, args = table.remove (ptr, 1), { }
      --trace("removed one -> " .. tostring(#ptr) .. " tasks ready")
      if type(r)=="table" then r, args = r[1], r[2] end
      wt.running = r
      if not r then break end
      --trace ("run(): Run " .. tostring (r))
      local result, msg = coroutine.resume( r, unpack (args))
      if not result then 
         print ("run(): error: " .. msg) 
         print (debug.traceback(r))
      end
      ---------------------------------------------
      -- If the coroutine died, signal it for those
      -- who synchronize on its termination.
      ---------------------------------------------
      if coroutine.status (r) == "dead" then 
         --trace("die: result = " .. tostring(result)..", msg = "..tostring(msg))
         signal (r, "die", result, msg) end
      -- FIXME: yield to reset OpenAT's watchdog.
   end
   
   wt.running = nil
   
   -- FIXME: a better test for idleness is required: maybe there are
   -- TCP data coming at a fast pace, for instance. Putting the cleanup
   -- in a timer, so that it's triggered after a couple seconds of inactivity,
   -- would be much better.
   if CLEANUP_REQUIRED then gc(); CLEANUP_REQUIRED = false end
   
end


------------------------------------------------------------------------------
--  Function   :  signal()                                                  --
------------------------------------------------------------------------------
--  Object :  Send a signal, from [emitter], with message [event].          --
--            channel closes.                                               --
--                                                                          --
-- This means:                                                              --
-- * waking up--by calling [run()]--all tasks which were waiting for        --
--   this event;                                                            --
-- * running all synchronous callbacks listening for that event;            --
-- * de-listing the tasks, and the callbacks which returned [false].        --
--                                                                          --
--  Return :  -                                                             --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- emitter            | x |   |   | The entity which sends the signal,      --
--                    |   |   |   | normally a string or a channel.         --
----------------------+---+---+---+-------------------------------------------
-- event              | x |   |   | A string representing the event's kind. --
----------------------+---+---+---+-------------------------------------------
-- ...                | x |   |   | Extra args passed to the woken up tasks --
--                    |   |   |   | and triggered hooks.                    --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function signal (emitter, event, ...)
  trace( "SIGNAL "..tostring(emitter).."."..event)

--   do -- traces
--      trace("timer queue:")
--      local x = proc.tasks.waiting.timer
--      if not x then trace("no timer table!")
--      elseif type(x)=='table' then 
--         --table.foreach(x, function(x) return trace(tostring(x)) end)
--         table.foreach(x, print)
--      else
--         trace("type(x)="..type(x))
--         if type(x)=='string' then trace("x="..x) end
--      end
--   end

  local args = { emitter, event, ... } -- args passed to hooks & rescheduled tasks
  local ptr, ptw = proc.tasks.running, proc.tasks.waiting

  --------------------------------------------------------------------
  -- [emq]: the row of waiting tasks associated with [emitter]
  -- [queues]: the event queues to parse: the one associated with the
  --           event, and the wildcard queue ['*']
  -- [wokenup_tasks]: tasks to reschedule because they were waiting
  --                  for this signal
  -- [again_hooks]:   callbacks to re-attach to the signal, because
  --                  they returned true after being run.
  --------------------------------------------------------------------
  local emq = ptw [emitter]; if not emq then return end
  local queues = { }
  table.insert(queues, emq[event])
  table.insert(queues, emq['*'])
  if not next(queues) then return end
  local wokenup_tasks = { }
  local again_hooks   = { }

--   do  -- traces
--      trace("evq 1 content:")
--      table.foreach(queues[1], print)
--      trace("evq 2 content:")
--      table.foreach(queues[2], print)
--   end

  --------------------------------------------------------------------
  -- 1 - accumulate tasks to wake up, run callbacks, list the callbacks
  --     to reattach (others will be lost).
  --------------------------------------------------------------------
  for _, q in ipairs(queues) do
     for _, c in ipairs(q) do -- c :: cell to parse
        if c.multi then CLEANUP_REQUIRED = true end -- prevent multiple runs
        if c.thread then 
           -- coroutine to reschedule
           table.insert( wokenup_tasks, { c.thread, args });
           c.thread, c.multi = nil, nil -- flush the cell to prevent multiple runs
        elseif c.hook then
           -- callback is run synchronously
           --local again = cell.hook (emitter, unpack(args)) -- args=event+xtra_args
           local ok, again = pcall(c.hook, unpack(args)) 
           -- args=event+xtra_args
           if not ok then print ("Error in sync hook:"..again) else 
              if again then table.insert (again_hooks, c) 
              else c.hook, c.data, c.multi = nil, nil, nil end end
        else end -- flushed cell, ignore it.
     end
  end

  --------------------------------------------------------------------
  -- 2 - remove expired tasks / hooks / rows
  --------------------------------------------------------------------
  if next (again_hooks) then
    emq[event] = again_hooks
  else
    emq[event] = nil -- Remove this (emitter,event) cell
    if not next(emq) then ptw[emitter] = nil end -- Remove the whole row
  end

  do -- Traces
     local msg = { }
     for i=1, #wokenup_tasks do 
        local t, u = wokenup_tasks[i], { }
        for j=2, #t do u[j-1] = tostring(t[j]) end
        msg[i] = table.concat{tostring(t[1]), " (", table.concat(u,", "), ")"}
     end
     trace("Waking up: { " .. table.concat (msg, ",") .. "}")
  end

  --------------------------------------------------------------------
  -- 3 - Actually reschedule the tasks
  --------------------------------------------------------------------
  for _, x in ipairs (wokenup_tasks) do run(x) end
end


------------------------------------------------------------------------------
-- function register()                                                      --
------------------------------------------------------------------------------
-- Common part of sighook() and wait()                                      --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- emitters           | x |   |   | The entities to watch.                  --
-- ...                | x |   |   | The events to watch wrt these entities. --
--                    |   |   |   | Can be specified as a single list or as --
--                    |   |   |   | a vararg sequence of strings.           --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
local function register (cell, ...)

   local args = { ... }
   local nargs, emitters, events = #args

   --------------------------------------------------------------------
   -- 1 - Set emitters and events. events still contain timer events
   --------------------------------------------------------------------
   if nargs==2 then -- one emitter (list?) and one event (list?)
      local a1, a2 = unpack(args)
      emitters = type(a1) == "table" and a1 or { a1 }
      events   = type(a2) == "table" and a2 or { a2 }

   elseif nargs==1 and type(args[1])=='number' then -- one timer event
      emitters, events   = { }, { args[1] }

   elseif nargs==0 then 
      -- No args, pass

   else -- more than 2 args: emitter, ev1, ev2...
      emitters, events = { table.remove(args, 1) }, args
   end

   if #events > 1 then cell.multi = true end

   local ptw  = proc.tasks.waiting
   local ptwt = ptw.timer

   --------------------------------------------------------------------
   -- 2 - register timer events
   --------------------------------------------------------------------
   for _, event in ipairs(events) do
      if type(event)=='number' then
         local t = internal.set_timer(event)
         if not ptwt then -- no timer queue at all
            ptwt={ [t] = { cell } }
            ptw.timer=ptwt 
         else -- there is a timer queue...
            local evq = ptwt[event]
            if not evq then -- ...but no sub-queue for that timer event
               evq = { cell };  ptwt[event] = evq
            else  -- there is already a queue for that timer event, append
               table.insert(evq, cell) 
            end
         end -- timer events queue
         trace("Registered cell for event timer."..t)
      end
   end

   --------------------------------------------------------------------
   -- 3 - register non-timer events
   --------------------------------------------------------------------
   for _, emitter in ipairs(emitters) do
      -- Retrieve the row, or create it if it doesn't already exist
      local emq = ptw[emitter]
      if not emq then emq = { }; ptw[emitter] = emq end
      for _, event in ipairs(events) do
         if type(event) ~= 'number' then
            -- Retrieve the cell in the row, or create it if required
            local evq = emq[event]
            if not evq then evq = { }; emq[event] = evq end
            table.insert (evq, cell)
         end
      end
   end
   return emitters, events
end


------------------------------------------------------------------------------
--  Function   :  wait()                                                    --
------------------------------------------------------------------------------
--  Object :  Force the currently running task out of scheduling until a    --
--            certain signal is received                                    --
--                                                                          --
--  Take a list of emitters, and a list of events. The task will be         --
--  rescheduled next time one of the listed events happens to one of the    --
--  listed emitters. If there's a single emitter (resp. a single event),    --
--  it can be passed outside of a table, i.e. [wait(x, "open")] is the      --
--  same as [wait({x}, {"open"})].                                          --
--                                                                          --
--  If no emitter or no event is listed, the task waits for nothing in      --
--  particular, i.e. it puts itself back at the end of the scheduling       --
--  queue, thus giving other threads a chance to run.                       --
--                                                                          --
--  There must be a task currently running, i.e.                            --
--  [proc.tasks.running ~= nil].                                            --
--                                                                          --
--  Cf. description of [proc.tasks.waiting] for a description of how tasks  --
--  are put to wait on signals.                                             --
--                                                                          --
--  Return :  FIXME the result of the yield, i.e. the parameters of the     --
--            dual resume, i.e. ???                                         --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
-- emitters           | x |   |   | The entities to watch.                  --
-- ...                | x |   |   | The events to watch wrt these entities. --
--                    |   |   |   | Can be specified as a single list or as --
--                    |   |   |   | a vararg sequence of strings.           --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function wait (...)

   -- Sanity checks
   assert( proc.tasks.running, "Don't call wait() while not running!")
   -- ptr ~= coroutine.running() then error("Coroutines messed up!") end

   local current = proc.tasks.running -- coroutine.running()
   local cell = { thread = current }
   local emitters, events = register(cell, ...)

   do -- TRACE:
      local em_msg = { }
      for i=1, #emitters do em_msg[i] = tostring(emitters[i]) end
      local ev_msg = { }
      for i=1, #events do ev_msg[i] = tostring(events[i]) end
      local msg = 
         "WAIT emitters = { " .. 
         table.concat(em_msg,", ") ..
         " }, events = { " .. 
         table.concat(ev_msg,", ") .. 
         " } )"
      trace (msg)
   end -- /TRACE

   --------------------------------------------------------------------
   -- Yield back to run() *without* reregistering in proc.tasks.ready
   --------------------------------------------------------------------
   proc.tasks.running = nil
   local x = { coroutine.yield () }

   --do
   --local foo = { }
   --for i=1,#x do foo[x] = tostring(x) end
   --trace ("wait() woke up with args: "..table.concat(foo, ", "))
   --end

   if x and x[1] == SUICIDE_TOKEN then error "KILL" 
   else return unpack (x) end
end

------------------------------------------------------------------------------
--  Function   :  sighook()                                                 --
------------------------------------------------------------------------------
--  Object : Hook a callback function to a set of signals.                  --
--                                                                          --
--  Signals are described as for [wait()], see this function for more       --
--  details.                                                                --
--                                                                          --
--  The callback is called synchronously, as soon as the corresponding      --
--  signal is sent. If it returns [false] or [nil], it is detached after    --
--  being run. If it returns a non-false value, it will continue to be      --
--  triggered by this signal next time it's sent.                           --
--                                                                          --
--  The hook wil receive as arguments the event, and any extra params       --
--  passed along with the signal.                                           --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
--  emitters          | x |   |   |  Signal emitters to watch               --
--  events            | x |   |   |  Events to watch from the emitters      --
--  hook              | x |   |   |  Callback function                      --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
function sighook (emitters, events, hook)
   local cell = { hook = hook }
   register (cell, emitters, events)
   return cell
   --trace "hook setup"
end    

------------------------------------------------------------------------------
--  Function   :  try()                                                     --
------------------------------------------------------------------------------
--  Object : Try to evaluate a function, and catches errors.                --
--                                                                          --
--  [pcall()] doesn't work across coroutine yields, so we have to provide   --
--  our own, yield-resistant error catching mechanism.                      --
--                                                                          --
--  It's based on coroutines: the monitored block is wrapped in a coroutine,--
--  and:                                                                    --
--  - Errors are caught                                                     --
--  - Yields are propagated up                                              --
--  - Resumes are propagated down                                           --
--                                                                          --
--  Algorithm inspired by a post from LHF on Lua mailing list.              --
--                                                                          --
------------------------------------------------------------------------------
--  Variable Name     |IN |OUT|GLB|  Utilisation                            --
----------------------+---+---+---+-------------------------------------------
--  f                 | x |   |   |  monitored function                     --
--  ...               | x |   |   |  arguments for [f]'s first call         --
----------------------+---+---+---+-------------------------------------------
------------------------------------------------------------------------------
--FIXME I can probably do better with coroutine.status()=="running"
function try (f, ...)
   local args = { 0, ...}
   local co = coroutine.create(f)
   while true do
      args = { coroutine.resume(co, select(2, unpack(args))) }
      if coroutine.status(co) == "suspended" then
         -- suspend across [try()]
         args = { coroutine.yield(select (2, unpack(args))) }
      else return unpack (args) end -- error or normal return, incl. status
   end
end

------------------------------------------------------------------------------
--  Function   :  cleanup()                                                 --
------------------------------------------------------------------------------
--  Object : full GC + Remove dead tasks from waiting lists.                --
--           It would be inefficient to remove dead tasks from the waiting  --
--           tables as soon as they die. Instead, they are removed when the --
--           expected event happens, or when the expected event emitter     --
--           dies; but if that never occurs, and you still want to claim    --
--           the memory associated with these dead tasks, you can always    --
--           call this function which will remove them.                     --
--  Return : Memory available after gc, and the number of dead takss        --
--           actually removed.                                              --
--                                                                          --
--  Design note: no need to do that on the proc.tasks.ready list, it        --
--  auto-cleans itself nicely when run() goes through it.                   --
------------------------------------------------------------------------------
function gc()

   -- Local variables are accessed much faster than global ones:
   -- so, functions and vars called in the inner loop are put in local vars:
   local n, channel_mt, ptw, costatus = 
      0, internal.channel_metatable, proc.tasks.waiting, coroutine.status

   -- Getting rid of entries waiting for a dead thread / dead channel
   for i, emq in pairs(ptw) do
      if getmetatable(i)==channel_mt and i:state()=="closed" then
         ptw[i] = nil -- dead channel ==> remove the whole pending event queue
      else
         for j, evq in pairs(emq) do
            local k, len = 1, #evq
            while k<=len do
               local c = evq[k]
               if not next(c) or -- dead cell
                  c.thread and costatus(c.thread)=="dead" -- dead thread
                  then table.remove(evq, k); len=len-1 else k=k+1 end end
            if not next(evq) then emq[j] = nil end end -- event with empty queue
         -- remove emitter if there's no pending event left:
         if not next(emq) then ptw[i] = nil end end end 
   collectgarbage "collect" 
   return mem().USED_MEM_NOW, n
end

------------------------------------------------------------------------------
--  Function   :  kill()                                                    --
------------------------------------------------------------------------------
--  Object : Kill a task by:                                                --
--  * making it send a ["KILL"] error if it's currently running             --
--  * waking it up from a [wait()] yielding with the magic                  --
--    [SUICIDE_TOKEN] argument, which instructs it to send ["KILL"] error.  --
--                                                                          --
--  Returns  : [nil] if it killed another task,                             --
--             never returns if it killed the calling task.                 --
--                                                                          --
------------------------------------------------------------------------------
-- FIXME: Determine to what precise extent this is incompatible with
-- the user messing with his own coroutines. Maybe checking the
-- task's status against "running" *OR* "normal" would leads to 
-- more flexible usage rules.
-- FIXME also: this idea might also be applied in try() and
-- wait() (to detect messed up coroutine calls)
function kill (task) 
   if task==proc.tasks.running then error "KILL" else
      coroutine.resume (task, SUICIDE_TOKEN) end
end

------------------------------------------------------------------------------
--  Function   :  foreach_waiting_task()                                    --
------------------------------------------------------------------------------
--  Object : Iterator for the generalized for-loop. It generates all the    --
--           tasks and hook cells waiting for a signal.                     --
--                                                                          --
--  Idiomatic use:                                                          --
--                                                                          --
--     for task, event, emitter in foreach_waiting_task() do                --
--       if task.thread then printf ("Task %s waits for event %s from %s",  --
--                                   tostring (task.thread),                --
--                                   tostring (event),                      --
--                                   tostring (emitter))                    --
--       elseif task.hook then printf ("Hook %s watches event %s from %s",  --
--                                     tostring (task.hook),                --
--                                     tostring (event),                    --
--                                     tostring (emitter))                  --
--       else error "Corrupted waiting tasks matrix!" end                   --
--     end                                                                  --
--                                                                          --
--  Return  : iterator function, initial state (cf. PiL2 p. 58 )            --
--                                                                          --
------------------------------------------------------------------------------
-- function foreach_waiting_task()
--    local ptw = proc.tasks.waiting
   
--    -- Iterator function
--    local function f (state)
--       state.task_k = next( ptw[state.em_k][state.ev_k], state.task_k)
--       if state.task_k then return
--          ptw[state.em_k][state.ev_k][state.task_k], state.ev_k, state.em_k
--       end
--       -- No more task in event queue --> next event queue, and again
--       state.ev_k   = next (ptw[state.em_k], state.ev_k) -- next  ev_q
--       state.task_k = nil -- pre-first task in new ev_q
--       if state.ev_k then return f(state) end

--       -- No more event in emitters queue --> next emitters queue, and again
--       state.em_k   = next (ptw, state.em_k) -- next em_q
--       state.ev_k   = next (ptw[state.em_k]) -- first ev_q in new em_q
--       state.task_k = nil -- pre-first task in new ev_q
--       if state.em_k then return f(state) end
--       return nil
--    end
--    -- Initial state
--    local state0 = { }
--    state0.em_k   = next (ptw)
--    state0.ev_k   = next (ptw[state0.em_k])
--    state0.task_k = next (ptw[state0.em_k][state0.ev_k])
--    -- Generic for parameters
--    return f, state0
-- end

