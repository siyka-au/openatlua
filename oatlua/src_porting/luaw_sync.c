/*****************************************************************************/
/* luaw_sync.c  -  Copyright Wavecom S.A. (c) 2006                           */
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

/****************************************************************************/
/* File    :   luaw_sync.h                                                  */
/*                                                                          */
/* Scope   :   porting Lua on WIP -- synchronization: signal emission from  */
/*             C to Lua.                                                    */
/*                                                                          */
/*             Depends on Lua function [wip.signal]                         */
/*                                                                          */

/*
 * $LogWavecom:$
 * --------------------------------------------------------------------------
 *  Date     | Author | Revision       | Description
 * ----------+--------+----------------+-------------------------------------
 *  XX.XX.XX | FFT    | 1.0            | Initial revision.                  
 * ----------+--------+----------------+-------------------------------------
*/

#include "wiplua.h"

/****************************************************************************/
/*  Function   :  luaW_signal_channel()                                     */
/*--------------------------------------------------------------------------*/
/*  Object : emit a signal with channel [emitter] as an emitter, and string */
/*           [event] as the message.                                        */
/*                                                                          */
/*           Will trigger rescheduling of tasks waiting for that signal,    */
/*           and execution of synchronous hooks bound to this signal.       */
/*                                                                          */
/*           This is essentially a C-over-lua wrapper, which calls          */
/*           wip.signal(emitter, event).                                    */
/*                                                                          */
/*           You can pass extra params, by pushing them on L's top of stack */
/*           before the call, and giving their number as [nargs] arg.       */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | lua state                               */
/* emitter            | x |   |   | signal emitter                          */
/* event              | x |   |   | signal message                          */
/* nargs              | x |   |   | number of xtra args stacked for signal  */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
void luaW_signal_channel( lua_State *L, wip_channel_t emitter, char *event,
                          int nargs) {
  int i;
  lua_getglobal( L, "signal");   // Push function [signal()]
  luaW_pushchannel( L, emitter); // arg #1 is the emitting channel
  lua_pushstring( L, event);     // arg #2 id the event name
  for( i=0; i<nargs; i++) lua_pushvalue( L, -(3+nargs)); // Push n xtra args
  lua_pcall( L, 2+nargs, 0, 0);  // Perform the call
  lua_pop( L, nargs);            // Drop extra arg copies
}

/****************************************************************************/
/*  Function   :  luaW_signal_str                                           */
/*--------------------------------------------------------------------------*/
/*  Object : emit a signal with string [emitter] as an emitter, and string  */
/*           [event] as the message.                                        */
/*                                                                          */
/*           Will trigger rescheduling of tasks waiting for that signal,    */
/*           and execution of synchronous hooks bound to this signal.       */
/*                                                                          */
/*           This is essentially a C-over-lua wrapper, which calls          */
/*           wip.signal(emitter, event).                                    */
/*                                                                          */
/*           You can pass extra params, by pushing them on L's top of stack */
/*           before the call, and giving their number as [nargs] arg.       */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* L                  | x |   |   | lua state                               */
/* emitter            | x |   |   | string representing the signal emitter  */
/* event              | x |   |   | signal message                          */
/* nargs              | x |   |   | number of xtra args stacked for signal  */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
void luaW_signal_str( lua_State *L, char *emitter, char *event, int nargs) {
  int i;
  lua_getglobal( L, "signal");  // Push function [signal()]
  lua_pushstring( L, emitter);  // Arg #1 = emitter string
  lua_pushstring( L, event);    // Arg #2 = event name
  for( i=0; i<nargs; i++) lua_pushvalue( L, -(3+nargs)); // Push n xtra args
  lua_pcall( L, 2+nargs, 0, 0); // Perform the call
  lua_pop( L, nargs);           // drop xtra arg copies
}

/****************************************************************************/
/*  Function   :  luaW_evh_signal                                           */
/*--------------------------------------------------------------------------*/
/*  Object : This function conforms to type [wip_eventHandler_f], and is    */
/*    intended to be passed as an event handler to channels. When attached  */
/*    to a channel, this function causes a Lua signal emission, with the    */
/*    channel as an emitter, and the name of the [ev->kind] as a signal msg.*/
/*                                                                          */
/*  WARNING: depends on a single global extern [L] lua_State.               */
/*                                                                          */
/*--------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                            */
/*--------------------+---+---+---+-----------------------------------------*/
/* ev                 | x |   |   | WIP event                               */
/* ctx                | x |   |   | User context (unused)                   */
/*--------------------+---+---+---+-----------------------------------------*/
/****************************************************************************/
#include"lstate.h"
void luaW_evh_signal( wip_event_t *ev, void *ctx) {
  extern lua_State *L;
  StkId top1 = L->top;
  //luaW_pushchannel( L, ev->channel);
  switch( ev->kind) {
  case WIP_CEV_OPEN:
  case WIP_CEV_PEER_CLOSE:
  default:
    luaW_signal_channel( L, ev->channel, luaW_eventNames [ev->kind], 0);
    break;

  case WIP_CEV_DONE:
    lua_pushinteger( L, ev->content.done.result);
    lua_pushinteger( L, ev->content.done.aux);
    luaW_signal_channel( L, ev->channel, luaW_eventNames [ev->kind], 2);
    break;

  case WIP_CEV_READ:
    lua_pushinteger( L, ev->content.read.readable);
    luaW_signal_channel( L, ev->channel, luaW_eventNames [ev->kind], 1);
    break;    

  case WIP_CEV_WRITE:
    lua_pushinteger( L, ev->content.write.writable);
    luaW_signal_channel( L, ev->channel, luaW_eventNames [ev->kind], 1);
    break;    

  case WIP_CEV_PING:
    lua_newtable( L);
    lua_pushinteger( L, ev->content.ping.packet_idx);
    lua_setfield( L, -2, "packet_idx");
    lua_pushinteger( L, ev->content.ping.response_time);
    lua_setfield( L, -2, "response_time");
    lua_pushboolean( L, ev->content.ping.timeout);
    lua_setfield( L, -2, "timeout");
    luaW_signal_channel( L, ev->channel, luaW_eventNames [ev->kind], 1);
    break;    


  case WIP_CEV_ERROR:
    /* Get error by name */
    luaW_error( L, ev->content.error.errnum);
    luaW_signal_channel( L, ev->channel, luaW_eventNames [ev->kind], 1);
    break;    
  }

  // Sometimes the stack is relocated and causes this falsely worrysome
  // warning to be sent.
  //if( top1 != L->top) {
  //  wip_debug( "\n\n\nFUCKED UP EVH, delta top = %i\n\n\n", L->top-top1);
  //}

}

