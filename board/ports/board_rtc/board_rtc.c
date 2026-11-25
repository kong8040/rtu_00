/*
 * 板上时钟统一接口，把芯片驱动的返回码映射成 board_rtc.h 里的统一定义。
 * 片内时钟在 hw_rtc.c，外部时钟（DS1302）在 ds1302.c。
 */

#include <stdint.h>
#include "ds1302.h"
#include "hw_rtc.h"
#include "board_rtc.h"

int board_rtc_init(void)
{
    return hw_rtc_init() == 0 ? BOARD_RTC_OK : BOARD_RTC_ERR_DEV;
}

int board_rtc_get(struct tm *t)
{
    int ret = hw_rtc_get(t);

    if (ret == 0)
        return BOARD_RTC_OK;
    return ret == -1 ? BOARD_RTC_ERR_ARG : BOARD_RTC_ERR_DEV;
}

int board_rtc_set(const struct tm *t)
{
    int ret = hw_rtc_set(t);

    if (ret == 0)
        return BOARD_RTC_OK;
    return ret == -1 ? BOARD_RTC_ERR_ARG : BOARD_RTC_ERR_DEV;
}

static int map_ext(int ret)
{
    switch (ret)
    {
    case DS1302_OK:             return BOARD_EXT_RTC_OK;
    case DS1302_ERR_ARG:        return BOARD_EXT_RTC_ERR_ARG;
    case DS1302_ERR_HALTED:     return BOARD_EXT_RTC_ERR_STOP;
    default:                    return BOARD_EXT_RTC_ERR_DATA;
    }
}

int board_ext_rtc_init(void)
{
    return map_ext(ds1302_init());
}

int board_ext_rtc_get(struct tm *t)
{
    return map_ext(ds1302_get(t));
}

int board_ext_rtc_set(const struct tm *t)
{
    return map_ext(ds1302_set(t));
}

void board_ext_rtc_raw(uint8_t *buf)
{
    ds1302_read_raw(buf);
}
