
#include <string.h>

#include "board_ai.h"
#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "config/config.h"
#include "ai.h"

#define AI_HOLD_TIMEOUT_MS  1500        /* 暂停采集任务时最多等多久 */
#define AI_TASK_STACK       1536
#define AI_TASK_PRIORITY    10
#define ADC_FULL_SCALE      ((float)BOARD_AI_FULL_SCALE)
/*
 * 新板 JW02_1V1（第 15 页）：CS1237 的 REFI 由 REF3025 供 2.5 V，PGA=1，
 * 差分满量程 = VREF / (2 × PGA) = ±1.25 V。前端每路一个 56 Ω 0.10% 采样电阻，
 * 电流转成电压后经 GS8554 跟随器、74HC4051 进 CS1237，没有偏置也没有分压。
 *   V_ADC   = I × 56
 *   LSB     = 2.5 / (2 × 8388607) = 1.490116e-7 V
 *   电流系数 = 2.5 × 1000 / (2 × 8388607 × 56) = 2.660922e-6 mA/码值
 * 20 mA 对应 1.120 V、码值 7,516,192；满量程码值对应 1.25 / 56 × 1000 = 22.3214 mA。
 * 本版硬件 R337 贴 0R、R338 不贴，没有分压网络，所以只做电流型。
 */
#define ADC_VREF_V          1.25f       /* ±满量程差分电压 */
#define SHUNT_OHM           56.0f       /* 每路采样电阻 */
#define CURRENT_RANGE_MA    (ADC_VREF_V * 1000.0f / SHUNT_OHM)   /* 22.3214 mA */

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
    /* 本版硬件只有电流型：R337 贴 0R、R338 不贴，没有分压，电压型换算不出来。
     * 配置结构和上位机的模式字段保留，这里只拒绝电压型 */
    if(mode != CURRENT_TYPE)
    {
        return -1;
    }
    /* 负值（输入反接或低于零点）旧代码一律当 0 */
    if(code < 0)
    {
        code = 0;
    }
    *value = (float)code * CURRENT_RANGE_MA / ADC_FULL_SCALE;
    return 0;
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

            /* 选通、等稳定、读一次都在板级层，这一步约 500 ms */
            if(board_ai_sample(i, &code) != BOARD_AI_OK || ai_convert(code, ai_cfg.mode, &v) != 0)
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

    /* 本版硬件只支持电流型。旧 Flash 里存的是电压型时配置校验会拦下来回默认值，
     * 这里再挡一次，免得每一路都换算失败、全部标成无效还以为板子坏了 */
    if(ai_cfg.mode != CURRENT_TYPE)
    {
        LOG(ERR, "ai mode %d is not supported by this board (current only), AI disabled\n", ai_cfg.mode);
        return -1;
    }

    /* ADC 在位且配置读回一致才启动采集，否则每一路都要空等一遍超时 */
    ret = board_ai_init();
    if(ret != BOARD_AI_OK)
    {
        LOG(ERR, "board ai init failed (%d), AI disabled\n", ret);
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
    /* 任务最多还要完成手上这一路，板级层采一路约 500 ms，留足余量 */
    while(!hold_ack && waited < AI_HOLD_TIMEOUT_MS)
    {
        delay_ms(10);
        waited += 10;
    }
    return hold_ack ? 0 : -1;
}
