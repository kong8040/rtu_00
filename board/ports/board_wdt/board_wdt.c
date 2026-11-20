/*
 * SP706R hardware watchdog feeding (WDI = PB1).
 *
 * A hard timer toggles PB1 every 300ms, so the dog is fed even while threads
 * are busy during start-up. It only runs at boot when USE_HARD_WATCHDOG is
 * defined in board_wdt.h. The application stops it with board_wdt_stop() once
 * it feeds the dog itself.
 */

#include <rtthread.h>
#include <stdlib.h>
#include <drv_gpio.h>
#include "board_wdt.h"

#define WDT_WDI_PIN         GET_PIN(B, 1)
#define WDT_FEED_PERIOD_MS  300

static rt_timer_t wdt_timer = RT_NULL;
static rt_uint8_t wdt_level = 0;

void board_wdt_feed(void)
{
    wdt_level = !wdt_level;
    rt_pin_write(WDT_WDI_PIN, wdt_level ? PIN_HIGH : PIN_LOW);
}

static void wdt_timer_cb(void *parameter)
{
    board_wdt_feed();
}

int board_wdt_start(void)
{
    rt_pin_mode(WDT_WDI_PIN, PIN_MODE_OUTPUT);

    if (wdt_timer == RT_NULL)
    {
        wdt_timer = rt_timer_create("wdt", wdt_timer_cb, RT_NULL,
                                    rt_tick_from_millisecond(WDT_FEED_PERIOD_MS),
                                    RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_HARD_TIMER);
        if (wdt_timer == RT_NULL)
            return -RT_ENOMEM;
    }

    return rt_timer_start(wdt_timer);
}

void board_wdt_stop(void)
{
    if (wdt_timer != RT_NULL)
        rt_timer_stop(wdt_timer);
}

static int board_wdt_init(void)
{
#ifdef USE_HARD_WATCHDOG
    return board_wdt_start();
#else
    return 0;
#endif
}
INIT_PREV_EXPORT(board_wdt_init);

static void board_wdt(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("usage: board_wdt <0|1>   (1 start feeding, 0 stop feeding, the board resets in about 1.6s)\n");
        return;
    }

    if (atoi(argv[1]))
        rt_kprintf("wdt feed start: %d\n", board_wdt_start());
    else
    {
        board_wdt_stop();
        rt_kprintf("wdt feed stopped\n");
    }
}
MSH_CMD_EXPORT(board_wdt, start or stop feeding the SP706R: board_wdt <0|1>);
