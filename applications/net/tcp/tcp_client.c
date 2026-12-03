
#include <string.h>

#include <sys/socket.h>
#include <sys/errno.h>
#include <sys/time.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/sys_tick.h"
#include "net/net_egress.h"
#include "tcp_client.h"

#define RECV_SLICE_MS   20      /* 每次 recv 最多等多久，到时间后检查总超时 */
#define SEND_RETRY_MAX  100     /* 发送缓冲满时最多等 100 x 2ms */
#define SEND_RETRY_MS   2

static int sock = -1;
/* 已收到但还没凑成一帧的字节，一个连接只由一个任务使用 */
static uint16_t pending;

static int is_again(void)
{
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR;
}

static void set_timeout(int s, int opt, uint32_t ms)
{
    struct timeval tv;

    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    if(setsockopt(s, SOL_SOCKET, opt, &tv, sizeof(tv)) < 0)
    {
        LOG(ERR, "tcp client set timeout failed, errno %d\n", errno);
    }
}

int tcp_client_connect(const char *ip, uint16_t port, uint32_t timeout_ms)
{
    struct sockaddr_in addr;
    int s, no_delay = 1, keep_alive = 1;
    int keep_idle = 60, keep_interval = 3, keep_count = 2;

    if(ip == NULL || port == 0)
    {
        return -1;
    }
    tcp_client_close();

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = inet_addr(ip);
    if(addr.sin_addr.s_addr == INADDR_NONE)
    {
        LOG(ERR, "tcp client illegal ip %s\n", ip);
        return -2;
    }

    /* 本地 socket：加锁避开上行连接的出口切换窗口，保证建在 e0 上 */
    if(net_egress_lock(0) != 0)
    {
        LOG(ERR, "tcp client egress lock failed\n");
        return -3;
    }
    s = socket(AF_INET, SOCK_STREAM, 0);
    net_egress_unlock();
    if(s < 0)
    {
        LOG(ERR, "tcp client socket failed, errno %d\n", errno);
        return -3;
    }
    /* connect 的等待时间由发送超时决定 */
    set_timeout(s, SO_SNDTIMEO, timeout_ms);
    if(connect(s, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        closesocket(s);
        return -4;
    }
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(no_delay));
    setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, &keep_alive, sizeof(keep_alive));
    setsockopt(s, IPPROTO_TCP, TCP_KEEPIDLE, &keep_idle, sizeof(keep_idle));
    setsockopt(s, IPPROTO_TCP, TCP_KEEPINTVL, &keep_interval, sizeof(keep_interval));
    setsockopt(s, IPPROTO_TCP, TCP_KEEPCNT, &keep_count, sizeof(keep_count));
    set_timeout(s, SO_RCVTIMEO, RECV_SLICE_MS);
    set_timeout(s, SO_SNDTIMEO, 1000);

    pending = 0;
    sock = s;
    return 0;
}

void tcp_client_close(void)
{
    if(sock >= 0)
    {
        closesocket(sock);
        sock = -1;
    }
    pending = 0;
}

int tcp_client_is_connected(void)
{
    return sock >= 0;
}

int tcp_client_send(const uint8_t *buf, uint16_t len)
{
    int sent = 0, ret, retry = 0;

    if(sock < 0 || buf == NULL || len == 0)
    {
        return -1;
    }
    while(sent < len)
    {
        ret = send(sock, buf + sent, len - sent, 0);
        if(ret > 0)
        {
            sent += ret;
            retry = 0;
        }
        else if(ret < 0 && is_again() && retry++ < SEND_RETRY_MAX)
        {
            delay_ms(SEND_RETRY_MS);
        }
        else
        {
            LOG(ERR, "tcp client send failed, errno %d\n", errno);
            tcp_client_close();
            return -2;
        }
    }
    return 0;
}

void tcp_client_flush(void)
{
    uint8_t tmp[64];
    int n, guard = 0;
    struct timeval tv, old;
    socklen_t ol = sizeof(old);

    pending = 0;
    if(sock < 0)
    {
        return;
    }
    /* 临时把接收超时压到最短，读空已到达的数据 */
    if(getsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &old, &ol) < 0)
    {
        return;
    }
    tv.tv_sec = 0;
    tv.tv_usec = 1000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    while(guard++ < 32)
    {
        n = recv(sock, tmp, sizeof(tmp), 0);
        if(n <= 0)
        {
            break;
        }
    }
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &old, sizeof(old));
}

int tcp_client_recv_frame(uint8_t *buf, uint16_t size, uint32_t timeout_ms,
                          int (*frame_len)(const uint8_t *buf, uint16_t len))
{
    uint32_t start = sys_tick_ms();
    int n, fl;

    if(buf == NULL || size == 0 || frame_len == NULL)
    {
        return -3;
    }
    if(sock < 0)
    {
        return -1;
    }
    while(1)
    {
        fl = frame_len(buf, pending);
        if(fl < 0 || fl > size)
        {
            LOG(ERR, "tcp client illegal frame, close\n");
            tcp_client_close();
            return -2;
        }
        if(fl > 0)
        {
            /* 这里只返回一帧；缓冲里多出来的字节（粘包）对请求应答式的主站不会出现，丢弃 */
            pending = 0;
            return fl;
        }
        if((uint32_t)(sys_tick_ms() - start) >= timeout_ms)
        {
            return 0;
        }
        if(pending >= size)
        {
            LOG(ERR, "tcp client frame too long, close\n");
            tcp_client_close();
            return -2;
        }
        n = recv(sock, buf + pending, size - pending, 0);
        if(n > 0)
        {
            pending = (uint16_t)(pending + n);
        }
        else if(n == 0)
        {
            tcp_client_close();
            return -1;
        }
        else if(!is_again())
        {
            LOG(INFO, "tcp client recv failed, errno %d\n", errno);
            tcp_client_close();
            return -1;
        }
    }
}
