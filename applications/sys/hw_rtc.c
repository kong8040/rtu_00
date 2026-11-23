
#include <rtthread.h>
#include <rtdevice.h>

#include "hw_rtc.h"

int hw_rtc_set(const struct tm *t)
{
    if(t == NULL)
    {
        return -1;
    }
    /* RT-Thread 的 set_date/set_time 写入片内 RTC 设备 */
    if(set_date(t->tm_year + 1900, t->tm_mon + 1, t->tm_mday) != RT_EOK)
    {
        return -2;
    }
    if(set_time(t->tm_hour, t->tm_min, t->tm_sec) != RT_EOK)
    {
        return -2;
    }
    return 0;
}
