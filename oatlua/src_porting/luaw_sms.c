#include "wiplua.h"


static s8 handle = -1;

static bool evh_data( ascii *phonenum, ascii *timestamp, ascii *text) {
  extern lua_State *L;
  lua_newtable( L);
  lua_pushstring( L, phonenum);
  lua_setfield( L, -2, "phonenum");
  lua_pushstring( L, timestamp);
  lua_setfield( L, -2, "timestamp");
  lua_pushstring( L, text);
  lua_setfield( L, -2, "text");
  luaW_signal_str( L, "sms", "read", 1);
  return TRUE;
}

static void evh_ctrl( u8 event, u16 nb) {
  extern lua_State *L;
  switch( event) {
  case ADL_SMS_EVENT_SENDING_OK: 
    luaW_signal_str( L, "sms", "OK", 0);
    break;
  case ADL_SMS_EVENT_SENDING_ERROR: 
    lua_pushinteger( L, nb);
    luaW_signal_str( L, "sms", "ERROR", 1);
    break;
  case ADL_SMS_EVENT_SENDING_MR: 
    lua_pushinteger( L, nb);
    luaW_signal_str( L, "sms", "MR", 1);
    break;
  }
}

static int api_sms_init( lua_State *L) {
  handle = adl_smsSubscribe( evh_data, evh_ctrl, ADL_SMS_MODE_TEXT);
  lua_pushboolean( L, handle>=0);
  return 1;
}

static int api_sms_send( lua_State *L) {
  int r;
  char *phone = luaL_checkstring( L, 1);
  char *msg   = luaL_checkstring( L, 2);

  if( -1 == handle) api_sms_init( L);

  r = adl_smsSend( handle, phone, msg, ADL_SMS_MODE_TEXT);
  lua_pushinteger( L, r);
  return 1;
}

int luaopen_sms( lua_State *L) {
  lua_getglobal( L, "internal");
#define REG( x) lua_pushcfunction( L, api_##x), lua_setfield( L, -2, #x)
//  REG( sms_init);
  REG( sms_send);
#undef REG
  api_sms_init( L);
  lua_newtable( L);
  return 0;
}
