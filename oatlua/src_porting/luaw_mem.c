#include "wiplua.h"
#include "lgc.h"
#include "lapi.h"
#include "lstate.h" // for G( ) macro

#define MAX( x, y) ((x)>=(y)?(x):(y))

static void ASSERT( int x) {
  if( ! x) {
    wip_debug("ASSERT FAILURE in Lua memory handling; i'm dead");
    for(;;);
  }
}

/* The poolset is a table of [poolset_nb] pools, with the following properties:
 * - min_block_size are increasing;
 * - max_block_size are increasing;
 * - their data is stored between poolset_heap and poolset_heap + poolset_heap_len
 * - no pool has a max_block_size bigger than poolset_max_size
 */

typedef luaW_memPool pool;
static pool *poolset          = NULL; // pools
static int   poolset_nb       = 0;    // number of pools
static u8   *poolset_heap     = NULL; // where pool botfields and data are stored
static u32   poolset_heap_len = 0;    // total size of the heap
static u16   poolset_max_size = 0;    // max of the pools' max_block_size

/* Amount of memory reserved on the heap when requesting [requested] bytes. */
static reserved_size( int requested) {
  return ((requested + 16 + 31) & ~31); 
}

#define MONITOR_MEMORY
#ifdef MONITOR_MEMORY

/* Memory requested by Lua. */
static int USED_MEM_MAX   = 0;
static int USED_MEM_NOW   = 0;

/* Memory taken from ADL heap, including wasted space. */
static int HEAP_MEM_MAX = 0;
static int HEAP_MEM_NOW = 0;

/* Memory wasted on ADL heap. */
static int LOST_MEM_MAX = 0;
static int LOST_MEM_NOW = 0;

/* Memory taken from mem pools, including wasted space. */
static int POOL_MEM_MAX = 0;
static int POOL_MEM_NOW = 0;

/* Logarithmic report of granted memory allocation requests,
 * up to 2^MEM_PROFILE_LOG_MAX bytes, both on heap and in pools. 
 * Cell #i holds the number of segments between (2^i)+1 and 2^(i+1) bytes long. 
 * Therefore, a segment of size n is registered in cell # log2(n-1). 
 * Sizes have to be >= 2 (in practice they're >=4). */
#define MEM_PROFILE_LOG_MAX  31
static int MEM_PROFILE_LOG   [MEM_PROFILE_LOG_MAX]   = { 0 };

/* Report of granted memory allocation requests with a granularity of 4 bytes,
 * up to 4*MEM_PROFILE_4_MAX bytes, both on heap and in pools. 
 * Cell #i holds the number of segments between 4*i-3 and 4*i bytes long.
 * Therefore, a segment of size n is registered in cell # (n-1)/4 + 1. 
 * Sizes have to be >= 0 (in practice they're >=4). */
#define MEM_PROFILE_4_MAX    (256/4 + 1)
static s16 MEM_PROFILE_4     [MEM_PROFILE_4_MAX] = { 0 };

static int log2( int x) { 
    int i = 0; 
    while( x) { x>>=1; i++; }
    return i; 
}

int luaW_memDisp( lua_State *L) {
  int i;
  /* Print quick summary. */
  wip_debug( "\n[LUAW][MEM] Memory profile:\n"
             " * %6i bytes requested             (max=%6i)\n"
             " * %6i bytes reserved              (max=%6i)\n"
             " * %6i bytes reserved on the pools (max=%6i)\n"
             " * %6i bytes reserved on the heap  (max=%6i)\n"
             " * %6i bytes wasted on the heap    (max=%6i)\n"
             "\nLogarithmic logs (size_min; size_max; #segments):\n",
             USED_MEM_NOW, USED_MEM_MAX,
             HEAP_MEM_NOW+POOL_MEM_NOW, HEAP_MEM_MAX+POOL_MEM_MAX,
             POOL_MEM_NOW, POOL_MEM_MAX,
             HEAP_MEM_NOW, HEAP_MEM_MAX,
             LOST_MEM_NOW, LOST_MEM_MAX);
  

  /* Print logarithmic logs. */
  for( i=0; i<MEM_PROFILE_LOG_MAX; i++)
    if( MEM_PROFILE_LOG[i])
      wip_debug( "   %6i; %6i; %6i\n", (1<<i)+1, 2<<(i+1), MEM_PROFILE_LOG[i]);
  

  /* Print precise logs for small sizes. */
  wip_debug( "\nPrecise logs up to %i bytes (size_min; size_max; #segments):\n", 
             4 * (MEM_PROFILE_4_MAX-1));

  for( i=0; i<MEM_PROFILE_4_MAX; i++) {
    if( MEM_PROFILE_4[i])
      wip_debug( "%6i; %6i; %6i\n", 4*i-3, 4*i, MEM_PROFILE_4[i]);
  }

  /* Compute and print the filling levels of each mempool */
  wip_debug( "\nPool occupation levels:\n");
  for( i=0; i<poolset_nb; i++) {
    int j, x=0;
    for( j=0; j<poolset[i].block_nb; j++) {
      if( poolset[i].bitfield[j/32] & (1 << (j % 32))) x++;
    }
    wip_debug(" * pool %3i..%3i: %3i of %3i blocks free (%i%%)\n", 
      poolset[i].min_block_size, poolset[i].max_block_size,
      x, poolset[i].block_nb, x*100/poolset[i].block_nb);
  }

  wip_debug( "\n");
  return 0;
}

#else
int luaW_memDisp( lua_State *L) { 
  wip_debug( "[LUA][MEM] Memory profiling disabled\n"); return 0; 
}
#endif



/****************************************************************************/
/* Memory pools                                                             */
/*                                                                          */
/* adl_memGet() wastes a lot of memory on smaller memory allocations;       */
/* therefore we try to reserve them in pools, whose size can be configured  */
/* by the application.                                                      */
/*                                                                          */
/* The principle of the pools is that they hold an array of objects which   */
/* all have the same size; whether a block is free or occupied is indicated */
/* by a single bit, in a bitfield at the beginning of the pool.             */
/* The number of objects has to be a multiple of 32.                        */
/*                                                                          */
/****************************************************************************/

//FIXME: data pointer could be recomputed from bitfield address systematically


/**********************************************************************************/
static void *pool_malloc( pool *p) {
  u32 i, j, word, index;
  u32 bitfield_size = p->block_nb / 32; // nb of u32 words in the bitfield

  /* Find a word with a bit up in the bitfield */
  for( i=0; i<bitfield_size; i++) if( p->bitfield[i]) break;
  if( i>=bitfield_size) return NULL; /* No more memory in pool. */

  /* find the first bit up in the word. After this, 
   * index == offset of corresponding free block. */
  word  = p->bitfield[i];
  index = 32*i;
  j     = 1;
  while( ! (word & j)) { j<<=1; index++; }

  //wip_debug( "MALLOC %i/%i, W%iB%x\n", p->max_block_size, index, i, j);

  ASSERT( p->bitfield[i] & j);
  
  /* Reserve and return the block. */
  p->bitfield[i] &= ~j;
  return (void*) (p->data + p->max_block_size*index);
}

/**********************************************************************************/
static void pool_free( pool *p, void *ptr) {
  int index = ((u8*)ptr - p->data) / p->max_block_size;

  if( index < 0 || index >= p->block_nb) {
    wip_debug("[LUAW] ERROR: mem pool asked to free a pointer which doesn't "
              "belong to it.\n");
    return;
  }

  //wip_debug( "FREE   %i/%i, W%iB%x\n", p->max_block_size, index, index/32, 1<<(index%32));
  
  ASSERT( ! (  p->bitfield[index/32] & (1 << (index % 32))));

  /* push the corresponding bit back up. */
  p->bitfield[index/32] |= 1 << (index % 32);
}

static int pool_contains( pool *p, void *ptr) {
  return (u8*) ptr >= p->data && 
         (u8*) ptr <  p->data + p->max_block_size*p->block_nb;
}
/**********************************************************************************/
static void *poolset_malloc( u16 size) {
  int i = 0;
  if( size > poolset_max_size) return NULL;
  while( poolset[i].max_block_size < size) i++;
  for( ;  i<poolset_nb;  i++) {
    u8 *p;
    if( poolset[i].min_block_size > size) return NULL;
    p = pool_malloc( poolset + i);
    if( p) {
#ifdef MONITOR_MEMORY
      //wip_debug( "[WIP][MEM] POOL +%i\n", size);
      POOL_MEM_NOW += poolset[i].max_block_size;
      POOL_MEM_MAX  = MAX( POOL_MEM_MAX, POOL_MEM_NOW);
#endif
      return p;
    }
  }
  return NULL;
}

/**********************************************************************************/
static void poolset_free( void *ptr, u16 size) {
  int i = 0;
  for( i=0; i<poolset_nb; i++) {
    if( pool_contains( poolset+i, ptr)) {
      pool_free( poolset+i, ptr);
#ifdef MONITOR_MEMORY
      //wip_debug( "[WIP][MEM] POOL -%i\n", size);
      POOL_MEM_NOW -= poolset[i].max_block_size;
#endif
      return;
    }
  }
  wip_debug("[LUAW] ERROR: mem poolset asked to free a pointer which doesn't "
            "belong to it.\n");
}

static int poolset_contains( void *ptr) {
  return (u8*) ptr >= poolset_heap && 
         (u8*) ptr < poolset_heap + poolset_heap_len;
}

static void poolset_reset() {
  poolset=poolset_heap=NULL; poolset_nb=poolset_heap_len=poolset_max_size=0;
}

/**********************************************************************************/
static void *mux_malloc( u32 size) {
  void *p;
  /* Attempt to allocate in a pool. */
  p = poolset_malloc( size);
  /* poolset_malloc() takes care of POOL_MEM_XXX stats. */
  if( ! p) {
    /* Didn't work ==> heap allocation. */
    p = adl_memGet( size);
    if( ! p) return NULL; // Complete failure!

    /* Successful heap allocation. */
#ifdef MONITOR_MEMORY
    //wip_debug( "[WIP][MEM] HEAP +%i\n", size);
    HEAP_MEM_NOW += reserved_size( size);
    HEAP_MEM_MAX  = MAX( HEAP_MEM_MAX, HEAP_MEM_NOW);
    LOST_MEM_NOW += reserved_size( size) - size;
    LOST_MEM_MAX  = MAX( LOST_MEM_MAX, LOST_MEM_NOW);
#endif
  }

  /* Successful alloc, either on heap or from pool.*/
#ifdef MONITOR_MEMORY 
  { int idx4 = (size-1)/4+1, idxlog = log2(size-1);
    USED_MEM_NOW += size;
    USED_MEM_MAX  = MAX( USED_MEM_MAX, USED_MEM_NOW);
    if( idx4   < MEM_PROFILE_4_MAX)   MEM_PROFILE_4  [idx4]   ++;
    if( idxlog < MEM_PROFILE_LOG_MAX) MEM_PROFILE_LOG[idxlog] ++; }
#endif
  return p;
}

/**********************************************************************************/
static void mux_free( void *ptr, int size) {
  if( poolset_contains( ptr)) {
    poolset_free( ptr, (u16) size);
    /* poolset_free() takes care of POOL_MEM_XXX stats. */
  } else {
    adl_memRelease( ptr);
#ifdef MONITOR_MEMORY
    //wip_debug( "[WIP][MEM] HEAP -%i\n", size);
    HEAP_MEM_NOW -= reserved_size( size);
    LOST_MEM_NOW -= reserved_size( size) - size;
#endif
  }
#ifdef MONITOR_MEMORY
  { int idx4 = (size-1)/4+1, idxlog = log2(size-1);
    USED_MEM_NOW -= size;
    if( idx4   < MEM_PROFILE_4_MAX)   MEM_PROFILE_4  [idx4]   --;
    if( idxlog < MEM_PROFILE_LOG_MAX) MEM_PROFILE_LOG[idxlog] --; }
#endif
}

/* Return TRUE iff there's no need to perform the reallocation */
/* WARNING: realloc messes up memory allocation measures. When a block
 * is reallocated without moving, the dispatch of memory allocation by
 * 4 bytes words, and possibly also the logarithmic one, are wrong.
 * This doesn't significantly alter the general application profile, 
 * however, so it's not worth to build up a complex fix. */
static bool mux_realloc( void *ptr, int osize, int nsize) {

  // Disabled for now: I'm not that confident into my memory hanlding yet,
  // So I prefer to remove everything non-mandatory.
  return FALSE;
  
  if( poolset_contains( ptr)) {
     int i;
     for( i=0; i<poolset_nb; i++) {
       if( pool_contains( poolset+i, ptr)) {
         return nsize >= poolset[i].min_block_size && 
                nsize <= poolset[i].max_block_size;
       }
     }
     ASSERT( FALSE);
     return FALSE; // To avoid warnings.
  } else { /* Not in a poolset */
    if( reserved_size( osize) == reserved_size( nsize)) return TRUE;
    //if( nsize<osize && osize*LUAW_MEM_REALLOC_WASTE_FACTOR/100>nsize) return TRUE;
    return FALSE;
  }
}

/**********************************************************************************/
int luaW_memPoolInit( u8 *data, u32 data_len, ...) {
  int i, block_nb=0, min_block_size=0, max_block_size=0;
  va_list args;

  poolset = (pool*) data;  
  poolset_nb       = 0; // updated in 1st pass
  poolset_heap_len = 0; // updated in 2nd pass
  // poolset_max_size set after 1st pass
  // poolset_heap     set after 1st pass

  /* 1st pass: set all numeric fields in pools. */
  va_start( args, data_len);
  for(i=0;;i++) {
    int minb, maxb;
    block_nb = va_arg( args, int);
    if( ! block_nb) break;
    block_nb = LUAW_ROUNDUP32( block_nb); // Block numbers must be multiple of 32
    minb = va_arg( args, int);
    maxb = va_arg( args, int);
    if( minb<min_block_size || maxb<max_block_size) {
      wip_debug( "[LUAW][MEM] ***ERROR *** blocks sizes must decrease\n\n");
      poolset_reset(); return WIP_CERR_INVALID; }
    min_block_size   = minb;
    max_block_size   = maxb;
    
    poolset[i].block_nb = block_nb;
    poolset[i].min_block_size = min_block_size;
    poolset[i].max_block_size = max_block_size;

    if( data_len < sizeof( pool)) {
      wip_debug( "[LUAW][MEM] ***ERROR *** Not enough memory\n\n");
      poolset_reset(); return WIP_CERR_MEMORY; }
    data_len -= sizeof( pool);
    poolset_nb++;
  }
  va_end( args);

  /* Between two passes: */
  poolset_max_size = max_block_size;
  poolset_heap     = data = (u8*) (poolset + poolset_nb);

  /* 2nd pass: set pool pointers and initialize bitfields. */
  /* Invariants between loops:
   * - data points to the beginning of free mem, where bitfield and 
   *   data will be allocated
   * - data_len is the remaining amount of available data
   * - poolset_heap_len is the amount of memory taken by the poolset
   *   for bitfields+data. */
  for( i=0; i<poolset_nb; i++) {
    pool *p           = poolset+i;
    int   j, mem_size = p->block_nb/8 + p->max_block_size*p->block_nb;
    wip_debug( "[LUAW][MEM] Reserving %i bytes out of %i for %i-blocks pool\n", 
               mem_size, data_len, p->max_block_size);
    if( data_len < mem_size) {
      wip_debug( "[LUAW][MEM] ***ERROR *** Not enough memory\n\n");
      poolset_reset(); return WIP_CERR_MEMORY; }
    data_len         -= mem_size;
    poolset_heap_len += mem_size;
    p->bitfield       = (u32*) data;
    p->data           = data + p->block_nb/8;
    data             += mem_size;
    for(j=0; j<p->block_nb/32; j++) p->bitfield[j] = 0xFFFFFFFF;
  }
  return OK;
}

/****************************************************************************/
/*  Function   :  luaW_alloc()                                              */
/*--------------------------------------------------------------------------*/
/*  Object : Memory handling function. This is the function called by       */
/*           lua_State when it needs to allocate/release/grow/shrink a      */
/*           block of GC-managed memory.                                    */
/*                                                                          */
/*           Current implementation is simplist, it just wraps around       */
/*           adl_mem{Get,Release}. Some smarter future version should:      */
/*           - Decide whether it's worth reallocating, esp. when a realloc  */
/*             shrinks a memory block                                       */
/*           - Perform some memory pooling for smaller memory blocks.       */
/*             There's a significant per-block overhead, so small blocks    */
/*             should rather be handled in tables, where a single bit       */
/*             indicates whether a given block is free.                     */
/*                                                                          */
/*  Return : The pointer, or NULL                                           */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*                    | x |   |   |                                         */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static bool IN_EMERGENCY_GC = FALSE;
void *luaW_alloc (void *ud, void *old_ptr, size_t osize, size_t nsize) {

  extern lua_State *L;
  void *new_ptr;
  (void)ud;
  (void)osize;

  if ( ! IN_EMERGENCY_GC && L && G(L)->totalbytes >= LUAW_MEM_ALARM_THRESHOLD) {
    IN_EMERGENCY_GC = TRUE;
    luaC_fullgc(L); 
    IN_EMERGENCY_GC = FALSE;
  }

  /* Dummy call. Yes, this does happen! */
  if( 0 == nsize && 0 == osize) { return NULL; }

  /* Free a previously used block */
  else if( 0 == nsize && NULL != old_ptr) { 
    mux_free( old_ptr, osize); return NULL;
  } 
  /* Realloc an existing block to a new size */
  else if( NULL != old_ptr) { 

    /* Beware that size can decrease as well as increase! */
    int to_recopy = osize < nsize ? osize : nsize;

    ASSERT( osize>0 && nsize>0);

    /* If it's not worth reallocating, stop here. */
    if( mux_realloc( old_ptr, osize, nsize)) return old_ptr;

    new_ptr = mux_malloc( nsize);    
    if( ! new_ptr) { 
      /*** Realloc failure ***/
#ifdef MONITOR_MEMORY
      int previous_mem = USED_MEM_NOW;
#endif

      /* Block infinite recursive calls. */
      if( IN_EMERGENCY_GC) return osize < nsize ? NULL : old_ptr;

      /* Perform an emergency GC, then retry */
      IN_EMERGENCY_GC = TRUE;
      luaC_fullgc (L);
      IN_EMERGENCY_GC = FALSE;

      wip_debug( "\n   ********************\n"
                   "   *** EMERGENCY GC ***\n"
                   "   ********************\n"
#ifdef MONITOR_MEMORY
                   "\n  (%i -> %i)\n", previous_mem, USED_MEM_NOW
#endif
                 );

      new_ptr = mux_malloc( nsize);
      if( ! new_ptr) {
        wip_debug("REALLOC FAILURE (%i->%i)\n", osize, nsize);
        if( osize > nsize) return old_ptr; else return NULL;
      }
      /* End of failed reallocation handling. If we reach this point,
       * emergency GC saved the day. */
    }

    /* Realloc success (maybe after an emergency GC) */
    memcpy( new_ptr, old_ptr, to_recopy);
    mux_free( old_ptr, osize);
    return new_ptr;
  
  } else { // ASSERT( NULL == old_ptr)
    /* Malloc */
    new_ptr = mux_malloc( nsize);
    if( ! new_ptr) { 
      /*** Malloc failure ***/
#ifdef MONITOR_MEMORY
      int previous_mem = USED_MEM_NOW;
#endif

      if( IN_EMERGENCY_GC) {
        wip_debug( "Can't malloc within emergency GC (%i)\n", nsize);
        return NULL;
      }

      IN_EMERGENCY_GC = TRUE;
      luaC_fullgc( L);
      IN_EMERGENCY_GC = FALSE;

      wip_debug( "\n   ********************\n"
                   "   *** EMERGENCY GC ***\n"
                   "   ********************\n"
#ifdef MONITOR_MEMORY
                   "\n  (%i -> %i)\n", previous_mem, USED_MEM_NOW
#endif
                 );
      new_ptr = mux_malloc( nsize);
      if( ! new_ptr) {
        wip_debug("MALLOC FAILURE (%i)\n", nsize);
        return NULL;
      }
      /* End of failed allocation handling. If we reach this point,
       * emergency GC saved the day. */
    }
    return new_ptr;    
  }
}


static int panic (lua_State *L) {
  (void) L;
  wip_debug( "PANIC: unprotected error in call to Lua API (%s)\n",
             lua_tolstring(L, -1, NULL));
  return 0;
}

static int mem( lua_State *L) {

#ifdef MONITOR_MEMORY
  lua_newtable( L);
#define SET_FIELD( NAME) \
  lua_pushinteger( L, NAME); lua_setfield( L, -2, #NAME)
#define SET_2_FIELDS( PREFIX) \
  SET_FIELD( PREFIX##_MEM_NOW); SET_FIELD( PREFIX##_MEM_MAX) 

  /* Pause the GC, so that figures are mutually consistent. */
  lua_gc( L, LUA_GCSTOP, 0);
  SET_2_FIELDS( USED);
  SET_2_FIELDS( HEAP);
  SET_2_FIELDS( LOST);
  SET_2_FIELDS( POOL);
  lua_gc( L, LUA_GCRESTART, 0);
#undef SET_2_FIELDS
#undef SET_FIELD

#else // no MEMORY_MONITOR
  lua_pushstring( L, "No memory statistics available!");
#endif // MEMORY_MONITOR

  return 1;
}

int luaopen_mem( lua_State *L) {
  lua_pushcfunction( L, mem);          lua_setglobal( L, "mem");
  lua_pushcfunction( L, luaW_memDisp); lua_setglobal( L, "memdisp");
  return 0;
}




