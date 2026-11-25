#include <rtthread.h>

#include "sys_reset.h"

void sys_reset(void)
{
    rt_hw_cpu_reset();
}
