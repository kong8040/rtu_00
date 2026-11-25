
#ifndef _UDP_M_H_
#define _UDP_M_H_

#include <stdint.h>

#pragma pack(push, 4)

typedef struct
{
    int sock;
    uint16_t listen_port;
    uint8_t *send_buf;
    uint8_t *recv_buf;
    uint16_t send_len;
    uint16_t recv_len;
    char dest_ip[24];
    uint16_t dest_port;
} udp_mng_t;

extern void (*udp_recv_callback)(udp_mng_t *udp_mng);
void udp_receive_task(void *arg);
void udp_send_fun(udp_mng_t *udp_mng);
int init_udp(uint16_t port);

#pragma pack(pop)

#endif