
#include <stdint.h>
#include <string.h>

#include <rtthread.h>
#include <sys/socket.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "config/config.h"
#include "base/tcp_server.h"
#include "protocol/modbus/mb_slave.h"
#include "tcp_server_bll.h"

#define DEBUG_TCP_SERVER_BLL
#define MAX_MB_TCP_NUM 3

typedef struct
{
    bool exist;
    int sock;
    rt_thread_t tid;
}st_t;

static st_t mb_listen_st;
static st_t mb_tcp_st[MAX_MB_TCP_NUM];

static int handle_accept_tcp_server(int sock, uint16_t port)
{
    mb_listen_st.sock = sock;
    if(port == mb_tcp_cfg.port)
    {
        for(int i = 0; i < MAX_MB_TCP_NUM; i++)
        {
            if(mb_tcp_st[i].exist == false)
            {
                return i;
            }
        }
    }
    return -1;
}
static void handle_into_tcp_server(tcp_server_mng_t *mng)
{
    if(mng->listen_port == mb_tcp_cfg.port)
    {
        for(int i = 0; i < MAX_MB_TCP_NUM; i++)
        {
            if(mb_tcp_st[i].exist == false)
            {
                mb_tcp_st[i].sock = mng->sock;
                mb_tcp_st[i].tid = mng->tid;
                break;
            }
        }
    }
}
static void handle_leave_tcp_server(tcp_server_mng_t *mng)
{
    if(mng->listen_port == mb_tcp_cfg.port)
    {
        for(int i = 0; i < MAX_MB_TCP_NUM; i++)
        {
            if(mb_tcp_st[i].tid == mng->tid)
            {
                mb_tcp_st[i].exist = false;
                break;
            }
        }
    }
}
static void handle_tcp_server_recv(tcp_server_mng_t *mng)
{
    if(mng->listen_port == mb_tcp_cfg.port)
    {         
        int ret = handle_mb_tcp_request(mng->recv_buf, mng->recv_len, 
            mng->send_buf, &mng->send_len);
        if(ret < 0) 
        {
            #ifdef DEBUG_TCP_SERVER_BLL
                LOG(ERR, "handle mb tcp errno:%d\n", ret);
            #endif
            return;
        }
        tcp_server_send(mng->sock, mng->send_buf, mng->send_len);
    }
}

void init_tcp_server_bll()
{
    accept_tcp_server_callback = handle_accept_tcp_server;
    into_tcp_server_callback = handle_into_tcp_server;
    leave_tcp_server_callback = handle_leave_tcp_server;
    tcp_server_recv_callback = handle_tcp_server_recv;

    int port = mb_tcp_cfg.port;
    mb_listen_st.tid = rt_thread_create("tcp_lis", 
        tcp_server_listen_task, (void*)&port, 1024, 10, 10);
    if (mb_listen_st.tid != RT_NULL)
        rt_thread_startup(mb_listen_st.tid);
    delay_ms(50);
}
void deinit_tcp_server_bll()
{
    closesocket(mb_listen_st.sock);
    rt_thread_delete(mb_listen_st.tid);
    
    for(int i = 0; i < MAX_MB_TCP_NUM; i++)
    {
        if(mb_tcp_st[i].exist == true)
        {
            closesocket(mb_tcp_st[i].sock);
            rt_thread_delete(mb_tcp_st[i].tid);
        }
    }
}