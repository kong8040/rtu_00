
#include <string.h>

#include "board_ai.h"
#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "config/config.h"
#include "cs1237.h"
#include "ai.h"

#define AI_SETTLE_MS        500         /* 选通后等待稳定。板上实测满量程到零的台阶约 300~400 ms 才稳定，不能缩短 */
#define AI_TASK_STACK       1536
#define AI_TASK_PRIORITY    10
#define ADC_FULL_SCALE      8388607.0f  /* 24 位有符号的满量程码值 */
#define VOLTAGE_RANGE_V     10.0f
#define CURRENT_RANGE_MA    40.16f      /* 10 V / 249 Ω */

static int ai_num;
static float ai_value[BOARD_AI_NUM];
static int32_t ai_code[BOARD_AI_NUM];
static uint8_t ai_valid[BOARD_AI_NUM];
static volatile uint8_t hold_req;       /* 诊断用：请求采集任务暂停 */
static volatile uint8_t hold_ack;       /* 采集任务已经停在一路采样之前 */
static uint8_t task_running;            /* 采集任务已经启动 */

int ai_convert(int32_t code, int mode, float *value)
{
    if(value == NULL)
    {
        return -1;
    }
    /* 负值（输入反接或低于零点）旧代码一律当 0 */
    if(code < 0)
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
            int32_t code;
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
            if(cs1237_read_adc(&code) != 0 || ai_convert(code, ai_cfg.mode, &v) != 0)
            {
                /* 超时没有等到转换完成：保留上一次的值，这一路标成无效 */
                ai_valid[i] = 0;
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
    int ret;

    ai_num = option.ai_num < BOARD_AI_NUM ? option.ai_num : BOARD_AI_NUM;
    if(option.ai_num > BOARD_AI_NUM)
    {
        LOG(ERR, "option ai %d exceeds the board %d, clamped\n", option.ai_num, BOARD_AI_NUM);
    }
    if(ai_num == 0)
    {
        return 0;
    }

    /* 写配置并读回比较，芯片不在位或配置没写进去就不启动采集，
     * 否则每一路都要空等一遍超时 */
    ret = cs1237_init(REF_OUT_OFF, PGA_1, ADC_CH, SP_10HZ);
    if(ret != 0)
    {
        LOG(ERR, "cs1237 init failed (%d), AI disabled\n", ret);
        return -1;
    }
    ret = task_create("ai", ai_task, NULL, AI_TASK_STACK, AI_TASK_PRIORITY);
    task_running = (ret == 0);
    return ret;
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
    if(!on || !task_running)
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
