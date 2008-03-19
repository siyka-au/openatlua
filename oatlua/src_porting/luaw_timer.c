#include "wiplua.h"

static void evh_timer( u8 tid) {
  extern lua_State *L;
  char *event;
  
  /* Table proc.timers[tid] */
  lua_getglobal( L, "proc");       // proc
  lua_getfield(  L, -1, "timers"); // proc, proc.timers
  lua_remove( L, -2);              // drop proc
  lua_pushinteger( L, tid);        // proc.timers, tid
  lua_gettable( L, -2);            // proc.timers, proc.timers[tid]
  
  /* Send the event as a signal */
  lua_getfield( L, -1, "event");   // proc.timers[tid], proc.timers[tid].event
  lua_remove(   L, -2);            // drop proc.timers[tid]
  event = luaL_checkstring( L, -1);
  luaW_signal_str( L, "timer", event, 0);

  lua_pop( L, 1); // drop  proc.timers[tid].event

  if( '@' == event[0]) { // Non-cyclic timer: remove from proc.timers
    

    /* Table proc.timers is at idx -1 */

    lua_pushinteger( L, tid); // Key
    lua_pushnil( L);          // Value
    lua_settable( L, -3);     // proc.timers[tid] = nil
  }
  lua_pop( L, 1); // drop proc.timers
}

/* Kill an event by name */
static int api_stop_timer( lua_State *L) {
  char *event = luaL_checkstring( L, 1);

  /* Table */
  lua_getglobal( L, "proc");
  lua_getfield(  L, -1, "timers");
  lua_remove( L, -2);
  
  lua_pushnil( L);  /* first key */
  while( lua_next( L, -2) != 0) {
    /* 'key' is at index -2 and 'value' at index -1 */
    lua_getfield( L, -1, "event");
    if( ! strcmp( luaL_checkstring( L, -1), event)) {
      /* Event to suppress found. Stack = proc.timers, tid, V, V.event */
      adl_tmr_t *tmr;
      lua_getfield( L, -2, "adl_tmr_t");
      tmr = (adl_tmr_t*) luaL_checkinteger( L, -1);
      adl_tmrUnSubscribe( tmr, evh_timer, ADL_TMR_TYPE_100MS);

      lua_pop( L, 3); // drop all but proc.timers and tid
      lua_pushnil( L);
      lua_settable( L, -3); // remove dead event

      return 0;
    }
    lua_pop( L, 2); // drop V and V.event
  }
  /* Failed to retrive the timer */
  wip_debug("[LUAW] tried to kill an inexistent timer\n");
  return 0;
}

static int api_set_timer( lua_State *L) {
  int i = luaL_checkinteger( L, 1);
  char event[16];
  adl_tmr_t         *tmr;
  
  if( i >= 0) {
    adl_rtcTimeStamp_t timestamp;
    adl_rtcTime_t      time;
    int                seconds, tenths;
    
    tmr = adl_tmrSubscribe( FALSE, i, ADL_TMR_TYPE_100MS, evh_timer);
    if( ! tmr) { luaL_error( L, "Can't create ADL timer"); return 0; }
    
    adl_rtcGetTime( & time);
    adl_rtcConvertTime( & time, & timestamp, ADL_RTC_CONVERT_TO_TIMESTAMP);
    seconds  = timestamp.TimeStamp;
    tenths   = timestamp.SecondFracPart * 10 / 0x8000;
    seconds += i / 10;
    tenths  += i % 10;
    if( tenths>=10) { seconds++; tenths-=10; }    
    sprintf( event, "@%i.%i", seconds, tenths);
    
  } else {
    static int timer_cyclic_idx = 0;

    // Cyclic timer
    i = -i;

    tmr = adl_tmrSubscribe( TRUE, i, ADL_TMR_TYPE_100MS, evh_timer);
    if( ! tmr) { luaL_error( L, "Can't create ADL timer"); return 0; }

    sprintf( event, "C%i", ++timer_cyclic_idx);
  }

  /* Table */
  lua_getglobal( L, "proc");
  lua_getfield(  L, -1, "timers");
  lua_remove( L, -2);
  
  /* key */
  lua_pushinteger( L, tmr->TimerId);
  
  /* Value */
  lua_createtable( L, 0, 2);
  lua_pushinteger( L, (int) tmr);
  lua_setfield( L, -2, "adl_tmr_t");
  lua_pushstring( L, event);
  lua_setfield( L, -2, "event");
  
  lua_settable( L, -3);
  lua_pop(      L,  1);
  
  lua_pushstring( L, event);
  return 1;
}


#if __OAT_API_VERSION__ >= 600

int api_watchdog_sleep( lua_State *L) {
  int duration = luaL_checknumber( L, 1);
  int result   = adl_wdPut2Sleep( ADL_TMR_S_TO_TICK( duration/10));
  lua_pushnumber( L, result);
  return 1;
}

int api_watchdog_awake( lua_State *L) {
  int result = adl_wdAwake ();
  lua_pushnumber( L, result);
  return 1;
}

#define VS_HANDLE_UNSUBSCRIBED -123
static int vs_handle = VS_HANDLE_UNSUBSCRIBED;

int api_varispeed_boost( lua_State *L) {
  if( VS_HANDLE_UNSUBSCRIBED == vs_handle) vs_handle = adl_vsSubscribe();
  if( vs_handle < 0) { lua_pushboolean( L, FALSE); return 1; }
  adl_vsSetClockMode( vs_handle, ADL_VS_MODE_BOOST);
  lua_pushboolean( L, TRUE);
  return 1;
}

int api_varispeed_standard( lua_State *L) {
  if( VS_HANDLE_UNSUBSCRIBED == vs_handle) vs_handle = adl_vsSubscribe();
  if( vs_handle < 0) { lua_pushboolean( L, FALSE); return 1; }
  adl_vsSetClockMode( vs_handle, ADL_VS_MODE_STANDARD);
  lua_pushboolean( L, TRUE); 
  return 1;
}

int api_varispeed_unsubscribe( lua_State *L) {
  if( vs_handle < 0) { lua_pushboolean( L, FALSE); return 1; }
  adl_vsUnsubscribe( vs_handle);
  vs_handle = VS_HANDLE_UNSUBSCRIBED;
  lua_pushboolean( L, TRUE); 
  return 1;
}

#endif

int luaopen_timer( lua_State *L) {
  lua_getglobal( L, "proc");
  lua_newtable(  L);
  lua_setfield(  L, -2, "timers");
  lua_pop(       L, 1);
#define REG( x) lua_pushcfunction( L, api_##x); lua_setfield( L, -2, #x)
  lua_getglobal( L, "internal");
  REG( set_timer);
  REG( stop_timer);
#if __OAT_API_VERSION__ >= 600
  REG( watchdog_sleep);
  REG( watchdog_awake);
  REG( varispeed_boost);
  REG( varispeed_standard);
  REG( varispeed_unsubscribe);
#endif
  lua_pop( L, 1); // Drop internal
  return 0;
#undef REG
}
