/*
 * 板级 DI/DO。引脚见 board_io.h。
 * 上电时在 INIT_BOARD_EXPORT 阶段先把 DO 拉低再配成输出，避免输出口在应用启动前处于不确定状态。
 */

#include <rtthread.h>
#include <stdlib.h>
#include <string.h>
#include <drv_gpio.h>
#include "board_io.h"

static const rt_base_t di_pin[BOARD_DI_NUM] =
{
    GET_PIN(E, 7), GET_PIN(E, 8), GET_PIN(E, 9), GET_PIN(E, 10),
    GET_PIN(E, 11), GET_PIN(E, 12), GET_PIN(E, 13), GET_PIN(E, 14),
};
static const rt_base_t do_pin[BOARD_DO_NUM] =
{
    GET_PIN(D, 11), GET_PIN(D, 12), GET_PIN(D, 13), GET_PIN(D, 14),
};

int board_di_level(int ch)
{
    if (ch < 0 || ch >= BOARD_DI_NUM)
        return -1;
    return rt_pin_read(di_pin[ch]) == PIN_HIGH ? 1 : 0;
}

int board_do_get(int ch)
{
    if (ch < 0 || ch >= BOARD_DO_NUM)
        return -1;
    return rt_pin_read(do_pin[ch]) == PIN_HIGH ? 1 : 0;
}

int board_do_set(int ch, int level)
{
    if (ch < 0 || ch >= BOARD_DO_NUM)
        return -1;
    rt_pin_write(do_pin[ch], level ? PIN_HIGH : PIN_LOW);
    return 0;
}

static int board_io_init(void)
{
    int i;

    for (i = 0; i < BOARD_DO_NUM; i++)
    {
        rt_pin_write(do_pin[i], PIN_LOW);
        rt_pin_mode(do_pin[i], PIN_MODE_OUTPUT);
    }
    for (i = 0; i < BOARD_DI_NUM; i++)
    {
        rt_pin_mode(di_pin[i], PIN_MODE_INPUT_PULLUP);
    }
    return 0;
}
INIT_BOARD_EXPORT(board_io_init);

static void board_io(int argc, char **argv)
{
    int i, ch, val;

    if (argc >= 4 && strcmp(argv[1], "do") == 0)
    {
        ch = atoi(argv[2]);
        val = atoi(argv[3]);
        if (board_do_set(ch, val) != 0)
            rt_kprintf("do channel must be 0-%d\n", BOARD_DO_NUM - 1);
    }

    rt_kprintf("DI pin level:");
    for (i = 0; i < BOARD_DI_NUM; i++)
        rt_kprintf(" %d", board_di_level(i));
    rt_kprintf("\nDO pin level:");
    for (i = 0; i < BOARD_DO_NUM; i++)
        rt_kprintf(" %d", board_do_get(i));
    rt_kprintf("\n");
}
MSH_CMD_EXPORT(board_io, show DI/DO pins or set one: board_io [do <ch> <0|1>]);
