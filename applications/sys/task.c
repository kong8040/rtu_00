
#include <rtthread.h>

#include "task.h"

#define TASK_TIME_SLICE     10

int task_create(const char *name, void (*entry)(void *), void *arg,
                uint32_t stack_size, uint8_t priority)
{
    rt_thread_t tid;

    if(name == NULL || entry == NULL)
    {
        return -1;
    }
    tid = rt_thread_create(name, entry, arg, stack_size, priority, TASK_TIME_SLICE);
    if(tid == RT_NULL)
    {
        return -2;
    }
    if(rt_thread_startup(tid) != RT_EOK)
    {
        rt_thread_delete(tid);
        return -3;
    }
    return 0;
}
