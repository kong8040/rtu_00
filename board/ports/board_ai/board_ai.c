/*
 * 板级 AI：CD4051 的三根地址线和 RTD 通道选择脚，以及 CS1237 采样。
 * 地址线在 INIT_BOARD_EXPORT 阶段配成输出并拉低，应用启动前就有确定的电平。
 */

#include <rtthread.h>
#include <drv_gpio.h>
#include "cs1237.h"
#include "board_ai.h"

#define AIN_S0          GET_PIN(B, 9)
#define AIN_S1          GET_PIN(E, 0)
#define AIN_S2          GET_PIN(E, 1)
#define RTD_CS          GET_PIN(A, 15)
/*
 * 选通后等待输入稳定。模拟建立只要几微秒（56 Ω 对 10 nF 的时间常数 0.56 µs），
 * 真正要等的是 CS1237 的 Σ-Δ 数字滤波器重建：10 Hz 时一个转换周期 100 ms，
 * 数据手册要求切换通道后至少 3 个周期，这里留 4 个周期（400 ms）
 */
#define SETTLE_MS       400     /* 选通后等待输入稳定 */

int board_ai_select(int ch)
{
    if (ch < 0 || ch >= BOARD_AI_NUM)
        return BOARD_AI_ERR_ARG;
    rt_pin_write(AIN_S0, (ch & 0x01) ? PIN_HIGH : PIN_LOW);
    rt_pin_write(AIN_S1, (ch & 0x02) ? PIN_HIGH : PIN_LOW);
    rt_pin_write(AIN_S2, (ch & 0x04) ? PIN_HIGH : PIN_LOW);
    return BOARD_AI_OK;
}

int board_ai_selected(void)
{
    return (rt_pin_read(AIN_S0) == PIN_HIGH ? 1 : 0) |
           (rt_pin_read(AIN_S1) == PIN_HIGH ? 2 : 0) |
           (rt_pin_read(AIN_S2) == PIN_HIGH ? 4 : 0);
}

int board_ai_init(void)
{
    /* 位置、增益、速度：参考输出关、PGA 1、10 Hz、输入通道 */
    return cs1237_init(REF_OUT_OFF, PGA_1, ADC_CH, SP_10HZ) == 0 ? BOARD_AI_OK : BOARD_AI_ERR_INIT;
}

int board_ai_sample(int ch, int32_t *code)
{
    if (code == NULL)
        return BOARD_AI_ERR_ARG;
    if (board_ai_select(ch) != BOARD_AI_OK)
        return BOARD_AI_ERR_ARG;
    rt_thread_mdelay(SETTLE_MS);
    return cs1237_read_adc(code) == 0 ? BOARD_AI_OK : BOARD_AI_ERR_TIMEOUT;
}

int board_ai_reg_read(uint8_t *reg)
{
    if (reg == NULL)
        return BOARD_AI_ERR_ARG;
    return cs1237_read_reg(reg) == 0 ? BOARD_AI_OK : BOARD_AI_ERR_TIMEOUT;
}

int board_ai_read_now(int32_t *code)
{
    if (code == NULL)
        return BOARD_AI_ERR_ARG;
    return cs1237_read_adc(code) == 0 ? BOARD_AI_OK : BOARD_AI_ERR_TIMEOUT;
}

int board_ai_first_ready_ms(void)
{
    return cs1237_first_ready_ms();
}

int board_ai_init_ms(void)
{
    return cs1237_init_ms();
}

static int board_ai_pins_init(void)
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
INIT_BOARD_EXPORT(board_ai_pins_init);
