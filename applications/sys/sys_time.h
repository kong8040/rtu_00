
#ifndef _SYS_TIME_H_
#define _SYS_TIME_H_

#include <time.h>

/*
 * 业务代码统一使用的时间接口，业务层不出现 rtc、ds1302 字样。
 * struct tm 约定：tm_year 为年份减 1900，tm_mon 为 0~11，
 * 整个系统只用一个“设备本地时间”，不做时区转换。
 *
 * 同步策略：开机时读外部 RTC，有效就设给片内 RTC；运行中读片内 RTC，
 * 不每次访问外部 RTC；校时时两边同时写。
 */
#define SYS_TIME_OK         0
#define SYS_TIME_ERR_ARG    (-1)    /* 参数错误或超出范围 */
#define SYS_TIME_ERR_UNSET  (-2)    /* 时间还没有被设置过（年份早于 2000） */
#define SYS_TIME_ERR_EXT    (-3)    /* 外部 RTC 写入失败，两边都没有修改 */
#define SYS_TIME_ERR_HW     (-4)    /* 片内 RTC 写入失败 */

/* 返回：0 外部 RTC 有效并已同步到片内；1 外部 RTC 无效，沿用片内时间；其它负数失败 */
int sys_time_init(void);

int sys_time_get(struct tm *t);
int sys_time_set(const struct tm *t);

#endif
