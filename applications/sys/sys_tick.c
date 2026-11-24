
#include <rtthread.h>

#include "sys_tick.h"

uint32_t sys_tick_ms(void)
{
#if RT_TICK_PER_SECOND == 1000
    return (uint32_t)rt_tick_get();
#else
    return (uint32_t)((uint64_t)rt_tick_get() * 1000 / RT_TICK_PER_SECOND);
#endif
}
