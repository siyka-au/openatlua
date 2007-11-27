/* lua_Number functions needed by the VM: since we don't support floats,
 * we need to provide a couple of extra primitive functions. */

#include "lua.h"


/* Mathematic primitives */
#ifndef WIN32

/* Floor and ceil are identity functions over integers. */
int floor(lua_Number x) { return x; }
int ceil (lua_Number x) { return x; }

/* This is an extremely naive implementation, but we don't really expect
 * people to use it anyway. */
lua_Number pow (lua_Number a, lua_Number b) {
  int x;
  for( x = 1; b > 0; b--) x *= a;
  return x;
}

#endif
