
#include <stdio.h>

#include <rtthread.h>

#define MAX_MUTEX_NUM   8
static rt_mutex_t mutex[MAX_MUTEX_NUM];

void release_mutex(int arg)
{
    if(arg >= MAX_MUTEX_NUM) return;
    rt_mutex_release(mutex[arg]);
}
int take_mutex(int arg)
{
    if(arg >= MAX_MUTEX_NUM) return -1;
    if(rt_mutex_take(mutex[arg], RT_WAITING_FOREVER) == RT_EOK)
        return 0;
    else 
        return -2;
}
int init_mutex(int arg)
{
    if(arg >= MAX_MUTEX_NUM) return -1;
    char str[16];
    sprintf(str, "mutex%d", arg);
    mutex[arg] = rt_mutex_create(str, RT_IPC_FLAG_PRIO);
    if(mutex[arg] == RT_NULL)
    {
        return -2;
    }
    return 0;
}
void destory_mutex(int arg)
{
    rt_mutex_delete(mutex[arg]);
}