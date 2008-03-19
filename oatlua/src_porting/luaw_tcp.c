#include "wiplua.h"
#include "wip.h"
#include "wip_ftp.h"

/****************************************************************************/
/*  Function   :  evh_server                                                */
/*--------------------------------------------------------------------------*/
/*  Object :  handles events on server-spawned TCP sockets. [WIP_CEV_OPEN]  */
/*    is caught so that an ["accept"] event is triggered on server, and     */
/*    every event (OPEN and others) are repeated on the spawned client      */
/*    socket.                                                               */
/*                                                                          */
/*  !!! WARNING: depends on a single global extern [L] lua_State. !!!       */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*                    | x |   |   |                                         */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static void evh_server( wip_event_t *ev, void *_server) {
#define client (ev->channel)
#define server ((wip_channel_t)_server)
  extern lua_State *L;
  int r;

  if( ev->kind == WIP_CEV_ERROR) {
    luaW_error( L, ev->content.error.errnum);
  } else if( WIP_CEV_OPEN == ev->kind) {
    /* Send the signal anyway */
    luaW_signal_channel( L, server, "accept", 0); // Send accept signal to server
    
    luaW_pushchannel( L, server);      // Push server
    lua_getglobal( L, "run");          // parrallel run function
    lua_getfenv( L, -2);               // Get server env
    lua_getfield( L, -1, "on_accept"); // Get env.on_accept
    lua_remove( L, -2);                // Drop server env

    if( lua_isfunction( L, -1)) {
      /* [on_accept] callback has been found, is on stack at idx -1. */

      /* Create register and push the client */
      luaW_newchannel( L, client); /* push arg #2: client */
      lua_pushvalue( L, -4);       /* push arg #3: server */
      r = lua_pcall( L, 3, 0, 0);  /* call [run(on_accept, client, server)] */
      //if( r) wip_debug( "[LUAW] error in on_accept server callback: %s",
      //                  lua_tostring( L, -1));
      lua_pop( L, 1);              /* pop the server      */
    } else {
      /* no [on_accept] callback: simply register client. */
      luaW_newchannel( L, client);
      lua_pop( L, 4); /* pop server, run, on_accept and client.*/
    }
  }
  /* Signal the event to the client. */
  luaW_evh_signal( ev, NULL);
#undef client
#undef server
}

/****************************************************************************/
/*  Function   : api_tcp_server                                             */
/*--------------------------------------------------------------------------*/
/*  Object :  Create a new TCP server channel.                              */
/*  Lua prototype:                                                          */
/*        (number port, (channel client, channel server) -> nil) -> channel */
/*                                                                          */
/*  The (optionnal) callback is stored in the environment, and will be      */
/*  called with [(client, server)] as parameters whenever a new client      */
/*  spawned by this server opens. This work is done by  [evh_server].       */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_tcp_server( lua_State *L) {
  u16 port = luaL_checkint( L, 1);
  wip_channel_t c;
  
  /* Create the server */
  c = wip_TCPServerCreate( port, evh_server, NULL);
  if( ! c) { luaL_error( L, "Can't create TCP server"); return 0; }
  /* Create and register the corresponding userdata */
  luaW_newchannel( L, c);
  /* The evh needs to know the spawning server --> put it in [ctx] */
  wip_setCtx( c, c);

  /* If a callback has been provided to handle accepts, register it. */
  if( lua_gettop( L) >= 2) {
    lua_getfenv( L, -1);     /* Get the userdata's environment */
    lua_pushvalue( L, 2);                 /* Push the callback */
    lua_setfield( L, -2, "on_accept");    /* register callback */
    lua_pop( L, 1);                       /* pop environment   */
  }

  /* [udata] is still on the stack. */
  return 1;
}
 
static int api_tcp_client( lua_State *L) {
  char *peer_addr  = luaL_checkstring( L, 1);
  u16  peer_port   = luaL_checkint( L, 2);
  char *local_addr = luaL_optstring( L, 3, "0.0.0.0");
  u16  local_port  = luaL_optint( L, 4, 0);

  wip_channel_t c = wip_TCPClientCreateOpts(
    peer_addr,  peer_port, luaW_evh_signal, NULL,
    WIP_COPT_STRADDR, local_addr,
    WIP_COPT_PORT,    local_port,
    WIP_COPT_END);

  luaW_newchannel( L, c);
  return 1;
}


static int api_ftp_client( lua_State *L) {
  char *host   = luaL_checkstring( L, 1);
  char *user   = luaL_checkstring( L, 2);
  char *passwd = luaL_checkstring( L, 3);
  int  port    = luaL_optint     ( L, 4, 21);
  bool paMode  = lua_toboolean(    L, 5);

  wip_channel_t cx = wip_FTPCreateOpts( 
    host, luaW_evh_signal, NULL,
    WIP_COPT_USER,      user,
    WIP_COPT_PASSWORD,  passwd,
    WIP_COPT_PEER_PORT, port,
    WIP_COPT_PASSIVE,   paMode,
    WIP_COPT_END);

  if( ! cx) { luaL_error( L, "Can't connect to FTP"); return 0; }
  luaW_newchannel( L, cx);
  return 1;
}

/* internal.udp(local_port_number?, peer_id_addr?, peer_port?) */
static int api_udp( lua_State *L) {
  int   local_port = luaL_optint( L, 1, 0);
  char *peer_addr  = luaL_optstring( L, 2, NULL);
  int   peer_port  = luaL_optint( L, 3, 0);

  wip_channel_t c = wip_UDPCreateOpts( luaW_evh_signal, NULL,
                                       WIP_COPT_PORT,         local_port,
                                       WIP_COPT_PEER_STRADDR, peer_addr,
                                       WIP_COPT_PEER_PORT,    peer_port,
                                       WIP_COPT_END);

  if( ! c) { luaL_error( L, "Can't create UDP socket"); return 0; }
  luaW_newchannel( L, c);
  return 1;
}

static int api_udp_sendto( lua_State *L) {
  wip_channel_t c = luaW_checkchannel( L, 1);
  int   bufsize;
  char *buffer    = luaL_checklstring( L, 2, & bufsize);
  char *peer_addr = luaL_optstring( L, 3, "0.0.0.0");
  int   peer_port = luaL_optinteger( L, 4, 0);
  int   nwrite;

  nwrite = wip_writeOpts( c, buffer, bufsize,
                          WIP_COPT_PEER_STRADDR, peer_addr,
                          WIP_COPT_PEER_PORT,    peer_port,
                          WIP_COPT_END);
  
  lua_pushlstring( L, buffer, nwrite);
  return 1;
}

static int api_udp_rcvfrom( lua_State *L) {
  wip_channel_t c = luaW_checkchannel( L, 1);
  char  peer_addr[32], *buffer;
  u16   peer_port;
  int   nread, bufsize;

  wip_getOpts( c, WIP_COPT_NREAD, & bufsize, WIP_COPT_END);
  if( ! bufsize) return 0;
  buffer = adl_memGet( bufsize);
  if( ! buffer) return 0;
  nread = wip_readOpts( c, buffer, bufsize,
                        WIP_COPT_PEER_STRADDR, & peer_addr, sizeof( peer_addr),
                        WIP_COPT_PEER_PORT,    & peer_port,
                        WIP_COPT_END);

  if( nread <= 0) { adl_memRelease( buffer); return 0; }
  lua_pushlstring(  L, buffer, bufsize);
  adl_memRelease(   buffer);
  lua_pushstring(  L, peer_addr);
  lua_pushinteger( L, peer_port);
  return 4;
}

static int api_ping( lua_State *L) {
  char *peer_addr = luaL_checkstring( L, 1);
  int   interval  = luaL_optinteger( L, 2, 1000);
  int   repeat    = luaL_optinteger( L, 3, 1);
  int   nwrite    = luaL_optinteger( L, 4, 64);
  int   timeout   = luaL_optinteger( L, 5, 1000);

  wip_channel_t c = wip_pingCreateOpts( peer_addr, luaW_evh_signal, NULL,
                                        WIP_COPT_INTERVAL,    interval,
                                        WIP_COPT_REPEAT,      repeat,
                                        WIP_COPT_NWRITE,      nwrite,
                                        WIP_COPT_RCV_TIMEOUT, timeout,
                                        WIP_COPT_END);

  luaW_newchannel( L, c);
  return 1;
}

#ifdef OATLUA_DISABLE_WIP_FCM

static int api_fcm( lua_State *L) {
  lua_pushstring( L, "wip_fcm disabled");
  return 1;
}

#else /* wip_fcm not disabled */

/* Prototype of the WIP FCM function */
extern wip_channel_t wip_FCMCreate( char *name, wip_eventHandler_f evh, void *ctx);
  
static int api_fcm( lua_State *L) {
  char *name = luaL_checkstring( L, 1);
  wip_channel_t c = wip_FCMCreate( name, luaW_evh_signal, NULL);
  luaW_newchannel( L, c);
  return 1;
}
#endif

/****************************************************************************/
/*  Function   :  luaopen_network()                                         */
/*--------------------------------------------------------------------------*/
/*  Object :  Register low level C functions which wrap C TCP channel       */
/*            API into Lua functions.                                       */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int luaopen_tcp( lua_State *L) {
#define REG( x) lua_pushcfunction( L, api_##x); lua_setfield( L, -2, #x)
  lua_getglobal( L, "internal");
  REG( udp);
  REG( udp_sendto);
  REG( udp_rcvfrom);
  REG( tcp_server);
  REG( tcp_client);
  REG( ftp_client);
  REG( ping);
  REG( fcm);
  lua_pop( L, 1); // Drop internal
  LUAW_LOAD_CHUNK( L, tcp);
  return 0;
#undef REG
}









