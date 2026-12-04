
#include <stdint.h>

#include "sys/log.h"
#include "config/config.h"
#include "net/tcp/tcp_server.h"
#include "protocol/modbus/mb_frame.h"
#include "mb_slave_bll.h"
#include "tcp_server_bll.h"

static const mb_slave_ops_t *slave_ops;
static int tcp_started;     /* 从站任务是否已启动 */

static int handle_frame(const uint8_t *req, uint16_t req_len, uint8_t *rsp, uint16_t rsp_size)
{
    return mb_tcp_handle(slave_ops, req, req_len, rsp, rsp_size);
}

int init_tcp_server_bll(void)
{
    tcp_server_cfg_t c;
    int ret;

    if(tcp_slave_cfg.port <= 0 || tcp_slave_cfg.port > 65535)
    {
        LOG(ERR, "modbus tcp port %d illegal\n", tcp_slave_cfg.port);
        return -1;
    }
    slave_ops = mb_slave_bll_ops();
    c.port = (uint16_t)tcp_slave_cfg.port;
    c.frame_len = mb_tcp_frame_len;
    c.handle = handle_frame;
    ret = tcp_server_start(&c);
    if(ret == 0)
    {
        tcp_started = 1;
    }
    return ret;
}

/* 从站是否已启动（设备状态页用） */
int tcp_server_bll_running(void)
{
    return tcp_started;
}
