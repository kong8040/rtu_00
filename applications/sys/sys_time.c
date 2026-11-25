
#include <string.h>

#include "board_rtc.h"
#include "log.h"
#include "sys_time.h"

int sys_time_get(struct tm *t)
{
    if(t == NULL)
    {
        return SYS_TIME_ERR_ARG;
    }
    if(board_rtc_get(t) != BOARD_RTC_OK)
    {
        return SYS_TIME_ERR_HW;
    }
    /* 复位后片内时钟不保持时间，年份早于 2000 说明还没有同步或设置过 */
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
    /* 先写外部时钟，它会校验参数，失败时片内时间保持不变，避免两边不一致 */
    ret = board_ext_rtc_set(t);
    if(ret != BOARD_EXT_RTC_OK)
    {
        LOG(ERR, "ext rtc set failed (%d)\n", ret);
        return (ret == BOARD_EXT_RTC_ERR_ARG) ? SYS_TIME_ERR_ARG : SYS_TIME_ERR_EXT;
    }
    ret = board_rtc_set(t);
    if(ret != BOARD_RTC_OK)
    {
        LOG(ERR, "on-chip rtc set failed (%d)\n", ret);
        return SYS_TIME_ERR_HW;
    }
    return SYS_TIME_OK;
}

int sys_time_init(void)
{
    struct tm t;
    int ret;

    ret = board_rtc_init();
    if(ret != BOARD_RTC_OK)
    {
        LOG(ERR, "on-chip rtc init failed (%d)\n", ret);
        return SYS_TIME_ERR_HW;
    }
    board_ext_rtc_init();
    ret = board_ext_rtc_get(&t);
    if(ret != BOARD_EXT_RTC_OK)
    {
        LOG(ERR, "ext rtc invalid (%d), keep on-chip time\n", ret);
        return 1;
    }
    ret = board_rtc_set(&t);
    if(ret != BOARD_RTC_OK)
    {
        LOG(ERR, "sync to on-chip rtc failed (%d)\n", ret);
        return SYS_TIME_ERR_HW;
    }
    return 0;
}
