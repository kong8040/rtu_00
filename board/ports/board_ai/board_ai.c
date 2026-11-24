/*
 * 板级 AI 选通：CD4051 的三根地址线和 RTD 通道选择脚。
 * 在 INIT_BOARD_EXPORT 阶段把它们配成输出并拉低，应用启动前就有确定的电平。
 */

#include <rtthread.h>
#include <drv_gpio.h>
#include "board_ai.h"

#define AIN_S0      GET_PIN(B, 9)
#define AIN_S1      GET_PIN(E, 0)
#define AIN_S2      GET_PIN(E, 1)
#define RTD_CS      GET_PIN(A, 15)

int board_ai_select(int ch)
{
    if (ch < 0 || ch >= BOARD_AI_NUM)
        return -1;
    rt_pin_write(AIN_S0, (ch & 0x01) ? PIN_HIGH : PIN_LOW);
    rt_pin_write(AIN_S1, (ch & 0x02) ? PIN_HIGH : PIN_LOW);
    rt_pin_write(AIN_S2, (ch & 0x04) ? PIN_HIGH : PIN_LOW);
    return 0;
}

int board_ai_selected(void)
{
    return (rt_pin_read(AIN_S0) == PIN_HIGH ? 1 : 0) |
           (rt_pin_read(AIN_S1) == PIN_HIGH ? 2 : 0) |
           (rt_pin_read(AIN_S2) == PIN_HIGH ? 4 : 0);
}

static int board_ai_init(void)
{
    rt_pin_write(AIN_S0, PIN_LOW);
    rt_pin_write(AIN_S1, PIN_LOW);
    rt_pin_write(AIN_S2, PIN_LOW);
    rt_pin_write(RTD_CS, PIN_LOW);
    rt_pin_mode(AIN_S0, PIN_MODE_OUTPUT);
    rt_pin_mode(AIN_S1, PIN_MODE_OUTPUT);
    rt_pin_mode(AIN_S2, PIN_MODE_OUTPUT);
    rt_pin_mode(RTD_CS, PIN_MODE_OUTPUT);
    return 0;
}
INIT_BOARD_EXPORT(board_ai_init);
