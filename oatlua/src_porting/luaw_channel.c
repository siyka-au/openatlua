/*****************************************************************************/
/* luaw_channel.c  -  Copyright Wavecom S.A. (c) 2006                        */
/*                                                                           */
/* DISCLAIMER OF WARRANTY                                                    */
/* ======================                                                    */
/* This Software is provided free of charge on an 'as is' basis. No warranty */
/* is given by Wavecom S.A. in relation to the Software of the uses to which */
/* it may be put by you, the user, or its merchantability, fitness or        */
/* suitability for any particular purpose or conditions; and/or that the use */
/* of the Software and all documentation relating thereto by the Licensee    */
/* will not infringe any third party copyright or other intellectual property*/
/* rights. Wavecom S.A. shall furthermore be under no obligation             */
/* to provide support of any nature for the Software and the Documentation.  */
/*                                                                           */
/* LIMIT OF LIABILITY                                                        */
/* ==================                                                        */
/* In no event shall Wavecom S.A. be liable for any loss or damages          */
/* whatsoever or howsoever caused arising directly or indirectly in          */
/* connection with this licence, the Software, its use or otherwise except to*/
/* the extent that such liability may not be lawfully excluded.              */
/* Notwithstanding the generality of the foregoing, Wavecom S.A. expressly   */
/* excludes liability for indirect, special, incidental or consequential loss*/
/* or damage which may arise in respect of the Software or its use, or in    */
/* respect of other equipment or property, or for loss of profit, business,  */
/* revenue, goodwill or anticipated savings.                                 */
/*                                                                           */
/*****************************************************************************/

/****************************************************************************
 * File    :   luaw__channel.c
 *
 * Bindings to handle WIP channels in Lua.
 *
 */

#include "wiplua.h"


static const char * const _events[] =
  { "done", "error", "open", "peer_close", "ping", "read", "write", NULL };
static const char * const _sd_dirs[] =
  { "", "read", "write", NULL };
static const char * const _states[] =
  { "busy", "ready", "to_close", NULL };

const char **luaW_eventNames             = _events;
const char **luaW_shutdownDirectionNames = _sd_dirs;
const char **luaW_stateNames             = _states;


static void get_open_channels( lua_State *L) {
  lua_getglobal( L, "proc");
  lua_getfield(  L, -1, "channels");
  lua_remove(    L, -2);
}


/****************************************************************************/
/*  Function   :  luaW_checkchannel()                                       */
/*--------------------------------------------------------------------------*/
/*  Object :  Retrieve a channel from userdata, checks for NULL channels.   */
/*  Return :  the channel.                                                  */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*  i                 | x |   |   |  Stack index where the udata is expected*/
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
wip_channel_t luaW_checkchannel( lua_State *L, int i) {
  wip_channel_t *ud = luaL_checkudata( L, i, "channel");
  if( ! *ud) luaL_error( L, "Closed channel");
  return *ud;
}

/****************************************************************************/
/*  Function   :  luaW_pushchannel()                                        */
/*--------------------------------------------------------------------------*/
/*  Object :  Push the userdata corresponding to this channel on the stack. */
/*  Return :  -                                                             */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*  c                 | x |   |   |  Channel to push                        */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int luaW_pushchannel( lua_State *L, wip_channel_t c) {

  /* Retrieve the userdata from [idx] */
  get_open_channels( L);
  lua_pushinteger( L, (int) c);
  lua_gettable( L, -2);
  lua_remove( L, -2); /* Get rid of the table. */
  return ! lua_isnil( L, -1);
}

/****************************************************************************/
/*  Function   :  luaW_newchannel()                                         */
/*--------------------------------------------------------------------------*/
/*  Object :  Create and push a userdata corresponding to this channel      */
/*            on the stack. Register the channel in the open channels table.*/
/*  Return :  -                                                             */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*  c                 | x |   |   |  Channel to create                      */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
void luaW_newchannel( lua_State *L, wip_channel_t c) {
  wip_channel_t *ud = (wip_channel_t*) 
    lua_newuserdata( L, sizeof( wip_channel_t));
  *ud = c;
  
  /* Set the metatable */
  lua_getfield( L, LUA_REGISTRYINDEX, "channel");
  lua_setmetatable( L, -2);

  /* Create and set the environment table */
  lua_newtable( L);
  lua_newtable( L);       lua_setfield( L, -2, "buffer");
  //lua_pushinteger( L, 0); lua_setfield( L, -2, "offset");
  lua_setfenv( L, -2);

  /* Register in the table and the channel's [ctx] */
  get_open_channels( L);
  lua_pushinteger(   L, (int) c);
  lua_pushvalue(     L, -3); /* Duplicate channel */
  lua_settable(      L, -3); /* proc.channels[(int)c] = c */
  lua_remove(        L, -1); /* Drop the (updated) table. */

  /* What's left on the stack is only the channel userdata */
}

/****************************************************************************/
/*  Function   :  api_read()                                                */
/*--------------------------------------------------------------------------*/
/*  Object :  Wrapper around channel method.                                */
/*            Read data by blocks of [LUAW_BUFF_SEGMENT_SIZE], and return   */
/*            all of these in a multiple return. Takes:                     */
/*            * a channel                                                   */
/*            * an integer, the max number of bytes to read (unlimited if 0)*/
/*                                                                          */
/*  Return : number of buffer elements pushed on the stack.                 */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int api_read (lua_State *L){
  wip_channel_t c  = luaW_checkchannel( L, 1);
  int toread_total = luaL_optint( L, 2, 0);
  int nelems       = 0;
  bool read_all    = 0==toread_total;
  
  while( read_all || toread_total > 0) {
    int nread;
    char buffer [LUAW_BUFF_SEGMENT_SIZE];
    int toread_this_time = LUAW_BUFF_SEGMENT_SIZE;
    if( ! read_all && toread_total < toread_this_time)
      toread_this_time = toread_total;
    nread = wip_read( c, buffer, toread_this_time);
    if( nread <= 0) break;
    lua_pushlstring( L, buffer, nread);
    toread_total -= nread;
    nelems++;
  }
  return nelems;
}

/****************************************************************************/
/*  Function   :  api_write()                                               */
/*--------------------------------------------------------------------------*/
/*  Object :  Wrapper around channel method wip_write(). Take a variable    */
/*            length list of strings, try to write them in the buffer.      */
/*                                                                          */
/*  Params :  - how many bytes are already written from the first arg       */
/*            - a vararg list of strings (or numbers)                       */
/*  Return :  - a boolean indicating whether write was completed            */
/*            - the number of args completely written                       */
/*            - how many bytes are already written in the first non-written */
/*              arg.                                                        */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_write (lua_State *L){
  int nargs       = lua_gettop( L);
  wip_channel_t c = luaW_checkchannel( L, 1);
  int offset      = luaL_checkint( L, 2);
  int n_segments  = nargs-2;        /* number of segments to write */
  int w_segments  = 0; /* number of segments already fully written */

  while( w_segments < n_segments) {
    int buflen, w_bytes; /* number of bytes actually written. */
    /* tolstring can convert num->string */
    char *buf = lua_tolstring( L, w_segments + 3, & buflen); 
    if( buflen <= 0) { w_segments++; continue; }
    w_bytes = wip_write( c, buf + offset, buflen - offset);
    if( w_bytes < buflen) break;
    w_segments++;
    offset = 0;
  }

  lua_pushboolean( L, w_segments >= n_segments);
  lua_pushinteger( L, w_segments);
  lua_pushinteger( L, offset);
  return 3;
}

// Read an atomic datagram
static int api_dgm_read( lua_State *L) {
  wip_channel_t c = luaW_checkchannel( L, 1);
  char *buffer;
  int bufsize, nread;
  wip_getOpts( c, WIP_COPT_NREAD, & bufsize, WIP_COPT_END);
  if( 0 == bufsize) return 0;
  buffer = adl_memGet( bufsize);
  if( ! buffer) return 0;
  nread  = wip_read( c, buffer, bufsize);
  if( nread <= 0) { adl_memRelease( buffer); return 0; }
  lua_pushlstring( L, buffer, bufsize);
  adl_memRelease( buffer);
  return 1;
}

// Write an atomic datagram
static int api_dgm_write( lua_State *L) {
  wip_channel_t c = luaW_checkchannel( L, 1);
  int bufsize, nwrite;
  char *buffer = luaL_checklstring( L, 2, & bufsize);
  nwrite  = wip_write( c, buffer, bufsize);
  lua_pushinteger( L, nwrite);
  return 1;
}

/****************************************************************************/
/*  Function   :  api_close()                                               */
/*--------------------------------------------------------------------------*/
/*  Object :  Wrapper around channel method wip_close()                     */
/*                                                                          */
/*  Return : number of results pushed on the stack.                         */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_close (lua_State *L){
  /* We can't use [luaW_checkchannel()]: we want to eventually destroy 
   * the block's content, so that the channel won't be reaccessed from Lua. */
  wip_channel_t* ud = luaL_checkudata( L, 1, "channel");
  if( ! *ud) return 0;

  /* Look for a finalizer */
  lua_getfenv( L, 1);
  lua_getfield( L, -1, "finally");
  if( lua_isfunction( L, -1)) {
    lua_pushvalue( L, 1); /* arg #1 = channel */
    lua_pcall( L, 1, 0, 0);  /* make the call */
    lua_pop( L, 1);       /* pop environment. */
  } else {
    lua_pop( L, 2); /* pop environment and [finally] field. */
  }

  /* Unregister the userdata from the table of open channels     */
  get_open_channels( L);                                /* table */
  lua_pushinteger( L, *(int*) ud);                      /*  key  */
  lua_pushnil( L);                                      /* value */
  lua_settable( L, -3);                                 /* reset */
  lua_remove( L, -1);                           /* pop the table */

  /* Actually queue the channel for destruction. */
  wip_close( *ud);

  /* Make sure the userdata won't be able to reaccess the channel. */
  *ud = (wip_channel_t) NULL;

  return 0;
}

/****************************************************************************/
/*  Function   :  api_shutdown()                                            */
/*--------------------------------------------------------------------------*/
/*  Object :  Wrapper around channel method wip_shutdown().                 */
/*            In addition to the channel, it can take parameters "READ"     */
/*            and "WRITE" to indicate the directions in which the channel   */
/*            should be closed.                                             */
/*                                                                          */
/*            Pushes back the numeric status returned by wip_shutdown().    */
/*                                                                          */
/*  Return : number of results pushed on the stack (1).                     */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_shutdown (lua_State *L){
  wip_channel_t c = luaW_checkchannel( L, 1);
  int nargs       = lua_gettop( L);
  bool rw[]       = { FALSE, FALSE, FALSE };
  int r, i;

  for( i=2; i<= nargs; i++) {
    int idx = luaL_checkoption(L, i, "", luaW_shutdownDirectionNames);
    rw[idx] = TRUE;
  }
  
  r = wip_shutdown( c, rw[1], rw[2]);
  lua_pushinteger( L, r);
  return 1;
}

/****************************************************************************/
/*  Function   :  api_()                                         */
/*--------------------------------------------------------------------------*/
/*  Object :  Wrapper around channel method wip_().                 */
/*                                                                          */
/*            Pushes back the numeric status returned by wip_shutdown().    */
/*                                                                          */
/*  Return : number of results pushed on the stack (1).                     */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int api_abort (lua_State *L){
  wip_channel_t c = luaW_checkchannel( L, 1);
  int r = wip_abort( c);
  lua_pushinteger( L, r);
  return 1;
}

/****************************************************************************/
/*  Function   :  api_getFile()                                             */
/*--------------------------------------------------------------------------*/
/*  Object :  Wrapper around channel method wip_getFile().                  */
/*                                                                          */
/*            Pushes back the file channel, or nothing on error.            */
/*            The file channel's evh is set to the standard event reporter. */
/*                                                                          */
/*  Return : number of results pushed on the stack (1).                     */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_get (lua_State *L){
  wip_channel_t c = luaW_checkchannel( L, 1), f;
  char *filename  = luaL_optstring( L, 2, NULL);

  f = wip_getFile( c, filename, luaW_evh_signal, NULL);
  if( ! f) luaL_error( L, "Cannot create getFile channel");
  luaW_newchannel( L, f);
  return 1;
}

/****************************************************************************/
/*  Function   :  api_putFile()                                             */
/*--------------------------------------------------------------------------*/
/*  Object :  Wrapper around channel method wip_putFile().                  */
/*                                                                          */
/*            Pushes back the file channel, or nothing on error.            */
/*            The file channel's evh is set to the standard event reporter. */
/*                                                                          */
/*  Return : number of results pushed on the stack (1).                     */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_put (lua_State *L) {
  wip_channel_t c = luaW_checkchannel( L, 1), f;
  char *filename  = luaL_optstring( L, 2, NULL);
  
  f = wip_putFile( c, filename, luaW_evh_signal, NULL);
  if( ! f) return 0; else {
    luaW_newchannel( L, f);
    return 1;
  }
}

/****************************************************************************/
/*  Function   :  api_get_channel_env()                                     */
/*--------------------------------------------------------------------------*/
/*  Object :  Return the channel's environmnent: [getfenv()] in Lua only    */
/*            works 0on functions/threads/ints, so we need to call          */
/*            [lua_getfenv()] from C.                                       */
/*                                                                          */
/*                                                                          */
/*  Return : number of results pushed on the stack (1).                     */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int api_get_channel_env (lua_State *L){
  luaW_checkchannel( L, 1);
  lua_getfenv( L, 1);
  return 1;
}

int api_get_channel_state( lua_State *L) {
  wip_channel_t *ud = luaL_checkudata( L, 1, "channel");
  if( ! *ud) lua_pushstring( L, "closed");
  else {
    int state = wip_getState( *ud);
    lua_pushstring( L, state>=0 ? luaW_stateNames[state] : "closed");
  }
  return 1;
}



//FIXME: this is not buffer overflow proof. Translate to Lua?
int api_channel_tostring (lua_State *L) {
  char buffer[128], *type="???", *state;
  wip_channel_t* ud = luaL_checkudata( L, 1, "channel");

  /* Don't choke on dead channels */
  if( ! *ud) { lua_pushstring( L, "[Closed channel]"); return 1; }

  switch( wip_mainType( *ud)) {
#define CASE( x) case x: type=#x+sizeof( "WIP_CTYPE"); break
  CASE( WIP_CTYPE_END);
  CASE( WIP_CTYPE_CHANNEL);
  CASE( WIP_CTYPE_CLOSED);
  CASE( WIP_CTYPE_CTSOCKET);
  CASE( WIP_CTYPE_DATA);
  CASE( WIP_CTYPE_FILE_CONTROL);
  CASE( WIP_CTYPE_FILE_DATA);
  CASE( WIP_CTYPE_FTP_CONTROL);
  CASE( WIP_CTYPE_FTP_DATA);
  CASE( WIP_CTYPE_HTTP_CONTROL);
  CASE( WIP_CTYPE_HTTP_DATA);
  CASE( WIP_CTYPE_SMTP_CONTROL);
  CASE( WIP_CTYPE_SMTP_DATA);
  CASE( WIP_CTYPE_POP3_CONTROL);
  CASE( WIP_CTYPE_POP3_DATA);
  CASE( WIP_CTYPE_PING);
  CASE( WIP_CTYPE_SOCKET);
  CASE( WIP_CTYPE_TCP);
  CASE( WIP_CTYPE_TCPCLIENT);
  CASE( WIP_CTYPE_TCPSERVER);
  CASE( WIP_CTYPE_UDP);
  CASE( WIP_CTYPE_WRAPPER);
#undef CASE
  }

  state = luaW_stateNames[wip_getState( *ud)];

  sprintf( buffer, "[channel %s 0x%x %s]", type, (int)*ud, state);
  
  lua_pushstring( L, buffer);
  return 1;
}


/****************************************************************************/
/*  Function   :  luaW_error()                                              */
/*--------------------------------------------------------------------------*/
/*  Object :  Transform a wip error [WIP_CERR_XXX] into a Lua string.       */
/*            Does *NOT* throw the error.                                   */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/*  errnum            | x |   |   |  error number.                          */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
void luaW_error( lua_State *L, wip_error_t errnum) {
  char *str = NULL;
  switch( errnum) {
#define CASE( x) case WIP_CERR_##x: str=#x; break
  CASE( OK);
  CASE( ABORTED);
  CASE( CSTATE);
  CASE( NOT_SUPPORTED);
  CASE( OUT_OF_RANGE);
  CASE( MEMORY);
  CASE( INTERNAL);
  CASE( INVALID);
  CASE( DNS_FAILURE);
  CASE( RESOURCES);
  CASE( PORT_IN_USE);
  CASE( REFUSED);
  CASE( HOST_UNREACHABLE);
  CASE( NETWORK_UNREACHABLE);
  CASE( PIPE_BROKEN);
  CASE( TIMEOUT);
#undef CASE
  }
  if( str) lua_pushstring( L, str);
  else lua_pushinteger(    L, errnum);
}

/****************************************************************************/
/*  Function   :  luaopen_channel()                                         */
/*--------------------------------------------------------------------------*/
/*  Object :  Register low level C functions which wrap C channel           */
/*            API into Lua functions.                                       */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int luaopen_channels( lua_State *L) {

  /* Create [proc.channels] */
  lua_getglobal( L, "proc");
  lua_newtable(  L);
  lua_setfield(  L, -2, "channels"); 
  lua_pop(       L, 1);  

  /* Register C primitives into Lua */
  lua_getglobal( L, "internal");
#define REG( x) lua_pushcfunction( L, api_##x), lua_setfield( L, -2, #x)
  REG( read);
  REG( write);
  REG( dgm_read);
  REG( dgm_write);
  REG( close);
  REG( shutdown);
  REG( get);
  REG( put);
  REG( get_channel_env);
  REG( channel_tostring);
  REG( get_channel_state);
#undef REG
  // internal is left on top of stack

  /* Register [__tostring] and [__index] metamethods. */
  lua_newtable(  L);                              // Create channel metatable
  lua_pushcfunction( L, api_channel_tostring);   // channel->string conv func.
  lua_setfield(  L, -2, "__tostring");              // set tostring metafield
  lua_pushvalue( L, -1);                                         // Duplicate
  lua_setfield(  L, LUA_REGISTRYINDEX, "channel");         // Put in registry
  lua_setfield(  L, -2, "channel_metatable"); // And export channel metatable
  lua_pop(       L, 1);                                      // Drop internal


  LUAW_LOAD_CHUNK( L, channels);
  return 0;
}


#if 0 ////////////////////////////////////////////////////////////////////////
      /// TEMPLATE ///

/****************************************************************************/
/*  Function   :  api_()                                         */
/*--------------------------------------------------------------------------*/
/*  Object :  Wrapper around channel method wip_().                 */
/*                                                                          */
/*            Pushes back the numeric status returned by wip_shutdown().    */
/*                                                                          */
/*  Return : number of results pushed on the stack (1).                     */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int api_ (lua_State *L){
  wip_channel_t c = luaW_checkchannel( L, 1);
  return 1;
}

#endif ///////////////////////////////////////////////////////////////////////



