
#ifndef _UDP_M_H_
#define _UDP_M_H_

#include <stdint.h>

/*
 * UDP socket 封装。业务层只拿到句柄和对端地址，不接触 socket 结构体。
 * 函数加 udp_m_ 前缀，避免和 lwIP 自带的 udp_send、udp_recv 链接冲突。
 * 绑定到所有地址（INADDR_ANY）并打开广播接收，所以以太网口的 IP 变化不影响收包，
 * 上位机的广播搜索也能收到。
 */
typedef struct
{
    uint32_t ip;        /* 网络字节序 */
    uint16_t port;      /* 主机字节序 */
} udp_m_peer_t;

/* 打开并绑定端口，返回句柄（>= 0），失败返回负数 */
int udp_m_open(uint16_t port);

/*
 * 接收一包。timeout_ms 是等待时间。
 * 返回：> 0 收到的字节数，peer 为发送方；0 超时；< 0 socket 出错，调用者应关闭后重新打开。
 * 超过 size 的包被截断，调用者的缓冲要比最长的合法包大，截断的包长度等于 size。
 */
int udp_m_recv(int sock, uint8_t *buf, int size, udp_m_peer_t *peer, int timeout_ms);

/* 发给 peer。返回 0 成功，负数失败 */
int udp_m_send(int sock, const udp_m_peer_t *peer, const uint8_t *buf, int len);

void udp_m_close(int sock);

#endif
