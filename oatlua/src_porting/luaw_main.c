/*****************************************************************************/
/* luaw_main.c  -  Copyright Wavecom S.A. (c) 2006                           */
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
 * File    :   luaw_main.c
 *
 *
 *
 */

#include "wiplua.h"
#include "lualib.h"

lua_State *L = (lua_State *) NULL;

static int api_trace( lua_State *L) {
  wip_debug( "[LUAW] %s\n", luaL_checkstring( L, 1));
  return 0;
}

static int set_debug( lua_State *L) {
  //int r;
  return 0;
}

static int loadCBuffer( lua_State *L) {
  char *buffer = lua_topointer( L, lua_upvalueindex( 1));
  int   size   = lua_tointeger( L, lua_upvalueindex( 2));
  char *name   = lua_tostring(  L, lua_upvalueindex( 3));
  int   r      = luaL_loadbuffer( L, buffer, size, name);
  if( OK == r) {
    // function sucessfully created, eval it
    lua_pushstring( L, name);
    r = lua_pcall( L, 1, 0, 0);
  }
  lua_pushinteger( L, r);
  return 1;
}

#if 0 // not used anymore
static void preload_chunk( lua_State  *L, 
                           const char *chunk, 
                           const int   chunksize, 
                           char       *name) {

  wip_debug( "[LUAW] preload chunk %s\n", name);
  lua_getglobal(         L, "package");
  lua_getfield(          L, -1, "preload");
  lua_remove(            L, -2);
  lua_pushlightuserdata( L, chunk);
  lua_pushinteger(       L, chunksize);
  lua_pushstring(        L, name);
  lua_pushcclosure(      L, loadCBuffer, 3);
  lua_setfield(          L, -2, name);
  lua_remove(            L, -1);
}
#endif

static int panic (lua_State *L);

LUAW_MAKE_CHUNK_LOADER( strict)
LUAW_MAKE_CHUNK_LOADER( scheduling)
LUAW_MAKE_CHUNK_LOADER( shell)
LUAW_MAKE_CHUNK_LOADER( print)
LUAW_MAKE_CHUNK_LOADER( rawflash)
LUAW_MAKE_CHUNK_LOADER( misc)

int luaW_start( luaL_Reg *init) {
  int r;

  if( L) return -1;
  L = lua_newstate(luaW_alloc, NULL);
  if( ! L) return -2;
  lua_atpanic( L, & panic);

  /* Create [internal] and [proc] */
  lua_newtable(  L); lua_setglobal( L, "internal"); 
  lua_newtable(  L); lua_setglobal( L, "proc"); 

  /* Set the trace primitive */
  lua_pushcfunction( L, api_trace); lua_setglobal( L, "trace");

  /* Run init functions */
  lua_gc( L, LUA_GCCOLLECT, 0);
  for( ; init && init->func; init++) {
    int mem;
    mem = lua_gc( L, LUA_GCCOUNT, 0) * 1024 + lua_gc( L, LUA_GCCOUNTB, 0);
    wip_debug( "[LUAW] load library %s...", init->name);
    lua_pushcfunction( L, *init->func);
    lua_pushstring( L, init->name);
    lua_call( L, 1, 0);
    lua_gc( L, LUA_GCCOLLECT, 0);
    mem = lua_gc( L, LUA_GCCOUNT, 0) * 1024 + lua_gc( L, LUA_GCCOUNTB, 0) - mem;
    wip_debug( "uses %i bytes\n", mem);

  }

  r = luaL_dostring( L, "print_indent=2");
 
  return 0;
}

int luaW_stop( void) {
  L = NULL;
  wip_debug( "NOT IMPLEMENTED");
  return -1;
}

int luaW_run( char *src) {
  extern lua_State *L;
  int r;
  if( ! L) return -1;
  lua_getglobal( L, "run");
  r = luaL_loadstring( L, src);
  if( OK != r) {
    wip_debug( "[LUAW] luaW_run() syntax error: %s\n", luaL_checkstring( L, -1));
    return r;
  }
  lua_pcall( L, 1, 0, 0); // call run(loadstring(src))
  return OK;
}

int luaW_lrun( char *src, size_t len) {
  extern lua_State *L;
  int r;
  if( ! L) return -1;
  lua_getglobal( L, "run");
  r = luaL_loadbuffer(L, src, len, "buffer");
  if( OK != r) {
    wip_debug( "[LUAW] luaW_lrun() error: %s\n", luaL_checkstring( L, -1));
    return r;
  }
  lua_pcall( L, 1, 0, 0); // call run(loadstring(src))
  return OK;
}

static int panic (lua_State *L) {
  wip_debug ("PANIC: unprotected error in call to Lua API (%s)\n",
             lua_tostring( L, -1));
  return 0;
}

static void evh_atcmd( adl_atCmdPreParser_t *p) {

#define AT_ERROR( n) {                       \
  adl_atSendStdResponseExt(                  \
     ADL_AT_PORT_TYPE( p->Port, ADL_AT_RSP), \
     ADL_STR_ERROR, n);                      \
     return; }

  int r;
  char *src = ADL_GET_PARAM( p, 0);

  if( ! L) AT_ERROR( 901); // lua not started

  r = luaW_run( src);
    
  if( r) AT_ERROR( 902); // exec or compile error

  adl_atSendStdResponse( ADL_AT_RSP, ADL_STR_OK);

#undef AT_ERROR
}

s16 luaW_atLuaCmdSubscribe( void) {
  return adl_atCmdSubscribe( "AT+LUA", evh_atcmd, 
    ADL_CMD_TYPE_PARA | 0x0011);
}


int luaW_load_precompiled_chunk( lua_State *L, void *chunk,
                                 int chunk_size, char *chunk_name) {

  //wip_debug( "[LUAW] load bytecode chunk %s\n", chunk_name); 

  lua_getglobal( L, "debug");
  lua_getfield(  L, -1, "traceback");
  lua_remove(    L, -2);  
  
  luaL_loadbuffer(   L, chunk, chunk_size, chunk_name);
  if( lua_pcall(     L, 0, 0, -2)) {
      wip_debug( "[LUAW] ERROR!\n");
      lua_getglobal( L, "trace");
      lua_pushvalue( L, -2);
      lua_call(      L, 1, 0);
      lua_pop(       L, 1);
      return -1;
  }
  lua_pop(          L, 1); // Pop debug.traceback
  return OK;
}
