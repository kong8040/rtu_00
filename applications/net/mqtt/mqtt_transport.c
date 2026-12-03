/*
 * coreMQTT transport over SAL BSD sockets.
 *
 * Going through SAL (not LwIP directly) lets the same code run over Ethernet
 * and over the AT 4G netdev. coreMQTT rules for the callbacks:
 *   - return 0 when the call can be retried (timeout, would block)
 *   - return a negative value only when the connection is broken
 */

#include <rtthread.h>
#include <string.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/errno.h>
#include <netdb.h>
#include "mqtt_transport.h"
#include "net/net_egress.h"

int mqtt_transport_connect(NetworkContext_t *ctx, const char *host, uint16_t port, uint32_t recv_timeout_ms)
{
    struct addrinfo addr;
    struct addrinfo *res = RT_NULL;
    struct timeval tv;
    char port_str[8];
    int sock;

    ctx->sock = -1;

    memset(&addr, 0, sizeof(addr));
    addr.ai_family = AF_INET;
    addr.ai_socktype = SOCK_STREAM;
    addr.ai_protocol = IPPROTO_TCP;
    rt_snprintf(port_str, sizeof(port_str), "%u", (unsigned int)port);

    /* 域名解析和 socket 创建都跟默认网卡走，这两步期间把默认网卡临时切到配置的出口，
     * 创建完立刻恢复；socket 记住所属网卡，之后的 connect、收发不再需要锁 */
    if (net_egress_lock(1) != 0)
    {
        rt_kprintf("mqtt: no usable network egress\n");
        return -1;
    }
    if (getaddrinfo(host, port_str, &addr, &res) != 0 || res == RT_NULL)
    {
        net_egress_unlock();
        rt_kprintf("mqtt: resolve %s failed\n", host);
        return -1;
    }

    sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    net_egress_unlock();
    if (sock < 0)
    {
        rt_kprintf("mqtt: socket failed\n");
        freeaddrinfo(res);
        return -1;
    }

    if (connect(sock, res->ai_addr, res->ai_addrlen) != 0)
    {
        rt_kprintf("mqtt: connect %s:%s failed\n", host, port_str);
        closesocket(sock);
        freeaddrinfo(res);
        return -1;
    }
    freeaddrinfo(res);

    tv.tv_sec = recv_timeout_ms / 1000;
    tv.tv_usec = (recv_timeout_ms % 1000) * 1000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    ctx->sock = sock;
    return 0;
}

void mqtt_transport_disconnect(NetworkContext_t *ctx)
{
    if (ctx->sock >= 0)
    {
        closesocket(ctx->sock);
        ctx->sock = -1;
    }
}

int32_t mqtt_transport_recv(NetworkContext_t *ctx, void *buf, size_t len)
{
    int ret = recv(ctx->sock, buf, len, 0);

    if (ret > 0)
        return ret;
    if (ret == 0)
        return -1;                      /* peer closed the connection */
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
        return 0;                       /* receive timeout, nothing yet */
    return -1;
}

int32_t mqtt_transport_send(NetworkContext_t *ctx, const void *buf, size_t len)
{
    int ret = send(ctx->sock, buf, len, 0);

    if (ret >= 0)
        return ret;
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
        return 0;
    return -1;
}

uint32_t mqtt_transport_time_ms(void)
{
    return (uint32_t)rt_tick_get_millisecond();
}
