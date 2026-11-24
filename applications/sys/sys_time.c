
#include <string.h>

#include "base/ds1302.h"
#include "log.h"
#include "hw_rtc.h"
#include "sys_time.h"

int sys_time_get(struct tm *t)
{
    if(t == NULL)
    {
        return SYS_TIME_ERR_ARG;
    }
    if(hw_rtc_get(t) != 0)
    {
        return SYS_TIME_ERR_HW;
    }
    /* 复位后片内 RTC 不保持时间，年份早于 2000 说明还没有同步或设置过 */
    if(t->tm_year + 1900 < 2000)
    {
        return SYS_TIME_ERR_UNSET;
    }
    return SYS_TIME_OK;
}

int sys_time_set(const struct tm *t)
{
    int ret;

    if(t == NULL)
    {
        return SYS_TIME_ERR_ARG;
    }
    /* 先写 DS1302，它会校验参数，失败时片内时间保持不变，避免两边不一致 */
    ret = ds1302_set(t);
    if(ret != DS1302_OK)
    {
        LOG(ERR, "ds1302 set failed (%d)\n", ret);
        return (ret == DS1302_ERR_ARG) ? SYS_TIME_ERR_ARG : SYS_TIME_ERR_EXT;
    }
    ret = hw_rtc_set(t);
    if(ret != 0)
    {
        LOG(ERR, "hw rtc set failed (%d)\n", ret);
        return SYS_TIME_ERR_HW;
    }
    return SYS_TIME_OK;
}

int sys_time_init(void)
{
    struct tm t;
    int ret;

    ret = hw_rtc_init();
    if(ret != 0)
    {
        LOG(ERR, "on-chip rtc init failed (%d)\n", ret);
        return SYS_TIME_ERR_HW;
    }
    ds1302_init();
    ret = ds1302_get(&t);
    if(ret != DS1302_OK)
    {
        LOG(ERR, "ds1302 invalid (%d), keep on-chip time\n", ret);
        return 1;
    }
    ret = hw_rtc_set(&t);
    if(ret != 0)
    {
        LOG(ERR, "sync to on-chip rtc failed (%d)\n", ret);
        return SYS_TIME_ERR_HW;
    }
    return 0;
}
