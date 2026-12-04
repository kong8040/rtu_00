
#include <stdio.h>

#include <rtthread.h>

#include "event.h"

#define MAX_EVENT_NUM   8
static rt_event_t event[MAX_EVENT_NUM];

void send_event(int arg)
{
    if(arg < 0 || arg >= MAX_EVENT_NUM || event[arg] == RT_NULL) return;
    rt_event_send(event[arg], 1 << arg);
}
int recv_event(int arg, int timeout)
{
    if(arg < 0 || arg >= MAX_EVENT_NUM || event[arg] == RT_NULL) return -1;
    rt_uint32_t e;
    rt_err_t ret = rt_event_recv(event[arg], 1 << arg,
        RT_EVENT_FLAG_OR | RT_EVENT_FLAG_CLEAR, timeout, &e);
    if(ret == RT_EOK)
        return 0;
    else 
        return -2;
}
int init_event(int arg)
{
    if(arg < 0 || arg >= MAX_EVENT_NUM) return -1;
    char str[20];
    /* 已经建过就直接返回：重复建会覆盖旧指针、把旧对象泄漏掉
     * （运行中反复切换配置口会重复调用） */
    if(event[arg] != RT_NULL) return 0;
    snprintf(str, sizeof(str), "event%d", arg);
    event[arg] = rt_event_create(str, RT_IPC_FLAG_PRIO);
    if(event[arg] == RT_NULL)
    {
        return -2;
    }
    return 0;
}
void delete_event(int arg)
{
    if(arg < 0 || arg >= MAX_EVENT_NUM || event[arg] == RT_NULL) return;
    rt_event_delete(event[arg]);
    event[arg] = RT_NULL;
}
