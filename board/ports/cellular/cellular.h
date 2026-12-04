#ifndef _CELLULAR_H_
#define _CELLULAR_H_

#include <stdint.h>

/*
 * 4G 模块的 APN 设置（物联网专用卡用）。
 *
 * 配置里 APN 为空表示不设置，模块用自己已有的值；填写后，4G 初始化时在激活数据通道
 * （AT+QIACT）之前发 AT+QICSGP=1,1,"APN","用户名","密码",认证方式。
 * 认证方式：用户名或密码非空为 3（PAP 或 CHAP），都为空为 0。
 * 模块把 APN 存在自己的非易失存储里，所以把 APN 清空后模块仍保持上一次设置的值。
 * 4G 初始化线程要十几秒才走到设置 APN 这一步，所以开机后尽早调用 cellular_set_apn 即可。
 */

/* 记下 APN、用户名、密码。apn 为空（或 NULL）表示不设置；任何一项含双引号、反斜杠、
 * 回车换行或不可打印字符时整组忽略并打日志 */
void cellular_set_apn(const char *apn, const char *user, const char *password);

/*
 * 4G 模块信息（设备状态页用）：型号、信号强度（0~31，99 未知）、注网状态
 * （1 已注册，5 漫游，2 搜网，3 拒绝，0 未注册，0xFF 未知）。
 * 由后台线程每 10 秒用 AT 命令刷新一次，这里只读缓存，不会阻塞调用者。
 */
void cellular_module_info(char *model, uint16_t size, int *csq, int *reg);

/* 供 at_device 的 EC200X 驱动调用：把要发的 AT 命令写进 buf。返回命令长度；0 表示不需要发 */
int cellular_apn_command(char *buf, int size);

/* 模块自带 NTP 客户端的结果。实测时间数值是 UTC，tz_quarters（单位 15 分钟，东八区为 32）只是模块上报的时区信息，不是「本地时间」 */
typedef struct
{
    int year, mon, day, hour, min, sec;
    int tz_quarters;
} cellular_time_t;

/*
 * 用模块自带的 NTP 客户端向 server 校时（AT+QNTP），等模块上报结果（最多 20 秒）。
 * 4G 出口校时用它：at_device 的 AT 套接字层经 4G 收不到 UDP 应答。成功返回 0，
 * 负数失败：-1 模块没有就绪或命令失败，-2 等结果超时，-3 模块报告同步失败或时间格式不对。
 */
int cellular_ntp(const char *server, cellular_time_t *out);

#endif
