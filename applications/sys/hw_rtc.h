
#ifndef _HW_RTC_H_
#define _HW_RTC_H_

#include <time.h>

/*
 * 片内 RTC 的 port 接口，是业务层与 RT-Thread RTC 设备之间唯一的接口。
 * 换单片机时只需要重写 hw_rtc.c。
 * 约定：片内 RTC 存的是设备本地时间对应的秒数，读写都不做时区换算。
 * struct tm：tm_year 为年份减 1900，tm_mon 为 0~11。
 * 返回：0 成功，-1 参数错误，-2 设备读写失败
 */
int hw_rtc_init(void);          /* 打开 RTC 设备，使能片内 RTC 硬件，可重复调用 */
int hw_rtc_get(struct tm *t);
int hw_rtc_set(const struct tm *t);

#endif
