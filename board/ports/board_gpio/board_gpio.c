/*
 * Board level GPIO: LEDs, key and 4G power enable.
 *
 *   LED0..LED3 : PE2..PE5, active high
 *   KEY        : PE6, active low (internal pull-up)
 *   LTE_PWR_EN : PA0, active high, off at boot until the cellular module turns it on
 *
 * VCC_3V3_EN (PA3) is handled in board.c.
 */

#include <rtthread.h>
#include <stdlib.h>
#include <drv_gpio.h>
#include "board_gpio.h"

static rt_base_t led_pin[BOARD_LED_NUM];
static rt_base_t key_pin;
static rt_base_t lte_pwr_pin;

void board_led_set(int idx, int on)
{
    if (idx < 0 || idx >= BOARD_LED_NUM)
        return;
    rt_pin_write(led_pin[idx], on ? PIN_HIGH : PIN_LOW);
}

void board_led_toggle(int idx)
{
    if (idx < 0 || idx >= BOARD_LED_NUM)
        return;
    rt_pin_write(led_pin[idx], rt_pin_read(led_pin[idx]) ? PIN_LOW : PIN_HIGH);
}

int board_key_pressed(void)
{
    return rt_pin_read(key_pin) == PIN_LOW;
}

void board_lte_power(int on)
{
    rt_pin_write(lte_pwr_pin, on ? PIN_HIGH : PIN_LOW);
}

static int board_gpio_init(void)
{
    int i;

    led_pin[0] = GET_PIN(E, 2);
    led_pin[1] = GET_PIN(E, 3);
    led_pin[2] = GET_PIN(E, 4);
    led_pin[3] = GET_PIN(E, 5);
    key_pin = GET_PIN(E, 6);
    lte_pwr_pin = GET_PIN(A, 0);

    for (i = 0; i < BOARD_LED_NUM; i++)
    {
        rt_pin_mode(led_pin[i], PIN_MODE_OUTPUT);
        rt_pin_write(led_pin[i], PIN_LOW);
    }

    rt_pin_mode(key_pin, PIN_MODE_INPUT_PULLUP);

    rt_pin_mode(lte_pwr_pin, PIN_MODE_OUTPUT);
    rt_pin_write(lte_pwr_pin, PIN_LOW);

    return 0;
}
INIT_BOARD_EXPORT(board_gpio_init);

static void board_led(int argc, char **argv)
{
    int idx, val;

    if (argc < 3)
    {
        rt_kprintf("usage: board_led <0-3> <0|1|2>   (0 off, 1 on, 2 toggle)\n");
        return;
    }

    idx = atoi(argv[1]);
    val = atoi(argv[2]);
    if (idx < 0 || idx >= BOARD_LED_NUM)
    {
        rt_kprintf("led index must be 0-%d\n", BOARD_LED_NUM - 1);
        return;
    }

    if (val == 2)
        board_led_toggle(idx);
    else
        board_led_set(idx, val);
}
MSH_CMD_EXPORT(board_led, set LED: board_led <0-3> <0|1|2>);

static void board_key(void)
{
    rt_kprintf("key: %s\n", board_key_pressed() ? "pressed" : "released");
}
MSH_CMD_EXPORT(board_key, read the key state);

static void board_lte(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("usage: board_lte <0|1>   (1 = power on the 4G module)\n");
        return;
    }

    board_lte_power(atoi(argv[1]));
    rt_kprintf("lte power: %s\n", atoi(argv[1]) ? "on" : "off");
}
MSH_CMD_EXPORT(board_lte, switch 4G module power: board_lte <0|1>);
