#ifndef _BOARD_RTC_H_
#define _BOARD_RTC_H_

#include <stdint.h>
#include <time.h>

/*
 * 板上两个时钟的统一接口，业务层（sys/sys_time.c）只用这里，不出现芯片名。
 * 换芯片或换板子时只改本目录。
 *
 *   片内时钟：单片机内部 RTC，复位后不保持时间，存的是设备本地时间对应的秒数，不做时区换算
 *   外部时钟：板上独立的时钟芯片（现为 DS1302），有备用电池，掉电保持
 *
 * struct tm：tm_year 为年份减 1900，tm_mon 为 0~11。
 * 返回值统一：0 成功，其它负数见下面各自的定义。
 */

/* 片内时钟 */
#define BOARD_RTC_OK            0
#define BOARD_RTC_ERR_ARG       (-1)    /* 参数错误或超出范围 */
#define BOARD_RTC_ERR_DEV       (-2)    /* 设备读写失败 */

int board_rtc_init(void);                   /* 使能片内时钟硬件，可重复调用 */
int board_rtc_get(struct tm *t);
int board_rtc_set(const struct tm *t);

/* 外部时钟 */
#define BOARD_EXT_RTC_OK        0
#define BOARD_EXT_RTC_ERR_ARG   (-1)        /* 参数错误或超出范围 */
#define BOARD_EXT_RTC_ERR_STOP  (-2)        /* 时钟停止（首次上电或备用电池耗尽），时间不可信 */
#define BOARD_EXT_RTC_ERR_DATA  (-3)        /* 读出的数据非法 */

int board_ext_rtc_init(void);
int board_ext_rtc_get(struct tm *t);        /* 失败时 *t 为全 0 */
int board_ext_rtc_set(const struct tm *t);  /* 年份范围 2000~2099 */

/* 调试用：读出外部时钟的 8 个原始寄存器字节，不做校验 */
void board_ext_rtc_raw(uint8_t *buf);

#endif
