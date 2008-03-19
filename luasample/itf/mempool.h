#ifndef __MEMPOOLS_INCLUDED__
#define __MEMPOOLS_INCLUDED__

#define K 10
u8 MEMPOOL[ LUAW_MEMPOOL_SIZE( 32*K,  8) + 
            LUAW_MEMPOOL_SIZE( 32*K, 16) +
            LUAW_MEMPOOL_SIZE( 96*K, 20) +
            LUAW_MEMPOOL_SIZE( 96*K, 24) +
            LUAW_MEMPOOL_SIZE( 32*K, 28) +
            LUAW_MEMPOOL_SIZE( 64*K, 32) +
            LUAW_MEMPOOL_SIZE( 32*K, 76) ];

#define MEMPOOL_INIT() do {                                             \
  /* Set up the memory pools: */                                        \
    wip_debug( "[LUAW][MEM] reserving %i KB for Lua mempools\n",        \
             sizeof( MEMPOOL)/1024);                                    \
  r = luaW_memPoolInit( MEMPOOL, sizeof( MEMPOOL),                      \
                        32*K, 0,   8,                                   \
                        32*K, 0,  16,                                   \
                        96*K, 0,  20,                                   \
                        96*K, 0,  24,                                   \
                        32*K, 16, 28,                                   \
                        64*K, 20, 32,                                   \
                        32*K, 49, 76,   0);                             \
  if( OK == r) wip_debug( "[LUAW][MEM] memory pools ready\n");          \
  else         wip_debug( "\n *** Messed-up memory pools! ***\n\n");    \
  adl_errSubscribe( evh_openat_error);                                  \
  } while( 0)

/* Go to emergency mode after 150Kb RAM have been spent: */
const int LUAW_MEM_ALARM_THRESHOLD = 150 * 1024; 

/* Don't barf on edl_memGet() failures: */
static bool evh_openat_error(u16 errid, ascii *msg) {
  if( ADL_ERR_MEM_GET == errid) return FALSE;
  else return TRUE;
}

#endif // __MEMPOOLS_INCLUDED__
