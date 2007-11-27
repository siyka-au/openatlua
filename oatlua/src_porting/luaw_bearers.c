#include "wiplua.h"

static void get_open_bearers( lua_State *L) {
  lua_getglobal( L, "proc");
  lua_getfield(  L, -1, "bearers");
  lua_remove(    L, -2);
}


/****************************************************************************/
/*  Function   :  luaW_checkbearer()                                        */
/*--------------------------------------------------------------------------*/
/*  Object :  Retrieve a bearer from userdata, checks for NULL bearers.     */
/*  Return :  the bearer.                                                   */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*  i                 | x |   |   |  Stack index where the udata is expected*/
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
wip_bearer_t luaW_checkbearer( lua_State *L, int i) {
  wip_bearer_t *ud = luaL_checkudata( L, i, "bearer");
  if( ! *ud) luaL_error( L, "Closed bearer");
  return *ud;
}

/****************************************************************************/
/*  Function   :  luaW_pushbearer()                                         */
/*--------------------------------------------------------------------------*/
/*  Object :  Push the userdata corresponding to this bearer on the stack.  */
/*  Return :  -                                                             */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*  c                 | x |   |   |  Bearer to push                         */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int luaW_pushbearer( lua_State *L, wip_bearer_t b) {

  /* Retrieve the userdata from [idx] */
  get_open_bearers( L);
  lua_pushinteger( L, (int) b);
  lua_gettable( L, -2);
  lua_remove( L, -2); /* Get rid of the table. */
  return ! lua_isnil( L, -1);
}

/****************************************************************************/
/*  Function   :  luaW_newbearer()                                          */
/*--------------------------------------------------------------------------*/
/*  Object :  Create and push a userdata corresponding to this bearer       */
/*            on the stack. Register the bearer in the open bearers table.  */
/*  Return :  -                                                             */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 | x |   |   |  Lua context.                           */
/*  c                 | x |   |   |  Bearer to create                       */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
void luaW_newbearer( lua_State *L, wip_bearer_t b, char *name) {
  wip_bearer_t *ud = (wip_bearer_t*) 
    lua_newuserdata( L, sizeof( wip_bearer_t));
  *ud = b;
  
  /* Set the metatable */
  lua_getfield( L, LUA_REGISTRYINDEX, "bearer");
  lua_setmetatable( L, -2);


  /* Create and set the environment table */
  lua_newtable(   L);
  lua_pushstring( L, name);              lua_setfield( L, -2, "name");
  lua_pushstring( L, "IP_DISCONNECTED"); lua_setfield( L, -2, "state");
  lua_setfenv(    L, -2);

  /* Register the bearer in [proc.bearers], referenced by pointer
   * and by name. */
  get_open_bearers( L);
  lua_pushinteger(  L, (int) b);
  lua_pushvalue(    L, -3); /* Duplicate bearer */
  lua_settable(     L, -3);
  lua_pushvalue(    L, -2); /* Duplicate bearer */
  lua_setfield(     L, -2, name); 
  lua_remove(       L, -1);    /* Drop the (updated) table. */

  /* What's left on the stack is only the bearer userdata */
}


static void evh_sim( u8 ev) {
  extern lua_State *L;
  char *str = "???";
  switch( ev) {
#define CASE( x) case ADL_SIM_EVENT_##x: str=#x; break
    CASE( REMOVED);
    CASE( INSERTED);
    CASE( FULL_INIT);
    CASE( PIN_ERROR);
    CASE( PIN_OK);
    CASE( PIN_WAIT);
    CASE( PIN_NO_ATTEMPT);
#undef CASE
  }
  luaW_signal_str( L, "sim", str, 0);
}

static int api_sim_init( lua_State *L) {
  char *pin = luaL_checkstring( L, 1);
  adl_simSubscribe( evh_sim, pin);
  return 0;
}

static int api_sim_get_state( lua_State *L) {
  static char *str = "???";
  switch( adl_simGetState()) {
#define CASE( x) case ADL_SIM_STATE_##x: str=#x; break
    CASE( INIT);
    CASE( REMOVED);
    CASE( INSERTED);
    CASE( FULL_INIT);
    CASE( PIN_ERROR);
    CASE( PIN_OK);
    CASE( PIN_WAIT);
#undef CASE
  }
  lua_pushstring( L, str);
  return 1;
}

/****************************************************************************/
/*  Function   :  Bearer event handler                                      */
/*--------------------------------------------------------------------------*/
/*  Object : Translate bearer events into Lua events. The emitter is the    */
/*           bearer's name; the event name is the enum name without the     */
/*           initial "WIP_BEV_"                                             */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*                    | x |   |   |                                         */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static void evh_bearer( wip_bearer_t b, s8 event, void *ctx) {
  extern lua_State *L;
  char *str = "???";
  switch( event) {
#define CASE( ev) case WIP_BEV_##ev: str=#ev; break
    CASE( CONN_FAILED);
    CASE( IP_CONNECTED);
    CASE( IP_DISCONNECTED);
    CASE( STOPPED);
#undef CASE
  }

  /* Get the bearer's environment */
  luaW_pushbearer( L, b);
  lua_getfenv(     L, -1);
  lua_remove(      L, -2);
  /* Retrieve bearer name and send the signal. */
  lua_getfield(    L, -1, "name");
  luaW_signal_str( L, luaL_checkstring( L, -1), str, 0);
  lua_remove(      L, -1); // Drop name
  /* Update bearer state. */
  lua_pushstring(  L, str);  
  lua_setfield(    L, -2, "state");
  /* Drop bearer environment. */
  lua_remove(      L, -1);
}



// FIXME: that's complete bullshit. The correct behavior is:
// * upon PPP_AUTH_PEER, read [user] and fill [secret] accordingly, then wait for connection status
// * Upon DIAL_CALL, read [phonenb] and return a number > 0 to accept call
static s8 evh_server_bearer( wip_bearer_t b, wip_bearerServerEvent_t *ev, void *ctx) {
  extern lua_State *L;
  char *name;

  /* Get the bearer's environment */
  luaW_pushbearer( L, b);
  lua_getfenv(     L, -1);
  lua_remove(      L, -2);

  /* Retrieve bearer name */
  lua_getfield( L, -1, "name");
  name = luaL_checkstring( L, -1);

  if( WIP_BEV_PPP_AUTH_PEER == ev->kind) {
    /* Retrieve password from env.auth_table[user] */
    lua_getfield( L, -2, "auth_table");
    lua_getfield( L, -1, ev->content.ppp_auth.user);
    if( lua_isnil( L, -1)) return FALSE; // unknown user
    strcpy( ev->content.ppp_auth.secret, luaL_checkstring( L, -1)); // set password
    ev->content.ppp_auth.secretlen = strlen( ev->content.ppp_auth.secret);
    lua_pop( L, 2); // drop password, auth_table
    luaW_signal_str( L, name, "PPP_AUTH_PEER", 0);
    
  } else if ( WIP_BEV_DIAL_CALL == ev->kind) {
    // For now, just accept dial calls by returning
    luaW_signal_str( L, name, "DIAL_CALL", 0);

  } else {
      wip_debug( "Unknown BEV server event\n");
  }
  lua_pop( L, 2); // drop bearer env and name
  return TRUE;
}

/****************************************************************************/
/*  Function   :  api_bearer_open()                                         */
/*--------------------------------------------------------------------------*/
/*  Object :  Create the bearer, without connecting it nor setting any      */
/*            option.                                                       */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  |   |   | x |                                         */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_bearer_open( lua_State *L) {
  int r;
  wip_bearer_t b;
  char *name = luaL_checkstring( L, 1);

  get_open_bearers( L);
  lua_getfield( L, -1, name);
  if( lua_isnil( L, -1)) {
      r = wip_bearerOpen( & b, name, evh_bearer, NULL);
      if( OK !=r) { lua_pushinteger( L, r); return 1; }
  }
  luaW_newbearer( L, b, name);
  return 1; // Return the bearer
}
  
  
/****************************************************************************/
/*  Function   :  api_bearer_start()                                        */
/*--------------------------------------------------------------------------*/
/*  Object : Start a bearer, that must have been opened with api_bearer_open*/
/*           and which should have had some cfg options set.                */
/*           event "CONNECTED" or "CONN_FAILED" will signal the next step.  */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*                    | x |   |   |                                         */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_bearer_start( lua_State *L) {
  int r;
  wip_bearer_t b = luaW_checkbearer( L, 1);
  //wip_debug( "\nbearer_start(): SIM STATE = %i\n\n", adl_simGetState());
  r = wip_bearerStart( b);
  lua_pushinteger( L, r); 
  return 1;
}

static int api_bearer_start_server( lua_State *L) {
  wip_bearer_t b = luaW_checkbearer( L, 1);
  int r = wip_bearerStartServer( b, evh_server_bearer, NULL);
  lua_pushinteger( L, r); 
  return 1;
}

static int api_bearer_answer( lua_State *L) {
  wip_bearer_t b = luaW_checkbearer( L, 1);
  int r = wip_bearerAnswer( b, evh_server_bearer, NULL);
  lua_pushinteger( L, r); 
  return 1;
}

static int api_bearer_stop( lua_State *L) {
  wip_bearer_t b = luaW_checkbearer( L, 1);
  int r = wip_bearerStop( b);
  lua_pushinteger( L, r);
  return 1;
}

static int api_bearer_close( lua_State *L) {
  wip_bearer_t b = luaW_checkbearer( L, 1);
  char *name;
  
  /* Retrieve bearer name */
  lua_getfenv(  L, 1);
  lua_getfield( L, -1, "name");
  lua_remove(   L, -2);
  name = luaL_checkstring( L, -1);
  
  /* Remove from proc */
  lua_getglobal(   L, "proc");
  lua_getfield(    L, -1, "bearers");
  lua_remove(      L, -2);
  lua_pushinteger( L, (int) b);
  lua_pushnil(     L);
  lua_settable(    L, -3);
  lua_pushnil(     L);
  lua_setfield(    L, -2, name);

  wip_bearerClose( b);
  return 0;
}

int luaopen_bearers( lua_State *L) {
  lua_getglobal( L, "internal");
#define REG( x) lua_pushcfunction( L, api_##x), lua_setfield( L, -2, #x)
  REG( sim_init);
  REG( sim_get_state);
  REG( bearer_open);
  REG( bearer_start);
  REG( bearer_start_server);
  REG( bearer_answer);
  REG( bearer_stop);
  REG( bearer_close);
#undef REG
  // internal is still on the stack

  lua_newtable(  L);
  lua_pushvalue( L, -1);
  lua_setfield(  L, LUA_REGISTRYINDEX, "bearer"); // put in registry bearer
  lua_setfield(  L, -2, "bearer_metatable"); // put in internal.bearer_metatable
  lua_pop(       L, 1); // drop internal

  LUAW_LOAD_CHUNK( L, bearers);

  return 0;
}
