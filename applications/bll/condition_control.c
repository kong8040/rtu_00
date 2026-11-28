
#include <stdint.h>
#include <time.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "sys/sys_time.h"
#include "config/config.h"
#include "base/io.h"
#include "base/ai.h"
#include "base/indicator.h"
#include "base/soft_wdg.h"
#include "condition_control.h"

#define COND_TASK_STACK     1024
#define COND_TASK_PRIORITY  10
#define COND_LOOP_MS        100

/* 规则分组，用来记录「通道越界已经报过日志」和边沿状态 */
enum
{
    GRP_GREATER = 0,
    GRP_LESS,
    GRP_FOLLOW,
    GRP_INVERSE,
    GRP_PERIODIC,
    GRP_NUM
};

/* 缓冲和状态都是静态的，只有条件控制任务使用 */
static uint8_t warned[GRP_NUM];                 /* 每组每条规则一位，越界只记一次日志 */
static uint8_t cmp_met[2][MAX_ACTION_NUM];      /* 大于、小于规则上一圈是否满足，翻转动作按边沿触发用 */
static uint8_t periodic_fired[MAX_ACTION_NUM];  /* 定时规则这一秒已经执行过 */
/* 软件看门狗的 id，任务建好后才注册，注册前上报会被忽略 */
static volatile int wdg_id = -1;

/* 检查规则用到的通道是否在硬件范围内，越界只记一次日志。in_cnt 为 -1 表示这条规则没有输入 */
static int channel_ok(int grp, int idx, int in_ch, int in_cnt, int out_ch)
{
    if((in_cnt < 0 || in_ch < in_cnt) && out_ch < io_do_count())
    {
        return 1;
    }
    if(!((warned[grp] >> idx) & 1))
    {
        warned[grp] |= (uint8_t)(1u << idx);
        LOG(ERR, "condition group %d rule %d channel out of range (in %d, out %d), skipped\n",
            grp, idx, in_ch, out_ch);
    }
    return 0;
}

/* 让 DO 达到目标：翻转直接执行；高低电平只在当前值与目标不同时才写 */
static void apply_do(uint8_t ch, uint8_t action)
{
    int cur;

    if(action == GPIO_FLIP)
    {
        digital_action(ch, GPIO_FLIP);
        return;
    }
    if(action != GPIO_LOW && action != GPIO_HIGH)
    {
        return;
    }
    cur = read_digital(DO_TYPE, ch);
    if(cur < 0 || cur == (int)action)
    {
        return;
    }
    digital_action(ch, action);
}

/* 大于、小于阈值。翻转动作按边沿触发：由不满足变为满足的那一圈翻转一次 */
static void run_compare(int grp, const compare_action_cfg_t *rules)
{
    float value;
    int i, met;
    const compare_action_cfg_t *p;

    for(i = 0; i < MAX_ACTION_NUM; i++)
    {
        p = &rules[i];
        if(!p->enable || !channel_ok(grp, i, p->input, ai_count(), p->output))
        {
            continue;
        }
        if(read_analog(p->input, &value) < 0)
        {
            continue;
        }
        met = (grp == GRP_GREATER) ? (value > p->threshold) : (value < p->threshold);
        if(p->action == GPIO_FLIP)
        {
            if(met && !cmp_met[grp][i])
            {
                apply_do(p->output, p->action);
            }
            cmp_met[grp][i] = (uint8_t)met;
        }
        else if(met)
        {
            apply_do(p->output, p->action);
        }
    }
}

/* 跟随或取反 DI */
static void run_follow(int grp, const follow_action_cfg_t *rules)
{
    int i, state;
    const follow_action_cfg_t *p;

    for(i = 0; i < MAX_ACTION_NUM; i++)
    {
        p = &rules[i];
        if(!p->enable || !channel_ok(grp, i, p->input, io_di_count(), p->output))
        {
            continue;
        }
        state = read_digital(DI_TYPE, p->input);
        if(state < 0)
        {
            continue;
        }
        if(grp == GRP_INVERSE)
        {
            state = (state == GPIO_LOW) ? GPIO_HIGH : GPIO_LOW;
        }
        apply_do(p->output, (uint8_t)state);
    }
}

/* 定时：命中的 时:分:秒 只执行一次，离开这一秒后才允许再次触发 */
static void run_periodic(void)
{
    struct tm t;
    int i, hit;
    const periodic_action_cfg_t *p;

    /* 时间还没有设置过时不触发 */
    if(sys_time_get(&t) != SYS_TIME_OK)
    {
        return;
    }
    for(i = 0; i < MAX_ACTION_NUM; i++)
    {
        p = &condition_cfg.periodic_actions[i];
        if(!p->enable || !channel_ok(GRP_PERIODIC, i, 0, -1, p->output))
        {
            continue;
        }
        hit = (t.tm_hour == p->hour && t.tm_min == p->minute && t.tm_sec == p->second);
        if(hit && !periodic_fired[i])
        {
            periodic_fired[i] = 1;
            apply_do(p->output, p->action);
        }
        else if(!hit)
        {
            periodic_fired[i] = 0;
        }
    }
}

static void condition_task(void *arg)
{
    (void)arg;
    while(1)
    {
        soft_wdg_report(wdg_id);
        run_compare(GRP_GREATER, condition_cfg.greater_actions);
        run_compare(GRP_LESS, condition_cfg.less_actions);
        run_follow(GRP_FOLLOW, condition_cfg.follow_actions);
        run_follow(GRP_INVERSE, condition_cfg.inverse_actions);
        run_periodic();
        delay_ms(COND_LOOP_MS);
        /* 条件灯只在这一圈真的改了 DO 时亮 100ms */
        indicator_cond(0);
    }
}

int init_condition_control(void)
{
    int ret;

    ret = task_create("cond", condition_task, NULL, COND_TASK_STACK, COND_TASK_PRIORITY);
    if(ret == 0)
    {
        wdg_id = soft_wdg_register("cond");
        if(wdg_id < 0)
        {
            LOG(ERR, "condition task register soft wdg failed\n");
        }
    }
    return ret;
}
