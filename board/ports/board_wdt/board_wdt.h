#ifndef _BOARD_WDT_H_
#define _BOARD_WDT_H_

/* SP706R hardware watchdog, WDI = PB1, timeout 1.6s.
 * Define USE_HARD_WATCHDOG to enable feeding at boot.
 * Keep it undefined while debugging: halting the CPU would trigger a reset. */
/* #define USE_HARD_WATCHDOG */

/* toggle WDI once */
void board_wdt_feed(void);
/* configure PB1 as output and start the 300ms hard timer that feeds the dog */
int board_wdt_start(void);
/* stop the hard timer, the application takes over feeding */
void board_wdt_stop(void);

#endif
