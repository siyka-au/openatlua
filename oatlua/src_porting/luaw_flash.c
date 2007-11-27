#include "wiplua.h"
#include "adl_global.h"

/****************************************************************************/
/*  Function   :  api_flash_create()                                        */
/*--------------------------------------------------------------------------*/
/*  Object : Initialize flash entry (i.e. do the ADL subscription)          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_flash_create( lua_State *L) {
  char *handle = luaL_checkstring( L, 1);
  int   cellnb = luaL_optinteger( L, 2, 256);
  int r;
  r = adl_flhSubscribe( handle, cellnb);
  lua_pushinteger( L, r);
  return 1;
}

/****************************************************************************/
/*  Function   :  api_flash_get()                                           */
/*--------------------------------------------------------------------------*/
/*  Object : Retrieve a flash object from its index                         */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_flash_get( lua_State *L) {
  char *handle = luaL_checkstring( L, 1);
  int   i      = luaL_checkinteger( L, 2);
  int   r, size;
  u8   *buffer;

  size = adl_flhExist( handle, i);
  
  if( size <= 0) return 0;

  //wip_debug("Get %i bytes from index %i of flash object %s\n", size, i, handle);

  buffer = adl_memGet( size);
  if( ! buffer) luaL_error( L, "Can't allocate buffer to retrieve from flash");
  r = adl_flhRead( handle, i, size, buffer);
  if( OK != r) {
    adl_memRelease( buffer);
    luaL_error( L, "Can't read from flash");
  }

  //wip_debug("Got it: '%s'\n", buffer);

  lua_pushlstring( L, buffer, size);
  adl_memRelease( buffer);
  return 1;
}

/****************************************************************************/
/*  Function   :  api_flash_set()                                           */
/*--------------------------------------------------------------------------*/
/*  Object : Store a string under a given index in flash                    */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_flash_set( lua_State *L) {
  char *handle = luaL_checkstring( L, 1);
  int   i      = luaL_checkinteger( L, 2);
  int   size;
  char *string = luaL_checklstring( L, 3, & size);
  int   r;

  //wip_debug("Set %i bytes in index %i of flash object %s: '%s'\n", size, i, handle, string);

  r = adl_flhWrite( handle, i, size, string);
  if( OK != r) luaL_error( L, "Can't write to flash");
  return 0;
}

/****************************************************************************/
/*  Function   :  api_flash_reset()                                         */
/*--------------------------------------------------------------------------*/
/*  Object :  Remove the object with given index from flash.                */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_flash_reset( lua_State *L) {
  char *handle = luaL_checkstring( L, 1);
  int   i      = luaL_checkinteger( L, 2);
  int r;
  r = adl_flhErase( handle, i);
  if( OK != r) luaL_error( L, "Can't erase object from flash");
  return 0;
}

/****************************************************************************/
/*  Function   :  api_flash_get_nbcells()                                   */
/*--------------------------------------------------------------------------*/
/*  Object : Retrieve a flash object from its index                         */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_flash_get_nbcells( lua_State *L) {
  char *handle = luaL_checkstring( L, 1);
  int r = adl_flhGetIDCount( handle);
  lua_pushinteger( L, r);
  return 1;
}



/****************************************************************************/
/*  Function   :  luaopen_flash_write()                                     */
/*--------------------------------------------------------------------------*/
/*  Object :  Register flash writing functions.                             */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int luaopen_flash_write( lua_State *L) {
  lua_getglobal( L, "internal");
#define REG( x) lua_pushcfunction( L, api_##x), lua_setfield( L, -2, #x)
  REG( flash_create);
  REG( flash_set);
  REG( flash_reset);
#undef REG
  lua_pop( L, 1); // drop internal
  LUAW_LOAD_CHUNK( L, flash_write);
  return 0;
}
  

/****************************************************************************/
/*  Function   :  luaopen_flash_read()                                      */
/*--------------------------------------------------------------------------*/
/*  Object :  Register flash reading functions.                             */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int luaopen_flash_read( lua_State *L) {
  lua_getglobal( L, "internal");
#define REG( x) lua_pushcfunction( L, api_##x), lua_setfield( L, -2, #x)
  REG( flash_get);
  REG( flash_get_nbcells);
#undef REG
  lua_pop( L, 1); // drop internal
  LUAW_LOAD_CHUNK( L, flash_read);
  return 0;
}
