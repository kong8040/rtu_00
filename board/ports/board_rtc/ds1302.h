
#ifndef _DS1302_H_
#define _DS1302_H_

#include <stdint.h>
#include <time.h>

/* 返回码 */
#define DS1302_OK           0
#define DS1302_ERR_ARG      (-1)    /* 参数错误或超出范围 */
#define DS1302_ERR_HALTED   (-2)    /* 时钟停止（首次上电或备用电池耗尽），时间不可信 */
#define DS1302_ERR_INVALID  (-3)    /* 读出的 BCD 或数值非法 */

/* 初始化引脚并关闭涓流充电 */
int ds1302_init(void);

/* 调试用：突发读出 8 个原始寄存器字节（秒、分、时、日、月、星期、年、写保护），不做任何校验 */
void ds1302_read_raw(uint8_t *buf);

/*
 * 一次突发读出完整时间，保证秒、分、时、日期互相一致。
 * 填充 struct tm：tm_year 为年份减 1900，tm_mon 为 0~11，
 * tm_wday 和 tm_yday 由日期推算，tm_isdst 为 0。
 * 失败时 *t 保持为全 0。
 */
int ds1302_get(struct tm *t);

/*
 * 一次突发写入完整时间并启动时钟，年份范围 2000~2099。
 * tm_wday 由日期推算，传入值被忽略。
 */
int ds1302_set(const struct tm *t);

#endif
