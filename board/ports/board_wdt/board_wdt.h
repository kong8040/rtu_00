#ifndef _BOARD_WDT_H_
#define _BOARD_WDT_H_

/* SP706R hardware watchdog, WDI = PB1, timeout 1.6s.
 * Feeding starts automatically at boot. While debugging, disconnect WDI physically:
 * halting the CPU stops the feeding and would reset the board. */

/* toggle WDI once */
void board_wdt_feed(void);
/* configure PB1 as output and start the 300ms hard timer that feeds the dog */
int board_wdt_start(void);
/* stop the hard timer, the application takes over feeding */
void board_wdt_stop(void);

#endif
