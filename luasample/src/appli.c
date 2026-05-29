/*****************************************************************************/
/* appli.c  -  Copyright Wavecom S.A. (c) 2006                               */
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

#include "adl_global.h"
#include "wip.h"
#include "wiplua.h"
#include "mempool.h"


/* Shell authentication:
 * =====================
 * - if WANT_LOGIN_PASSWORD_SHELL_AUTH is defined, the telnet server 
 *   requests a login and a password before granting a shell.
 * - if WANT_PASSWORD_SHELL_AUTH is defined, the telnet server 
 *   requests a password (but no login name) before granting a shell.
 * - if neither are defined,  there is no shell authentication. 
 *   Everyone can therefore freely log into the system;
 *   this is convenient while developping, but not suitable for
 *   deployment.
 */

// #define WANT_LOGIN_PASSWORD_SHELL_AUTH
// #define WANT_PASSWORD_SHELL_AUTH

/***************************************************************************/
/*  Mandatory variables                                                    */
/*-------------------------------------------------------------------------*/
/*  wm_apmCustomStackSize                                                  */
/*-------------------------------------------------------------------------*/
/***************************************************************************/
#if __OAT_API_VERSION__ >= 400
const u16 wm_apmCustomStackSize = 4096*2;
#else
u32 wm_apmCustomStack[1024];
const u16 wm_apmCustomStackSize = sizeof(wm_apmCustomStack);
#endif

/* Table of Lua modules to load at boot time: */
static const luaL_Reg BOOT_TIME_MODULES[] = {

  /* Lua standard libs */
  { "base",        luaopen_base        },
  { "table",       luaopen_table       },
  { "string",      luaopen_string      },
  { "package",     luaopen_package     },
  { "debug",       luaopen_debug       },

  /* Turn undeclared global variables into errors. */
  { "strict",      luaopen_strict      },

  /* Multitasking core (mandatory) */
  { "scheduling",  luaopen_scheduling  },

  /* Timer events */
  { "timer",       luaopen_timer       },

  /* WIP: */
  { "options",     luaopen_options     },
  { "channels",    luaopen_channels    },
  { "bearers",     luaopen_bearers     },
  { "tcp",         luaopen_tcp         },

  /* Flash objects handling: */
  { "flash_read",  luaopen_flash_read  },
  { "flash_write", luaopen_flash_write },
  { "rawflash",    luaopen_rawflash    },

  /* Misc stuff. */
  { "shell",       luaopen_shell       },
  { "misc",        luaopen_misc        },
  { "at",          luaopen_at          },
  { "mem",         luaopen_mem         },
  { "print",       luaopen_print       },
  { "sms",         luaopen_sms         },
  { NULL, NULL } };


/***************************************************************************/
/*  Function   : adl_main                                                  */
/*-------------------------------------------------------------------------*/
/*  Object     : Customer application initialisation                       */
/*                                                                         */
/*-------------------------------------------------------------------------*/
/*  Variable Name     |IN |OUT|GLB|  Utilisation                           */
/*--------------------+---+---+---+----------------------------------------*/
/*  InitType          | x |   |   |  Application start mode reason         */
/*--------------------+---+---+---+----------------------------------------*/
/***************************************************************************/
void adl_main ( adl_InitType_e InitType ) {
  int r;

  TRACE (( 1, "Embedded Application : Main" ));

  /* Initialize the IP stack */
  r = wip_netInitOpts( 
      WIP_NET_OPT_SOCK_MAX,   12,
      WIP_NET_OPT_DEBUG_PORT, WIP_NET_DEBUG_PORT_UART1, /* WIP traces on UART1 */
      WIP_NET_OPT_END);
 
  /* Perform memory-related initializations */
  MEMPOOL_INIT();
  /* Start Lua engine */
  luaW_start( BOOT_TIME_MODULES); 
  /* Register AT command AT+LUA="..." */
  luaW_atLuaCmdSubscribe(); 
  /* Start PPP server on UART2 */
  luaW_run( 

    "global ('LOCAL_ADDR', 'PEER_ADDR', 'PPP_UART', 'LOGIN', 'PASSWORD') "

    "LOCAL_ADDR = LOCAL_ADDR or '192.168.192.4' "
    "PEER_ADDR  = PEER_ADDR  or '192.168.192.5' "
    "PPP_UART   = PPP_UART   or 'UART2' "
    "LOGIN      = LOGIN      or 'wipuser' "
    "PASSWORD   = PASSWORD   or '123456' "

#ifdef WANT_LOGIN_PASSWORD_SHELL_AUTH
    "wip.shell.auth = { "
    "  method = 'basic', "
    "  users = { [LOGIN] = PASSWORD } } "

#elif defined(WANT_PASSWORD_SHELL_AUTH)
    "wip.shell.auth = { method = 'basic', password=PASSWORD } "

#endif

    "wip.shell.telnet_server(23) "
    "wip.bearer_server (PPP_UART, { "
    "  auth_table  = { [LOGIN]=PASSWORD }, "
    "  ip_addr     = LOCAL_ADDR, "
    "  ip_dst_addr = PEER_ADDR })");
}
