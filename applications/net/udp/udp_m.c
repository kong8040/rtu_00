
#include <string.h>

#include <rtthread.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/errno.h>

#include "sys/log.h"
#include "net/net_egress.h"
#include "udp_m.h"

int udp_m_open(uint16_t port)
{
    struct sockaddr_in host;
    int sock, on = 1;

    /* 本地 socket：加锁避开上行连接的出口切换窗口，保证建在 e0 上 */
    if(net_egress_lock(0) != 0)
    {
        LOG(ERR, "udp egress lock failed\n");
        return -1;
    }
    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    net_egress_unlock();
    if(sock < 0)
    {
        LOG(ERR, "udp socket failed, errno %d\n", errno);
        return -1;
    }
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &on, sizeof(on));

    memset(&host, 0, sizeof(host));
    host.sin_family = AF_INET;
    host.sin_addr.s_addr = htonl(INADDR_ANY);
    host.sin_port = htons(port);
    if(bind(sock, (struct sockaddr *)&host, sizeof(host)) < 0)
    {
        LOG(ERR, "udp bind port %d failed, errno %d\n", port, errno);
        closesocket(sock);
        return -2;
    }
    return sock;
}

int udp_m_recv(int sock, uint8_t *buf, int size, udp_m_peer_t *peer, int timeout_ms)
{
    struct timeval tv;
    struct sockaddr_in from;
    socklen_t from_len = sizeof(from);
    int len;

    if(sock < 0 || buf == NULL || size <= 0)
    {
        return -1;
    }
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    len = recvfrom(sock, buf, size, 0, (struct sockaddr *)&from, &from_len);
    if(len < 0)
    {
        /* 没有数据就超时返回，不是出错 */
        if(errno == EAGAIN || errno == EWOULDBLOCK || errno == ETIMEDOUT)
        {
            return 0;
        }
        return -2;
    }
    if(peer != NULL)
    {
        peer->ip = from.sin_addr.s_addr;
        peer->port = ntohs(from.sin_port);
    }
    return len;
}

int udp_m_send(int sock, const udp_m_peer_t *peer, const uint8_t *buf, int len)
{
    struct sockaddr_in to;

    if(sock < 0 || peer == NULL || buf == NULL || len <= 0)
    {
        return -1;
    }
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = peer->ip;
    to.sin_port = htons(peer->port);
    if(sendto(sock, buf, len, 0, (struct sockaddr *)&to, sizeof(to)) < 0)
    {
        LOG(ERR, "udp send failed, errno %d\n", errno);
        return -2;
    }
    return 0;
}

void udp_m_close(int sock)
{
    if(sock >= 0)
    {
        closesocket(sock);
    }
}
