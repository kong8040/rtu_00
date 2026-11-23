
#include <string.h>

#include "base/ext_rtc.h"
#include "log.h"
#include "hw_rtc.h"
#include "sys_time.h"

/* 读取沿用旧代码的约定：time() 的结果用 gmtime_r 拆分，即片内 RTC 存的就是本地时间 */
int sys_time_get(struct tm *t)
{
    time_t now;

    if(t == NULL)
    {
        return SYS_TIME_ERR_ARG;
    }
    memset(t, 0, sizeof(struct tm));
    now = time(NULL);
    if(now < 0)
    {
        return SYS_TIME_ERR_UNSET;
    }
    {
        /* 自己把秒数拆成年月日：gmtime_r 是 POSIX 函数，C99 头文件里没有，
         * 这里用纯整数运算，可重入，也不依赖具体平台 */
        static const int cum[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
        long days = (long)(now / 86400);
        long secs = (long)(now % 86400);
        long z = days + 719468;
        long era = z / 146097;
        long doe = z - era * 146097;
        long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        long mp = (5 * doy + 2) / 153;
        int mday = (int)(doy - (153 * mp + 2) / 5 + 1);
        int mon = (int)(mp < 10 ? mp + 3 : mp - 9);
        int year = (int)(yoe + era * 400) + (mon <= 2 ? 1 : 0);
        int leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);

        t->tm_hour = (int)(secs / 3600);
        t->tm_min = (int)(secs % 3600 / 60);
        t->tm_sec = (int)(secs % 60);
        t->tm_mday = mday;
        t->tm_mon = mon - 1;
        t->tm_year = year - 1900;
        t->tm_wday = (int)((4 + days) % 7);
        t->tm_yday = cum[mon - 1] + mday - 1 + ((leap && mon > 2) ? 1 : 0);
        t->tm_isdst = 0;
    }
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
    /* 先写外部 RTC，它会校验参数，失败时片内时间保持不变，避免两边不一致 */
    ret = ext_rtc_set(t);
    if(ret != 0)
    {
        LOG(ERR, "ext rtc set failed (%d)\n", ret);
        return (ret == -1) ? SYS_TIME_ERR_ARG : SYS_TIME_ERR_EXT;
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

    ext_rtc_init();
    ret = ext_rtc_get(&t);
    if(ret != 0)
    {
        LOG(ERR, "ext rtc invalid (%d), keep on-chip time\n", ret);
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
