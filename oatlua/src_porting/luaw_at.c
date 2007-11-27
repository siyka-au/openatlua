/*****************************************************************************/
/* luaw_at.c  -  Copyright Wavecom S.A. (c) 2006                             */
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
 * File    :   luaw__at.c
 *
 * Bindings to handle AT commands and unsolicited responses in Lua.
 *
 */

#include "wiplua.h"

/****************************************************************************/
/*  Function   :                                                            */
/*--------------------------------------------------------------------------*/
/*  Object : Called whenever an unsolicited response arrives.               */
/*           Just calls Lua function [internal.evh_unso].                   */
/*  Return : TRUE (continue to dispatch the unso response).                 */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* u                  | x |   |   | unsolicited response description.       */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static bool evh_unso( adl_atUnsolicited_t *u) {
  extern lua_State *L;
  char *str = u->StrData; // unsolicited msg content
  char event[64];         // where to store the event string if less than 64 chars long
  char *dynevent = event; // pointer to event, or an adl_memGet()'d buffer if >=64 bytes
  char *col;              // idx of the ':' char in msg
  int evlen;              // length of the event name (between '+' and ':')
  if( strncmp( str, "\r\n+", 3)) goto bad_format;
  str += 3; // skip "\r\n+"
  col = strchr( str, ':');
  if( ! col) goto bad_format;
  evlen = col - str;
  if( evlen > sizeof(event) - 1) 
    dynevent = adl_memGet( evlen);
  strncpy( dynevent, str, evlen);
  dynevent[evlen]='\0';
  lua_pushstring( L, col+2);
  luaW_signal_str( L, "at", dynevent, 1);
  if( event != dynevent) adl_memRelease( dynevent);
  return TRUE;

 bad_format:  
  wip_debug( "[LUAW] Badly formatted unso\n"); 
  return TRUE; 
}

/****************************************************************************/
/*  Function   :                                                            */
/*--------------------------------------------------------------------------*/
/*  Object : Called with each response to an AT cmd sent through Lua.       */
/*  Return : FALSE (don't further dispatch the response).                   */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* r                  | x |   |   | response description.                   */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static bool evh_cmd( adl_atResponse_t *r) {
  extern lua_State *L;
  bool final = adl_strIsTerminalResponse( r->RspID);
  lua_pushinteger( L, r->RspID);
  lua_pushinteger( L, r->Dest);
  lua_pushlstring( L, r->StrData, r->StrLength - 1);
  luaW_signal_str( L, "atresponse", final ? "final" : "intermediate", 3);
  return FALSE;  
}

/****************************************************************************/
/*  Function   : api_at_signalunso()                                        */
/*--------------------------------------------------------------------------*/
/*  Object :  Start or stop reporting unsolicited responses as Lua signals. */
/*            depending on whether its argumetn is true (enable) or         */
/*            false (disable).                                              */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  |   |   | x | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_at_signalunso( lua_State *L) {
  int on = lua_toboolean( L, 1);
  int r = (on ? adl_atUnSoSubscribe:adl_atUnSoUnSubscribe)( "", evh_unso);
  lua_pushinteger( L, r);
  return 1;
}

/****************************************************************************/
/*  Function   : api_at_cmd()                                               */
/*--------------------------------------------------------------------------*/
/*  Object : Send an AT command. Hanlding of responses will be done by      */
/*           callback [evh_cmd].                                            */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  |   |   | x | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
static int api_at_cmd( lua_State *L) {
  char *string = luaL_checkstring( L, 1);
  int r;
  r = adl_atCmdCreate( string, TRUE, evh_cmd, "*", NULL);
  lua_pushinteger( L, r);
  return 1;
}

/****************************************************************************/
/*  Function   :                                                            */
/*--------------------------------------------------------------------------*/
/*  Object :  Register internal AT handling commands.                       */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/*  L                 |   |   | x | Lua state                               */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
int luaopen_at( lua_State *L) {
  lua_getglobal( L, "internal");
#define REG( x) lua_pushcfunction( L, api_##x), lua_setfield( L, -2, #x)
  REG( at_signalunso);
  REG( at_cmd);
#undef REG
  lua_pop( L, 1); // drop internal
  LUAW_LOAD_CHUNK( L, at);
  return 0;
}

