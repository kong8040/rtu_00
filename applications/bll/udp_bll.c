
#include <stdio.h>
#include <stdlib.h>

#include <rtthread.h>
#include <sys/socket.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "config/config_tool.h"
#include "base/udp_m.h"
#include "udp_bll.h"

static udp_mng_t tool_udp_mng;
static rt_thread_t tool_tid;
static void handle_udp_recv(udp_mng_t *udp_mng)
{
    if(udp_mng->listen_port == TOOL_LISTEN_PORT)
    {
		udp_mng->send_buf = malloc(2096);
        uint16_t len = handle_config_tool(
            udp_mng->recv_buf, udp_mng->recv_len,
            udp_mng->send_buf);
        if(len <= 0) 
		{
			free(udp_mng->send_buf);
			return;
		}
        udp_mng->send_len = len;
        udp_send_fun(udp_mng);
		free(udp_mng->send_buf);
		
		if(udp_mng->recv_buf[CMD] == RESTART ||
			udp_mng->recv_buf[CMD] == RESTORE_DEFAULT)
		{
			rt_hw_cpu_reset();
		}
    }
}

void init_udp_bll()
{
    udp_recv_callback = handle_udp_recv;

    int sock = init_udp(TOOL_LISTEN_PORT);
    tool_udp_mng.sock = sock;
    tool_udp_mng.recv_buf = malloc(2096);
    tool_tid = rt_thread_create("udp_recv", 
        udp_receive_task, (void*)&tool_udp_mng, 2048, 9, 10);
    if (tool_tid != RT_NULL)
        rt_thread_startup(tool_tid);
    delay_ms(50);
}
void deinit_udp_bll()
{
    if(tool_udp_mng.sock != 0)
        closesocket(tool_udp_mng.sock);
    free(tool_udp_mng.recv_buf);
    if(tool_tid != RT_NULL)
    {
        rt_thread_delete(tool_tid);
    }
}