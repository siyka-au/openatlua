wip.fcm        = internal.add_wait_open (internal.fcm)
wip.tcp_client = internal.add_wait_open (internal.tcp_client)
wip.tcp_server = internal.tcp_server

function wip.ftp_client (server, opts)
   opts = opts or { }
   local user     = opts.user or "anonymous"
   local password = opts.password or "wiplua@wavecom.com"
   local port     = opts.port or 21
   local mode     = opts.passive
   local c = internal.ftp_client (server, user, password, port, mode)
   local _, e, a = c:wait{ "open", "error" }
   if e=="error" then c:close(); error (a) end
   return c
end