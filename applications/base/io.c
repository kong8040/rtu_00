
#include <string.h>

#include "board_io.h"
#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/sys_tick.h"
#include "sys/task.h"
#include "config/config.h"
#include "do_store.h"
#include "indicator.h"
#include "pulse.h"
#include "io.h"

#define DO_STORE_PART       "state"
#define DO_SAVE_DELAY_MS    500     /* 输出稳定这么久才写 Flash，短时间内的多次变化合并成一条 */
#define IO_TASK_STACK       2048
#define IO_TASK_PRIORITY    10

static int di_count;
static int do_count;

static pulse_t pulse[BOARD_DI_NUM];
static int pulse_on;
static uint32_t pulse_debounce;
static int pulse_level;         /* 计数的跳变：1 为上升沿，0 为下降沿，都是引脚上的原始电平 */

static do_store_t store;
static int hold_on;             /* 掉电保持已打开，并且存储可用 */
static uint32_t do_saved;       /* Flash 里的值 */
static uint32_t do_pending;
static int do_dirty;
static uint32_t do_dirty_tick;

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

static uint32_t do_bits(void)
{
    uint32_t bits = 0;
    int i;

    for(i = 0; i < do_count; i++)
    {
        if(board_do_get(i) == 1)
        {
            bits |= 1u << i;
        }
    }
    return bits;
}

/* 输出变化后等稳定再写一次，避免继电器抖动式的频繁写 Flash */
static void do_hold_poll(uint32_t now)
{
    uint32_t bits = do_bits();

    if(bits == do_saved)
    {
        do_dirty = 0;
        return;
    }
    if(!do_dirty || bits != do_pending)
    {
        do_pending = bits;
        do_dirty = 1;
        do_dirty_tick = now;
        return;
    }
    if((uint32_t)(now - do_dirty_tick) >= DO_SAVE_DELAY_MS)
    {
        if(do_store_save(&store, bits) == 0)
        {
            do_saved = bits;
        }
        else
        {
            LOG(ERR, "save do state failed\n");
        }
        do_dirty = 0;
    }
}

static void io_task(void *arg)
{
    int i;

    (void)arg;
    while(1)
    {
        uint32_t now = sys_tick_ms();

        if(pulse_on)
        {
            for(i = 0; i < di_count; i++)
            {
                pulse_step(&pulse[i], board_di_level(i), now, pulse_debounce, pulse_level);
            }
        }
        if(hold_on)
        {
            do_hold_poll(now);
        }
        delay_ms(1);
    }
}

int init_io(void)
{
    int i, ret;

    di_count = min_int(option.di_num, BOARD_DI_NUM);
    do_count = min_int(option.do_num, BOARD_DO_NUM);
    if(option.di_num > BOARD_DI_NUM || option.do_num > BOARD_DO_NUM)
    {
        LOG(ERR, "option di/do %d/%d exceeds the board %d/%d, clamped\n",
            option.di_num, option.do_num, BOARD_DI_NUM, BOARD_DO_NUM);
    }

    /* DO：上电后板级层已经全部拉低。只有明确打开保持（HOLD、RESTART_HOLD）并读到有效记录才恢复，
     * 空白的 Flash 读出来是全 1，绝不能当成"全部输出" */
    if(do_cfg.out_mode == HOLD || do_cfg.out_mode == RESTART_HOLD)
    {
        ret = do_store_open(&store, DO_STORE_PART, 0);
        if(ret == 0)
        {
            hold_on = 1;
            if(store.has_value)
            {
                for(i = 0; i < do_count; i++)
                {
                    board_do_set(i, (store.bits >> i) & 1);
                }
                do_saved = do_bits();
            }
        }
        else
        {
            LOG(ERR, "open do state store failed (%d), outputs stay off\n", ret);
        }
    }
    /* NONE_HOLD 保持上电全关；RESTART_HOLD 和 HOLD 一样，任何上电都恢复（用户确认） */

    /* 脉冲计数 */
    if(di_cfg.pulse_mode)
    {
        pulse_on = 1;
        pulse_debounce = (uint32_t)di_cfg.anti_shake_time;
        pulse_level = (di_cfg.edge_trigger == RISING) ? 1 : 0;
        for(i = 0; i < di_count; i++)
        {
            pulse_init(&pulse[i], board_di_level(i));
        }
    }

    return task_create("io", io_task, NULL, IO_TASK_STACK, IO_TASK_PRIORITY);
}

int io_di_count(void)
{
    return di_count;
}

int io_do_count(void)
{
    return do_count;
}

int read_digital(uint8_t type, uint8_t ch)
{
    if(type == DI_TYPE)
    {
        int level;

        if(ch >= di_count) return -1;
        level = board_di_level(ch);
        if(level < 0) return -1;
        return level == BOARD_DI_ACTIVE_LEVEL ? GPIO_HIGH : GPIO_LOW;
    }
    if(type == DO_TYPE)
    {
        if(ch >= do_count) return -1;
        return board_do_get(ch);
    }
    return -2;
}

int write_digital(uint8_t ch, int state)
{
    if(ch >= do_count)
    {
        return -1;
    }
    if(state == GPIO_FLIP)
    {
        state = board_do_get(ch) ? GPIO_LOW : GPIO_HIGH;
    }
    else if(state != GPIO_LOW && state != GPIO_HIGH)
    {
        return -1;
    }
    return board_do_set(ch, state == GPIO_HIGH);
}

void digital_action(uint8_t ch, uint8_t arg)
{
    if(write_digital(ch, arg) == 0)
    {
        indicator_cond(1);
    }
}

int read_pulse(uint8_t ch, uint32_t *value)
{
    if(value == NULL || ch >= di_count)
    {
        return -1;
    }
    *value = pulse[ch].count;
    return 0;
}
