#ifndef _NTP_SYNC_H_
#define _NTP_SYNC_H_

/*
 * 开机联网后用公共 NTP 服务器校一次时间。
 *
 * 一个会退出的短任务：等到有可用的网络出口（net_egress，4G 优先或以太网，按配置），
 * 依次向 3 个服务器（阿里、腾讯、公共池 cn.pool.ntp.org）发 SNTP 请求，第一个成功的为准，换算成东八区
 * 本地时间后调用 sys_time_set，然后任务退出。一轮 3 个都失败等 30 秒再来，最多 20 轮，之后放弃。
 * 走 4G 出口时用模块自带的 NTP（AT+QNTP），走以太网出口时用 UDP SNTP（base/sntp）。
 * 设备没有时区配置，固定东八区。没有外网（只有局域网）时不会改时间。
 * 域名解析和 socket 创建在 net_egress 的锁里，和 MQTT 走同一个出口。
 */

/* 创建校时任务。返回 0 成功，负数失败 */
int init_ntp_sync(void);

/* 同步执行一次校时（不等待、不重试），供测试命令用。host 为 NULL 试内置的 3 个服务器，
 * 否则只试 host。出口是 4G 时走模块自带的 NTP，否则走 UDP SNTP。返回 0 成功，负数失败 */
int ntp_sync_once(const char *host);

#endif
