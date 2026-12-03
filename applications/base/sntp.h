#ifndef _SNTP_H_
#define _SNTP_H_

#include <stdint.h>
#include <time.h>

/*
 * SNTP（RFC 4330）客户端的报文处理，纯逻辑，不碰网络和系统。
 * 请求和应答都是 48 字节。精度只到秒（对设备日期时间足够）。
 */
#define SNTP_PACKET_SIZE    48

/* 返回码 */
#define SNTP_OK             0
#define SNTP_ERR_LEN        (-1)    /* 不足 48 字节 */
#define SNTP_ERR_MODE       (-2)    /* 不是服务器应答，或版本不是 3、4 */
#define SNTP_ERR_SERVER     (-3)    /* 服务器没有同步（LI 为 3）或层级无效（0 是 kiss-o'-death，大于 15 无效） */
#define SNTP_ERR_COOKIE     (-4)    /* 回显的发送时间戳和请求里的不一致（不是对这次请求的应答） */
#define SNTP_ERR_TIME       (-5)    /* 时间不在 2024~2100 年之间 */
#define SNTP_ERR_ARG        (-6)

/* 合法的时间范围（UNIX 秒）：2024-01-01 00:00:00 到 2100-01-01 00:00:00（UTC） */
#define SNTP_UNIX_MIN       1704067200LL
#define SNTP_UNIX_MAX       4102444800LL

/*
 * 组请求：版本 4、客户端模式，发送时间戳填 cookie_hi、cookie_lo（服务器会原样放进应答的
 * 回显字段，用来确认应答是对这次请求的）。buf 至少 SNTP_PACKET_SIZE 字节。
 */
void sntp_build_request(uint8_t *buf, uint32_t cookie_hi, uint32_t cookie_lo);

/*
 * 解析应答，成功时 *unix_sec 为 UTC 的 UNIX 秒（小数部分四舍五入）。
 * 处理 2036 年起 NTP 时间戳的回绕。返回 SNTP_OK 或上面的负数。
 */
int sntp_parse_response(const uint8_t *buf, int len, uint32_t cookie_hi, uint32_t cookie_lo,
                        int64_t *unix_sec);

/*
 * UNIX 秒加上时区偏移后换算成日期时间（tm_year 为年份减 1900，tm_mon 为 0~11），
 * 自己实现，不依赖 libc 的 gmtime。返回 0 成功，-1 参数错误。
 */
int sntp_unix_to_tm(int64_t unix_sec, int tz_offset_sec, struct tm *out);

/*
 * 公历日期时间（UTC，年 1970~2099，月 1~12）换算成 UNIX 秒。日期不合法（月日越界、
 * 2 月 30 日之类）返回 -1。
 */
int64_t sntp_tm_to_unix(int year, int mon, int day, int hour, int min, int sec);

#endif
