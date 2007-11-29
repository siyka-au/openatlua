#ifndef __WIPLUA_H_INCLUDED__
#define __WIPLUA_H_INCLUDED__

/* Remove dependency to WIP FCM */
#define OATLUA_DISABLE_WIP_FCM

#include "adl_global.h"
#include "wip.h"
#include "wip_smtp.h"
#include "wip_pop3.h"
#include "wip_http.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#define LUAW_V24_MAX_NSEG      3
#define LUAW_BUFF_SEGMENT_SIZE 256
#define LUAW_FLASH_HANDLE      "luaw"
#define LUAW_FLASH_CELL_NB     256
extern const char **luaW_eventNames;
extern const char **luaW_shutdownDirectionNames;
extern const char **luaW_stateNames;

/* Channels */
wip_channel_t luaW_checkchannel( lua_State *L, int i);
int           luaW_pushchannel(  lua_State *L, wip_channel_t c);
void          luaW_newchannel(   lua_State *L, wip_channel_t c);
void          luaW_error( lua_State *L, wip_error_t errnum);

/* Bearers */
wip_bearer_t luaW_checkbearer( lua_State *L, int i);
int          luaW_pushbearer(  lua_State *L, wip_bearer_t b);
void         luaW_newbearer(   lua_State *L, wip_bearer_t b, char *name);

/* Synchronization */
void luaW_signal_channel( lua_State *L, wip_channel_t emitter, char *event, int nargs);
void luaW_signal_str( lua_State *L, char *emitter, char *event, int nargs);
void luaW_evh_signal( wip_event_t *ev, void *ctx);

/* Memory */

/* You'll have to define this yourself in your application:
 * If Lua ever reserves more than this amount of memory, 
 * it will become hyper-agressive on garbage collection until
 * it comes back under the threshold. */
extern const int LUAW_MEM_ALARM_THRESHOLD;
#define LUAW_MEM_REALLOC_WASTE_FACTOR 75
int   luaW_memPoolInit( u8 *data, u32 data_len, ...);
int   luaW_memDisp( lua_State *L);
void *luaW_alloc (void *ud, void *old_ptr, size_t osize, size_t nsize);

/* Round up a number x to the multiple of 32 immediately >= x */
#define LUAW_ROUNDUP32( x) (((x)+31 >> 5) << 5)

#define LUAW_MEMPOOL_SIZE( nb_blocks, max_size) \
  (sizeof( struct luaW_memPool) + \
   LUAW_ROUNDUP32(nb_blocks)/8  + \
   LUAW_ROUNDUP32(nb_blocks)*(max_size))

typedef struct luaW_memPool {
  u32   block_nb;
  u16   min_block_size;
  u16   max_block_size;
  u32  *bitfield;
  u8   *data;
}  luaW_memPool;

/* Library registration funcs */
int luaopen_strict      ( lua_State *L);
int luaopen_scheduling  ( lua_State *L);
int luaopen_options     ( lua_State *L);
int luaopen_channels    ( lua_State *L);
int luaopen_tcp         ( lua_State *L);
int luaopen_flash_read  ( lua_State *L);
int luaopen_flash_write ( lua_State *L);
int luaopen_mem         ( lua_State *L);
int luaopen_sms         ( lua_State *L);
int luaopen_timer       ( lua_State *L);
int luaopen_tcp         ( lua_State *L);
int luaopen_shell       ( lua_State *L);
int luaopen_bearers     ( lua_State *L);
int luaopen_print       ( lua_State *L);
int luaopen_misc        ( lua_State *L);
int luaopen_at          ( lua_State *L);
int luaopen_rawflash    ( lua_State *L);

int  luaW_start( luaL_Reg *init);
int  luaW_stop( void);
int  luaW_run( char *src);
int  luaW_lrun( char *src, size_t len);
s16  luaW_atLuaCmdSubscribe( void);

int luaW_load_precompiled_chunk( lua_State *L, void *chunk,
                                 int chunk_size, char *chunk_name);



#define LUAW_LOAD_CHUNK( L, name) do {                  \
    extern const char *LUAW_CHUNK_##name;               \
    extern const int   LUAW_CHUNKSIZE_##name;           \
    luaW_load_precompiled_chunk( L, LUAW_CHUNK_##name,  \
                                 LUAW_CHUNKSIZE_##name, \
                                 "CHUNK/" #name);       \
  } while( 0)

#define LUAW_MAKE_CHUNK_LOADER(  name)          \
  int luaopen_##name( lua_State *L) {           \
    LUAW_LOAD_CHUNK( L, name);                  \
    return 0;                                   \
  }

#endif
