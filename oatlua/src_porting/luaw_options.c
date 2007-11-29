#include "wiplua.h"

#define LUA_RET_INT( n) \
  do { lua_pushinteger( L, n); return 1; } while( 0)

typedef enum optType_e { 
  OPT_TYPE_STRING, 
  OPT_TYPE_LSTRING, 
  OPT_TYPE_ADDR,
  OPT_TYPE_U8,
  OPT_TYPE_U16,
  OPT_TYPE_U32,
  OPT_TYPE_S8,
  OPT_TYPE_S16,
  OPT_TYPE_S32,
  OPT_TYPE_BOOL
} optType_e;


/****************************************************************************/
/*  Function   : name2copt()                                                */
/*--------------------------------------------------------------------------*/
/*  Object :      Convert channel option name into the corresponding C enum */
/*                                                                          */
/*  Return : The enum.                                                      */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* name               | x |   |   | the option name                         */
/*--------------------+---+---+---+-----------------------------------------*/
/* type               |   |   | x | the type of data held by this option.   */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int name2copt(char *name, optType_e *type){
  if( ! *name) return WIP_COPT_END;
  switch( *name) {
#define CASE( optnum, name2, opttype)       \
    if( ! strcmp( name, name2)) {           \
      if( type) *type = OPT_TYPE_##opttype; \
      return optnum; }
  case 'a':
    CASE( WIP_COPT_ACCOUNT, "account", STRING);
    CASE( WIP_COPT_ADDR, "addr", ADDR);
//    CASE( WIP_COPT_AUTH_TYPE, "auth_type", xxx);
    break;
  case 'b':
//    CASE( WIP_COPT_BACKLOG, "backlog", NUMBER);
//    CASE( WIP_COPT_BCC_REC, "bcc_rec", xxx);
    CASE( WIP_COPT_BOUND, "bound", BOOL);
    break;
  case 'c':
//    CASE( WIP_COPT_CC_REC, "cc_rec", xxx);
    CASE( WIP_COPT_CHECKSUM, "checksum", BOOL);
    break;
  case 'd':
    CASE( WIP_COPT_DONTFRAG, "dontfrag", BOOL);
    break;
  case 'e':
    CASE( WIP_COPT_ERROR, "error", S32);
    break;
  case 'f':
    CASE( WIP_COPT_FILE_NAME, "file_name", STRING);
//    CASE( WIP_COPT_FTP_MODE, "ftp_mode", xxx);
    break;
  case 'h':
//    CASE( WIP_COPT_HTTP_HEADER, "http_header", xxx);
//    CASE( WIP_COPT_HTTP_HEADER_LIST, "http_header_list", xxx);
//    CASE( WIP_COPT_HTTP_METHOD, "http_method", xxx);
//    CASE( WIP_COPT_HTTP_PROXY_PORT, "http_proxy_port", NUMBER);
//    CASE( WIP_COPT_HTTP_PROXY_STRADDR, "http_proxy_straddr", STRING);
//    CASE( WIP_COPT_HTTP_STATUS_CODE, "http_status_code", NUMBER);
//    CASE( WIP_COPT_HTTP_STATUS_REASON, "http_status_reason", STRING);
//    CASE( WIP_COPT_HTTP_VERSION, "http_version", xxx);
    break;
  case 'i':
    CASE( WIP_COPT_INTERVAL, "interval", U32);
    break;
  case 'k':
    CASE( WIP_COPT_KEEPALIVE, "keepalive", BOOL);
    break;
//  case 'l':
//    CASE( WIP_COPT_LIST_PLUGIN, "list_plugin");
//    CASE( WIP_COPT_LOCAL, "local");
//    break;
//Je sais pas pourquoi, il ne les trouve pas?!...
//  case 'm':
//    CASE( WIP_COPT_MAILSIZE, "mailsize", NUMBER);
//    CASE( WIP_COPT_MAXSEG, "maxseg", NUMBER);
//    break;
  case 'n':
//    CASE( WIP_COPT_NB_MAILS, "nb_mails", NUMBER); // Pas trouve?!
    CASE( WIP_COPT_NODELAY, "nodelay", BOOL);
//    CASE( WIP_COPT_NO_HEADER, "no_header", BOOL);
    CASE( WIP_COPT_NREAD, "nread", U32);
    CASE( WIP_COPT_NWRITE, "nwrite", U32);
    break;
  case 'p':
    CASE( WIP_COPT_PASSIVE, "passive", BOOL);
    CASE( WIP_COPT_PASSWORD, "password", STRING);
    CASE( WIP_COPT_PEEK, "peek", BOOL);
//    CASE( WIP_COPT_PEER, "peer");
    CASE( WIP_COPT_PEER_ADDR, "peer_addr", ADDR);
    CASE( WIP_COPT_PEER_PORT, "peer_port", U16);
    CASE( WIP_COPT_PEER_STRADDR, "peer_straddr", LSTRING);
    CASE( WIP_COPT_PORT, "port", U16);
  break;
  case 'r':
    CASE( WIP_COPT_RCV_BUFSIZE, "rcv_bufsize", U32);
    CASE( WIP_COPT_RCV_LOWAT, "rcv_lowat", U32);
    CASE( WIP_COPT_RCV_TIMEOUT, "rcv_timeout", U32);
//    CASE( WIP_COPT_REC, "rec", xxx);
    CASE( WIP_COPT_REPEAT, "repeat", S32);
    CASE( WIP_COPT_RESET_CEV_READ, "reset_cev_read", BOOL);
    CASE( WIP_COPT_RESET_CEV_WRITE, "reset_cev_write", BOOL);
//    CASE( WIP_COPT_RESTART, "restart", xxx);
    break;
  case 's':
//    CASE( WIP_COPT_SENDER, "sender", STRING);
//    CASE( WIP_COPT_SENDERNAME, "sendername", STRING);
    CASE( WIP_COPT_SND_BUFSIZE, "snd_bufsize", U32);
    CASE( WIP_COPT_SND_LOWAT, "snd_lowat", U32);
    CASE( WIP_COPT_STRADDR, "straddr", LSTRING);
//    CASE( WIP_COPT_SUBJ, "subj", STRING);
//    CASE( WIP_COPT_SUPPORT_GETFILE, "support_getfile", xxx);
//    CASE( WIP_COPT_SUPPORT_PUTFILE, "support_putfile", xxx);
//    CASE( WIP_COPT_SUPPORT_READ, "support_read", xxx);
//    CASE( WIP_COPT_SUPPORT_WRITE, "support_write", xxx);
    break;
  case 't':
    CASE( WIP_COPT_TOS, "tos", U8);
    CASE( WIP_COPT_TRUNCATE, "truncate", BOOL);
    CASE( WIP_COPT_TTL, "ttl", U8);
//    CASE( WIP_COPT_TYPE, "type", xxx);
    break;
  case 'u':
    CASE( WIP_COPT_USER, "user", STRING);
    break;
#undef CASE
  }
  return WIP_COPT_END;
}

/****************************************************************************/
/*  Function   : name2netopt()                                              */
/*--------------------------------------------------------------------------*/
/*  Object : Convert a stack option name into the corresponding C enum      */
/*  Return : The enum.                                                      */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* name               | x |   |   | the option name                         */
/*--------------------+---+---+---+-----------------------------------------*/
/* type               |   |   | x | the type of data held by this option.   */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int name2netopt(char *name, optType_e *type){
  if( ! *name) return WIP_NET_OPT_END;
  switch( *name) {
#define CASE( optnum, name2, opttype)       \
    if( ! strcmp( name, name2)) {           \
      if( type) *type = OPT_TYPE_##opttype; \
      return WIP_NET_OPT_##optnum; }
  case 'a':
//    CASE( ARP_TABLE_MAX, "arp_table_max", );
//    CASE( ARP_EXPIRE, "arp_expire", );
    break;
  case 'b':
    CASE( BUF_MAX, "buf_max", U16);
    break;
  case 'd':
    CASE( DEBUG_PORT, "debug_port", S32);
    break;
  case 'i':
//    CASE( IP_MULTI_MAX, "multi_max", XXX);
    CASE( IP_FRAG_TIMEO, "ip_frag_timeo", U16);
    CASE( IP_ROUTE_MAX, "route_max", U16);
    CASE( IP_TTL, "ip_ttl", U8);
    CASE( IP_TOS, "ip_tos", U8);
    break;
  case 'r':
    CASE( RSLV_CACHE_MAX, "rslv_cache_max", U16);
    CASE( RSLV_QUERY_MAX, "rslv_query_max", U16);
    break;
  case 's':
    CASE( SOCK_MAX, "sock_max", U16);
    CASE( TCP_MAXINITWIN, "tcp_maxinitwin", U16);
    CASE( TCP_MIN_MSS, "tcp_min_mss", U16);
    break;
#undef CASE
  }
  return WIP_NET_OPT_END;
}


/****************************************************************************/
/*  Function   : name2bopt()                                                */
/*--------------------------------------------------------------------------*/
/*  Object : Convert a bearer option name into the corresponding C enum     */
/*  Return : The enum.                                                      */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* name               | x |   |   | the option name                         */
/*--------------------+---+---+---+-----------------------------------------*/
/* type               |   |   | x | the type of data held by this option.   */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int name2bopt(char *name, optType_e *type){
  if( ! *name) return WIP_BOPT_END;
  switch( *name) {
#define CASE( optnum, name2, opttype)       \
    if( ! strcmp( name, name2)) {           \
      if( type) *type = OPT_TYPE_##opttype; \
      return WIP_BOPT_##optnum; }
  case 'a':
    CASE(GPRS_APN, "apn", STRING);
    break;

  case 'c':
    CASE(GPRS_CID, "cid", U8);
    break;

  case 'd':
    CASE(GPRS_DATACOMP, "datacomp", BOOL);
    CASE(DIAL_MSNULLMODEM, "dial_msnullmodem", BOOL);
    CASE(DIAL_PHONENB, "dial_phonenb", STRING);
    CASE(DIAL_RINGCOUNT, "dial_ringcount", U16);
    CASE(DIAL_SPEED, "dial_speed", U32);
    break;
  
  case 'e':
    CASE(ERROR, "error", S8);
    break;

  case 'g':
    CASE(GPRS_APN, "gprs_apn", STRING);
    CASE(GPRS_CID, "gprs_cid", U8);
    CASE(GPRS_HEADERCOMP, "gprs_headercomp", BOOL);
    CASE(GPRS_DATACOMP, "gprs_datacomp", BOOL);
    break;

  case 'h':
    CASE(GPRS_HEADERCOMP, "headercomp", BOOL);
    break;
    
  case 'i':
//    CASE(IFINDEX, "ifindex", );
    CASE(IP_ADDR, "ip_addr", ADDR);
//    CASE(IP_DHCP, "ip_dhcp", );
    CASE(IP_DNS1, "ip_dns1", ADDR);
    CASE(IP_DNS2, "ip_dns2", ADDR);
    CASE(IP_DST_ADDR, "ip_dst_addr", ADDR);
//    CASE(IP_GW, "ip_gw", ADDR);
//    CASE(IP_NETMASK, "ip_netmask", ADDR);
    CASE(IP_SETDNS, "ip_setdns", BOOL);
    CASE(IP_SETGW, "ip_setgw", BOOL);
    break;

  case 'l':
    CASE(LOGIN, "login", STRING);
    break;

  case 'n':
    CASE(NAME, "name", STRING);
    break;

  case 'p':
    CASE(PASSWORD, "password", STRING);
    CASE(PPP_CHAP, "ppp_chap", BOOL);
    CASE(PPP_ECHO, "ppp_echo", BOOL);
    CASE(PPP_MSCHAP1, "ppp_mschap1", BOOL);
    CASE(PPP_MSCHAP2, "ppp_mschap2", BOOL);
    CASE(PPP_PAP, "ppp_pap", BOOL);
    break;

  case 'r':
    CASE(RESTART, "restart", BOOL);
    break;

  case 't':
//    CASE(TYPE, "type", );
    break;

#undef CASE
  }
  return WIP_BOPT_END;
}

/* I hate C type syntax... */
#define VAR_RET_TYPE_CALL( retsize, func, args)              \
  ( (retsize)==32 ? ((s32 (*) (void *x, ...))(func)) args :    \
    (retsize)== 8 ? ((s8  (*) (void *x, ...))(func)) args : -1 )

static int generic_getopt( lua_State *L, 
                           void* (*checker)( lua_State *L, int narg),
                           int   (*name2opt)(char *name, optType_e *type),
                           int   (*getopts) (void *x, ...),
                           int   retsize) {
  int       r;
  void     *obj     = checker ? checker( L, 1) : NULL;
  char     *optname = luaL_checkstring( L, 2);
  optType_e opttype;
  int       optenum = name2opt( optname, & opttype);

  if( 0 == optenum) return 0;

  switch( opttype) {

  case OPT_TYPE_STRING:{
    char buffer[128];
    r = VAR_RET_TYPE_CALL( retsize, getopts, ( obj, optenum, buffer, 0));
    if( OK != r) return 0;
    lua_pushstring( L, buffer);
    return 1; }

  case OPT_TYPE_LSTRING:{
    char buffer[128];
    r = getopts( obj, optenum, buffer, sizeof( buffer), 0);
    if( OK != r) return 0;
    lua_pushstring( L, buffer);
    return 1; }

  case OPT_TYPE_ADDR:{
    wip_in_addr_t addr;
    char straddr[16];
    r = VAR_RET_TYPE_CALL( retsize, getopts, ( obj, optenum, & addr, 0));
    if( OK != r) return 0;
    wip_inet_ntoa( addr, straddr, sizeof( straddr));
    lua_pushstring( L, straddr);
    return 1;}

#define CASE( T, t)                        \
  case OPT_TYPE_##T:{                      \
    t n;                                   \
    r = VAR_RET_TYPE_CALL( retsize,        \
        getopts, ( obj, optenum, & n, 0)); \
    if( OK != r) return 0;                 \
    lua_pushinteger( L, n);                \
    return 1; }

    CASE( U8,  u8);
    CASE( U16, u16);
    CASE( U32, u32);
    CASE( S8,  s8);
    CASE( S16, s16);
    CASE( S32, s32);
    CASE( BOOL, bool);
#undef CASE
  }
  return 0;
}
 
static int generic_setopt( lua_State *L, 
                           void* (*checker)( lua_State *L, int narg),
                           int   (*name2opt)(char *name, optType_e *type),
                           int   (*setopts) (void *x, ...),
                           int   retsize) {
  int       r;
  void     *obj     = checker ? checker( L, 1) : NULL;
  char     *optname = luaL_checkstring( L, 2);
  optType_e opttype;
  int       optenum = name2opt( optname, & opttype);
  if( 0 == optenum) LUA_RET_INT( -1);
  switch( opttype) {
    
  /* String setting doesn't take a length */
//  case OPT_TYPE_LSTRING:{
//    int size;
//    char *val = luaL_checklstring( L, 3, & size);
//    r = setopts( obj, optenum, val, size, 0);
//    if( OK != r) return 0;
//    lua_pushboolean( L, 1);
//    return 1; }
    
  case OPT_TYPE_STRING:{
    char *val = luaL_checkstring( L, 3);
    r = VAR_RET_TYPE_CALL( retsize, setopts, ( obj, optenum, val, 0));
    if( OK != r) LUA_RET_INT( r);
    LUA_RET_INT( OK); }

  case OPT_TYPE_ADDR:{
    char *straddr = luaL_checkstring( L, 3);
    wip_in_addr_t addr;
    bool r = wip_inet_aton( straddr, & addr);
    if( ! r) LUA_RET_INT( WIP_CERR_INVALID);
    r = VAR_RET_TYPE_CALL( retsize, setopts, ( obj, optenum, addr, 0));
    if( OK != r) LUA_RET_INT( r);    
    LUA_RET_INT( OK); }

  case OPT_TYPE_U8:
  case OPT_TYPE_U16:
  case OPT_TYPE_U32:
  case OPT_TYPE_S8:
  case OPT_TYPE_S16:
  case OPT_TYPE_S32:
  case OPT_TYPE_BOOL: {
    int n = luaL_checkint( L, 3);
    r = VAR_RET_TYPE_CALL( retsize, setopts, ( obj, optenum, n, 0));
    if( OK != r) LUA_RET_INT( r);
    lua_pushboolean( L, 1);
    LUA_RET_INT( r);
  }
  }
  LUA_RET_INT( -2);
}  

static int api_ch_setopt( lua_State *L) {
  return generic_setopt( L, luaW_checkchannel, name2copt, wip_setOpts, 32);
}

static int api_bearer_setopt( lua_State *L) {
  return generic_setopt( L, luaW_checkbearer, name2bopt, wip_bearerSetOpts, 8);
}

static int api_ch_getopt( lua_State *L) {
  return generic_getopt( L, luaW_checkchannel, name2copt, wip_getOpts, 32);
}

static int api_bearer_getopt( lua_State *L) {
  return generic_getopt( L, luaW_checkbearer, name2bopt, wip_bearerGetOpts, 8);
}

int luaopen_options( lua_State *L) {
  /* Register C primitives into Lua */
  lua_getglobal( L, "internal");
#define REG( x) lua_pushcfunction( L, api_##x), lua_setfield( L, -2, #x)
  REG( bearer_getopt);
  REG( bearer_setopt);
//  REG( net_getopt);
//  REG( net_setopt);
  REG( ch_getopt);
  REG( ch_setopt);
#undef REG
}










