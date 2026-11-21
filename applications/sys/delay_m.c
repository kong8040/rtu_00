
#include <rtthread.h>

#include "delay_m.h"

void delay_ms(int ms)
{
    rt_thread_mdelay(ms);
}
