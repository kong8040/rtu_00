#include <stdint.h>
#include <string.h>

#include <rtthread.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/errno.h>
#include <netdb.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "sys/sys_tick.h"
#include "sys/sys_time.h"
#include "base/sntp.h"
#include "net/net_egress.h"
#include "cellular.h"
#include "ntp_sync.h"

#define NTP_TASK_STACK          1536
#define NTP_TASK_PRIORITY       15
#define NTP_PORT                "123"
#define NTP_TZ_OFFSET_SEC       (8 * 3600)  /* 设备没有时区配置，固定东八区 */
#define NTP_RECV_TIMEOUT_MS     3000
#define NTP_WAIT_NET_MS         2000        /* 等可用出口时的检查间隔 */
#define NTP_ROUND_WAIT_MS       30000       /* 一轮都失败后等多久再来 */
#define NTP_MAX_ROUNDS          20

static const char *const servers[] = { "ntp.aliyun.com", "time1.cloud.tencent.com", "cn.pool.ntp.org" };
#define SERVER_NUM  ((int)(sizeof(servers) / sizeof(servers[0])))

/* 向一个服务器要一次时间，成功返回 0 并给出 UTC 的 UNIX 秒；负数失败 */
static int ask_server(const char *host, int64_t *unix_sec)
{
    struct addrinfo hints;
    struct addrinfo *res = NULL;
    struct timeval tv;
    uint8_t pkt[SNTP_PACKET_SIZE];
    uint8_t rsp[SNTP_PACKET_SIZE + 24];
    uint32_t cookie_hi, cookie_lo;
    int sock, n, ret;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;

    /* 域名解析和 socket 创建都跟默认网卡走，这两步在 net_egress 的锁里切到配置的出口，
     * socket 记住所属网卡，之后的收发不再需要锁 */
    if(net_egress_lock(1) != 0)
    {
        return -1;
    }
    if(getaddrinfo(host, NTP_PORT, &hints, &res) != 0 || res == NULL)
    {
        net_egress_unlock();
        return -2;
    }
    sock = socket(res->ai_family, res->ai_socktype, 0);
    net_egress_unlock();
    if(sock < 0)
    {
        freeaddrinfo(res);
        return -3;
    }

    tv.tv_sec = NTP_RECV_TIMEOUT_MS / 1000;
    tv.tv_usec = (NTP_RECV_TIMEOUT_MS % 1000) * 1000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    /* cookie：发送时间戳填一个不容易重复的值，应答里必须原样回显 */
    cookie_hi = sys_tick_ms();
    cookie_lo = ~cookie_hi ^ 0x5A5AA5A5UL;
    sntp_build_request(pkt, cookie_hi, cookie_lo);

    ret = -4;
    if(sendto(sock, pkt, sizeof(pkt), 0, res->ai_addr, res->ai_addrlen) == (int)sizeof(pkt))
    {
        n = recvfrom(sock, rsp, sizeof(rsp), 0, NULL, NULL);
        if(n <= 0)
        {
            ret = -5;
        }
        else
        {
            ret = sntp_parse_response(rsp, n, cookie_hi, cookie_lo, unix_sec);
            if(ret != SNTP_OK)
            {
                LOG(ERR, "ntp %s: bad response (%d)\n", host, ret);
                ret = -6;
            }
        }
    }
    closesocket(sock);
    freeaddrinfo(res);
    return ret;
}

/*
 * 走 4G 时用模块自带的 NTP（AT+QNTP）：at_device 的 AT 套接字层经 4G 收不到 UDP 应答。
 * 实测模块返回的时间数值是 UTC（同一时刻电脑是 17:10，模块给 09:10，后面跟的 +32 是时区信息，
 * 不是「本地时间」），所以按 UTC 处理，不减时区；设备本地时间由调用者统一加固定的东八区。
 */
static int ask_cellular(const char *host, int64_t *unix_sec)
{
    cellular_time_t ct;
    int64_t t;
    int ret;

    ret = cellular_ntp(host, &ct);
    if(ret != 0)
    {
        return ret;
    }
    t = sntp_tm_to_unix(ct.year, ct.mon, ct.day, ct.hour, ct.min, ct.sec);
    if(t < 0)
    {
        return -3;
    }
    if(t < SNTP_UNIX_MIN || t >= SNTP_UNIX_MAX)
    {
        return -3;
    }
    *unix_sec = t;
    return 0;
}

/* 按列表依次试服务器，第一个成功的校时。出口是 4G 走模块 NTP，否则走 UDP SNTP。返回 0 成功 */
static int sync_hosts(const char *const *list, int num)
{
    struct tm tm;
    int64_t t = 0;
    int i, ret, cellular;

    for(i = 0; i < num; i++)
    {
        cellular = net_egress_pick_is_cellular();
        ret = cellular ? ask_cellular(list[i], &t) : ask_server(list[i], &t);
        if(ret != 0)
        {
            LOG(INFO, "ntp %s via %s failed (%d)\n", list[i], cellular ? "4g" : "udp", ret);
            continue;
        }
        if(sntp_unix_to_tm(t, NTP_TZ_OFFSET_SEC, &tm) != 0)
        {
            continue;
        }
        ret = sys_time_set(&tm);
        if(ret != SYS_TIME_OK)
        {
            LOG(ERR, "ntp: set time failed (%d)\n", ret);
            return -1;
        }
        LOG(INFO, "ntp: synced from %s via %s, local time %04d-%02d-%02d %02d:%02d:%02d\n", list[i],
            cellular ? "4g" : "udp",
            tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
        return 0;
    }
    return -1;
}

static int sync_round(void)
{
    return sync_hosts(servers, SERVER_NUM);
}

int ntp_sync_once(const char *host)
{
    if(host != NULL)
    {
        return sync_hosts(&host, 1);
    }
    return sync_round();
}

static void ntp_task(void *arg)
{
    int round;

    (void)arg;
    for(round = 0; round < NTP_MAX_ROUNDS; round++)
    {
        /* 等有可用出口：4G 刚开机要几十秒才注册上 */
        while(net_egress_pick_name() == NULL)
        {
            delay_ms(NTP_WAIT_NET_MS);
        }
        if(sync_round() == 0)
        {
            return;
        }
        delay_ms(NTP_ROUND_WAIT_MS);
    }
    LOG(ERR, "ntp: gave up after %d rounds, time not changed\n", NTP_MAX_ROUNDS);
}

/* 板上测试命令：ntp_test。同步执行一次校时（会修改设备时间），打印结果 */
#if ENABLE_SELF_TEST
static int ntp_test(int argc, char **argv)
{
    struct tm tm;
    int ret;

    /* ntp_test [服务器]：不带参数用内置的 3 个服务器；带参数只试这一个（测试时指向本机的假服务器） */
    ret = ntp_sync_once(argc > 1 ? argv[1] : NULL);
    if(ret == 0 && sys_time_get(&tm) == 0)
    {
        rt_kprintf("ntp_test: OK, device time now %04d-%02d-%02d %02d:%02d:%02d\n",
                   tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    }
    else
    {
        rt_kprintf("ntp_test: FAILED (%d)\n", ret);
    }
    return 0;
}
MSH_CMD_EXPORT(ntp_test, sync time from NTP once: ntp_test [server]);
#endif /* ENABLE_SELF_TEST */

int init_ntp_sync(void)
{
    /* 会退出的短任务，栈和控制块放主堆，退出后由系统回收 */
    return task_create_temp("ntp", ntp_task, NULL, NTP_TASK_STACK, NTP_TASK_PRIORITY);
}
