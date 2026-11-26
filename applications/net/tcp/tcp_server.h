
#ifndef _TCP_SERVER_H_
#define _TCP_SERVER_H_

#include <rtthread.h>

#pragma pack(push, 4)

#define TCP_SERVER_BUF_SIZE      256

typedef struct
{
    rt_thread_t tid;
    uint16_t listen_port;
    int sock;
    uint8_t *send_buf;
    uint8_t *recv_buf;
    uint16_t send_len;
    uint16_t recv_len;
}tcp_server_mng_t;

extern int (*accept_tcp_server_callback)(int sock, uint16_t port);
extern void (*into_tcp_server_callback)(tcp_server_mng_t *mng);
extern void (*leave_tcp_server_callback)(tcp_server_mng_t *mng);
extern void (*tcp_server_recv_callback)(tcp_server_mng_t *mng);
void tcp_server_send(int sock, uint8_t *buf, uint16_t len);
void tcp_server_listen_task(void *arg);

#pragma pack(pop)

#endif