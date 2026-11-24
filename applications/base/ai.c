
#include <string.h>

#include "board_ai.h"
#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "config/config.h"
#include "cs1237.h"
#include "ai.h"

#define AI_SETTLE_MS        500         /* 选通后等待稳定，CS1237 10 Hz 转换一次需要约 100 ms */
#define AI_TASK_STACK       1536
#define AI_TASK_PRIORITY    10
#define CS1237_REG_EXPECT   0x40        /* 参考输出关、PGA 1、10 Hz、输入通道：(1 << 6) */
#define CS1237_PROBE_TRIES  30          /* 探测芯片：最多重试这么多次 */
#define CS1237_PROBE_GAP_MS 37          /* 与 100 ms 的转换周期错开，就绪时刻落在不同位置 */
#define ADC_FULL_SCALE      8388607.0f  /* 24 位有符号的满量程码值 */
#define VOLTAGE_RANGE_V     10.0f
#define CURRENT_RANGE_MA    40.16f      /* 10 V / 249 Ω */

static int ai_num;
static float ai_value[BOARD_AI_NUM];
static int32_t ai_code[BOARD_AI_NUM];
static uint8_t ai_valid[BOARD_AI_NUM];
static volatile uint8_t hold_req;       /* 诊断用：请求采集任务暂停 */
static volatile uint8_t hold_ack;       /* 采集任务已经停在一路采样之前 */

int ai_convert(int32_t code, int mode, float *value)
{
    if(value == NULL)
    {
        return -1;
    }
    /* 最高位为 1 是负值（输入反接或低于零点），旧代码一律当 0 */
    if(code & 0x800000)
    {
        code = 0;
    }
    if(mode == CURRENT_TYPE)
    {
        *value = (float)code * CURRENT_RANGE_MA / ADC_FULL_SCALE;
        return 0;
    }
    if(mode == VOLTAGE_TYPE)
    {
        *value = (float)code * VOLTAGE_RANGE_V / ADC_FULL_SCALE;
        return 0;
    }
    return -1;
}

static void ai_task(void *arg)
{
    int i;

    (void)arg;
    while(1)
    {
        for(i = 0; i < ai_num; i++)
        {
            int code;
            float v;

            /* 诊断期间停在一路采样之前，不去动选通线 */
            while(hold_req)
            {
                hold_ack = 1;
                delay_ms(10);
            }
            hold_ack = 0;

            board_ai_select(i);
            delay_ms(AI_SETTLE_MS);
            code = c1237_read_adc();
            if(code < 0 || ai_convert(code, ai_cfg.mode, &v) != 0)
            {
                /* 超时没有等到转换完成：保留上一次的值，这一路标成无效 */
                ai_valid[i] = 0;
                ai_code[i] = -1;
                continue;
            }
            ai_code[i] = code;
            ai_value[i] = v;
            ai_valid[i] = 1;
        }
        if(ai_num == 0)
        {
            delay_ms(100);
        }
    }
}

int init_ai(void)
{
    int reg, attempt;

    ai_num = option.ai_num < BOARD_AI_NUM ? option.ai_num : BOARD_AI_NUM;
    if(option.ai_num > BOARD_AI_NUM)
    {
        LOG(ERR, "option ai %d exceeds the board %d, clamped\n", option.ai_num, BOARD_AI_NUM);
    }
    if(ai_num == 0)
    {
        return 0;
    }

    cs1237_init(REF_OUT_OFF, PGA_1, ADC_CH, SP_10HZ);
    /* cs1237_init 不返回结果。cs1237_read_reg 只等 200 us 看数据就绪，没有就绪就返回 0，
     * 所以单次读 0 不能说明芯片不在（板上实测 20 次里只有 8 次就绪）。
     * 在几个转换周期内重试，读回期望值才算芯片在位；一直读不到就不启动采集，
     * 否则每一路都要空等超时 */
    reg = 0;
    for(attempt = 0; attempt < CS1237_PROBE_TRIES && reg != CS1237_REG_EXPECT; attempt++)
    {
        delay_ms(CS1237_PROBE_GAP_MS);
        reg = cs1237_read_reg();
    }
    if(reg != CS1237_REG_EXPECT)
    {
        LOG(ERR, "cs1237 config readback 0x%02X, expect 0x%02X, AI disabled\n", reg, CS1237_REG_EXPECT);
        return -1;
    }
    return task_create("ai", ai_task, NULL, AI_TASK_STACK, AI_TASK_PRIORITY);
}

int read_analog(uint8_t ch, float *value)
{
    if(value == NULL || ch >= ai_num)
    {
        return -1;
    }
    if(!ai_valid[ch])
    {
        return -3;
    }
    if(ai_cfg.slope[ch] == 0)
    {
        *value = ai_value[ch] + ai_cfg.offset[ch];
    }
    else
    {
        *value = ai_value[ch] * ai_cfg.slope[ch] + ai_cfg.offset[ch];
    }
    return 0;
}

int ai_raw_code(uint8_t ch, int32_t *code)
{
    if(code == NULL || ch >= ai_num)
    {
        return -1;
    }
    *code = ai_code[ch];
    return ai_valid[ch] ? 0 : -3;
}

int ai_count(void)
{
    return ai_num;
}

int ai_hold(int on)
{
    int waited = 0;

    hold_req = on ? 1 : 0;
    if(!on || ai_num == 0)
    {
        return 0;
    }
    /* 任务最多还要完成手上这一路（等待稳定 500 ms 加读取） */
    while(!hold_ack && waited < AI_SETTLE_MS * 3)
    {
        delay_ms(10);
        waited += 10;
    }
    return hold_ack ? 0 : -1;
}
