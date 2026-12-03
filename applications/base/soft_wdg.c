
#include <stddef.h>

#include "sys/sys_tick.h"
#include "soft_wdg.h"

typedef struct
{
    const char *name;
    volatile uint32_t last;     /* 最近一次上报时的 sys_tick_ms */
    volatile uint32_t allow_until;  /* 在这个时刻之前允许不上报，0 表示没有 */
} wdg_item_t;

/* 任务在别的线程里读写，都按 volatile 处理，避免编译器把读取提到循环外 */
static wdg_item_t items[SOFT_WDG_MAX_TASK];
static volatile int item_cnt;

int soft_wdg_register(const char *name)
{
    int id;

    if(name == NULL || item_cnt >= SOFT_WDG_MAX_TASK)
    {
        return -1;
    }
    id = item_cnt;
    items[id].name = name;
    items[id].last = sys_tick_ms();
    /* 内容写好之后再增加计数，检查的一方不会读到半成品 */
    item_cnt = id + 1;
    return id;
}

void soft_wdg_report(int id)
{
    if(id < 0 || id >= item_cnt)
    {
        return;
    }
    items[id].last = sys_tick_ms();
}

void soft_wdg_allow(int id, uint32_t ms)
{
    uint32_t until;

    if(id < 0 || id >= item_cnt)
    {
        return;
    }
    until = sys_tick_ms() + ms;
    /* 0 表示没有放宽，恰好算出 0 时错开 1 毫秒 */
    items[id].allow_until = until != 0 ? until : 1;
}

int soft_wdg_check(const char **name)
{
    int i, cnt = item_cnt;
    uint32_t now = sys_tick_ms();

    for(i = 0; i < cnt; i++)
    {
        /* 按有符号数比较：检查期间任务刚好上报，last 会比 now 新，差值为负，不能算超时 */
        if((int32_t)(now - items[i].last) > SOFT_WDG_TIMEOUT_MS)
        {
            /* 任务声明过要阻塞一段有限的时间，期限没到不算超时 */
            if(items[i].allow_until != 0 && (int32_t)(items[i].allow_until - now) > 0)
            {
                continue;
            }
            if(name != NULL)
            {
                *name = items[i].name;
            }
            return 1;
        }
    }
    return 0;
}
