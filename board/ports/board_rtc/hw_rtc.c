
#include <string.h>

#include <rtthread.h>
#include <rtdevice.h>

#include "hw_rtc.h"

/*
 * 不用 time()、mktime、localtime_r：它们会按 RT-Thread 配置的时区（UTC+8）换算，
 * 而片内 RTC 里存的是本地时间对应的秒数。get_timestamp/set_timestamp 直接存取原始值，
 * gmtime_r/timegm 只做日历换算，不涉及时区，读写两边保持一致。
 */
static rt_device_t rtc_dev;

/*
 * RT-Thread 的 RTC 设备注册后，片内 RTC 硬件（LSE、RTC 时钟）要等设备被打开才会初始化。
 * time() 会顺带打开设备，而 get_timestamp/set_timestamp 不会，所以这里必须显式打开，
 * 否则复位后 RTC 一直不走。
 */
int hw_rtc_init(void)
{
    if(rtc_dev != RT_NULL)
    {
        return 0;
    }
    rtc_dev = rt_device_find("rtc");
    if(rtc_dev == RT_NULL)
    {
        return -2;
    }
    if(rt_device_open(rtc_dev, RT_DEVICE_OFLAG_RDWR) != RT_EOK)
    {
        rtc_dev = RT_NULL;
        return -2;
    }
    return 0;
}

int hw_rtc_get(struct tm *t)
{
    time_t stamp = 0;

    if(t == NULL)
    {
        return -1;
    }
    memset(t, 0, sizeof(struct tm));
    if(hw_rtc_init() != 0)
    {
        return -2;
    }
    if(get_timestamp(&stamp) != RT_EOK)
    {
        return -2;
    }
    if(gmtime_r(&stamp, t) == NULL)
    {
        memset(t, 0, sizeof(struct tm));
        return -2;
    }
    return 0;
}

int hw_rtc_set(const struct tm *t)
{
    struct tm tmp;
    time_t stamp;

    if(t == NULL)
    {
        return -1;
    }
    if(hw_rtc_init() != 0)
    {
        return -2;
    }
    tmp = *t;   /* timegm 会修改入参，用副本 */
    stamp = timegm(&tmp);
    if(stamp == (time_t)-1)
    {
        return -1;
    }
    if(set_timestamp(stamp) != RT_EOK)
    {
        return -2;
    }
    return 0;
}
