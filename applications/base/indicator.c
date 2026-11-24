
#include "board_gpio.h"
#include "indicator.h"

#define LED_RUN     0
#define LED_SERIAL  1
#define LED_COND    3

void indicator_run(int on)
{
    board_led_set(LED_RUN, on);
}

void indicator_serial(int on)
{
    board_led_set(LED_SERIAL, on);
}

void indicator_cond(int on)
{
    board_led_set(LED_COND, on);
}
