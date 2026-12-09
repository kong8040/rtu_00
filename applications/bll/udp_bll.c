
#include <stdint.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "sys/sys_reset.h"
#include "config/config_tool.h"
#include "net/net_if.h"
#include "net/udp/udp_m.h"
#include "base/soft_wdg.h"
#include "udp_bll.h"

#define UDP_TASK_STACK      2048
#define UDP_TASK_PRIORITY   9
#define UDP_RECV_TIMEOUT_MS 1000
#define UDP_REOPEN_DELAY_MS 2000
#define RESET_DELAY_MS      200     /* 应答发出网口需要的时间，复位前等一下 */

/* 接收缓冲比最长的合法请求帧（525 字节）大，更长的包被截断后过不了校验。
 * 缓冲是静态的，只有这一个任务使用 */
static uint8_t rx_buf[CFG_TOOL_MAX_FRAME + 16];
static uint8_t tx_buf[CFG_TOOL_MAX_FRAME + 16];

/* 处理一包，返回 1 表示需要在发完应答后复位 */
static int handle_packet(int sock, int len, const udp_m_peer_t *peer)
{
    char ip[20];
    int reply;

    net_if_get_ip(ip, sizeof(ip));
    reply = handle_config_tool(rx_buf, (uint16_t)len, tx_buf, sizeof(tx_buf), ip);
    if(reply <= 0)
    {
        /* 负数是这一帧不需要应答（不是完整帧、CRC 错），不能当长度用 */
        return 0;
    }
    udp_m_send(sock, peer, tx_buf, reply);

    /* 只有命令执行成功才复位，失败的应答 STATUS 为 0xFF */
    if((rx_buf[CMD] == RESTART || rx_buf[CMD] == RESTORE_DEFAULT) && tx_buf[STATUS] == 0)
    {
        return 1;
    }
    return 0;
}

/* 软件看门狗的 id，任务建好后才注册，注册前上报会被忽略 */
static volatile int wdg_id = -1;

static void udp_task(void *arg)
{
    int sock = -1;

    (void)arg;
    while(1)
    {
        udp_m_peer_t peer;
        int len;

        soft_wdg_report(wdg_id);

        if(sock < 0)
        {
            sock = udp_m_open(TOOL_LISTEN_PORT);
            if(sock < 0)
            {
                delay_ms(UDP_REOPEN_DELAY_MS);
                continue;
            }
        }
        len = udp_m_recv(sock, rx_buf, sizeof(rx_buf), &peer, UDP_RECV_TIMEOUT_MS);
        if(len == 0)
        {
            continue;
        }
        if(len < 0)
        {
            /* socket 出错：关掉重开，并且等一下，免得出错时空转占满 CPU */
            LOG(ERR, "udp receive failed (%d), reopen\n", len);
            udp_m_close(sock);
            sock = -1;
            delay_ms(UDP_REOPEN_DELAY_MS);
            continue;
        }
        if(handle_packet(sock, len, &peer))
        {
            delay_ms(RESET_DELAY_MS);
            sys_reset();
        }
    }
}

int init_udp_bll(void)
{
    int ret;

    ret = task_create("udp", udp_task, NULL, UDP_TASK_STACK, UDP_TASK_PRIORITY);
    if(ret == 0)
    {
        wdg_id = soft_wdg_register("udp");
        if(wdg_id < 0)
        {
            LOG(ERR, "udp task register soft wdg failed\n");
        }
    }
    return ret;
}
