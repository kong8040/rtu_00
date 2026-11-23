
#ifndef _EXT_RTC_H_
#define _EXT_RTC_H_

#include <time.h>

/*
 * 外部 RTC 抽象，当前后端是 DS1302。业务代码不直接使用本模块，
 * 统一通过 sys/sys_time.h 访问时间。换外部 RTC 芯片时只改 ext_rtc.c。
 *
 * 返回码：0 成功；负数失败，数值沿用 ds1302.h 的定义
 * （-1 参数错误，-2 时钟停止，-3 读出数据非法）。
 * struct tm 约定：tm_year 为年份减 1900，tm_mon 为 0~11。
 */
int ext_rtc_init(void);
int ext_rtc_get(struct tm *t);
int ext_rtc_set(const struct tm *t);

#endif
