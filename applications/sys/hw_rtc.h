
#ifndef _HW_RTC_H_
#define _HW_RTC_H_

#include <time.h>

/*
 * 片内 RTC 的写入封装，是 sys_time 与 RT-Thread RTC 设备之间唯一的接口。
 * 读取不需要封装，直接用标准库 time()。
 * 返回：0 成功，-1 参数错误，-2 设备写入失败
 */
int hw_rtc_set(const struct tm *t);

#endif
