
#include <string.h>

#include <sys/socket.h>
#include <sys/errno.h>
#include <sys/time.h>
#include <netdb.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "base/soft_wdg.h"
#include "net/net_egress.h"
#include "tcp_server.h"

/* 不用非阻塞：板上 ioctlsocket 的 FIONBIO、F_SETFL 都返回 ENOSYS（errno 45）。
 * 改用 SO_RCVTIMEO 做超时轮询，accept 和 recv 超时后返回 EAGAIN，udp_m 已在板上验证这个办法 */

#define TCP_TASK_STACK      2048
#define TCP_TASK_PRIORITY   11
#define POLL_IDLE_MS        1       /* 每轮之间的间隔，等待主要花在下面的接收超时上 */
#define LISTEN_TIMEOUT_MS   5       /* accept 的等待时间 */
#define CONN_TIMEOUT_MS     2       /* 每个连接 recv 的等待时间，3 个连接都空闲时一轮约 11ms */
#define POLL_BUSY_MS        1       /* 刚处理过数据，尽快再看一遍 */
#define RETRY_DELAY_MS      2000    /* 监听失败后重试的间隔 */
#define SEND_RETRY_MAX      100     /* 发送缓冲满时最多等 100 x 2ms */
#define SEND_RETRY_MS       2

typedef struct
{
    int sock;           /* -1 表示空闲 */
    uint16_t len;       /* 接收缓冲里已有的字节数 */
} conn_t;

static tcp_server_cfg_t cfg;
static int started;
/* 软件看门狗的 id，任务建好后才注册，注册前上报会被忽略 */
static volatile int wdg_id = -1;
static conn_t conns[TCP_SERVER_MAX_CONN];
/* 缓冲是静态的，只有服务任务使用 */
static uint8_t rx_buf[TCP_SERVER_MAX_CONN][TCP_SERVER_BUF_SIZE];
static uint8_t tx_buf[TCP_SERVER_BUF_SIZE];

static int is_again(void)
{
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR;
}

static void set_poll_timeout(int sock, int ms)
{
    struct timeval tv;

    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    if(setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0)
    {
        LOG(ERR, "set recv timeout failed, errno %d\n", errno);
    }
}

static int open_listen(uint16_t port)
{
    struct sockaddr_in addr;
    int sock, on = 1;

    /* 本地 socket：加锁避开上行连接的出口切换窗口，保证建在 e0 上 */
    if(net_egress_lock(0) != 0)
    {
        LOG(ERR, "tcp egress lock failed\n");
        return -1;
    }
    sock = socket(AF_INET, SOCK_STREAM, 0);
    net_egress_unlock();
    if(sock < 0)
    {
        LOG(ERR, "tcp socket failed, errno %d\n", errno);
        return -1;
    }
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if(bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        LOG(ERR, "tcp bind port %d failed, errno %d\n", port, errno);
        closesocket(sock);
        return -1;
    }
    if(listen(sock, 2) < 0)
    {
        LOG(ERR, "tcp listen port %d failed, errno %d\n", port, errno);
        closesocket(sock);
        return -1;
    }
    set_poll_timeout(sock, LISTEN_TIMEOUT_MS);
    return sock;
}

static void conn_options(int sock)
{
    int no_delay = 1;
    int keep_alive = 1;
    int keep_idle = 60;
    int keep_interval = 3;
    int keep_count = 2;

    set_poll_timeout(sock, CONN_TIMEOUT_MS);
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(no_delay));
    setsockopt(sock, SOL_SOCKET, SO_KEEPALIVE, &keep_alive, sizeof(keep_alive));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPIDLE, &keep_idle, sizeof(keep_idle));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPINTVL, &keep_interval, sizeof(keep_interval));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPCNT, &keep_count, sizeof(keep_count));
}

static void close_conn(int i)
{
    closesocket(conns[i].sock);
    conns[i].sock = -1;
    conns[i].len = 0;
}

/* 全部发完返回 0，对端出错返回 -1 */
static int send_all(int sock, const uint8_t *buf, int len)
{
    int sent = 0, ret, retry = 0;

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
            return -1;
        }
    }
    return 0;
}

/* 收一次并处理缓冲里所有完整的帧。有数据或连接关闭返回 1，什么都没发生返回 0 */
static int serve_conn(int i)
{
    conn_t *c = &conns[i];
    uint8_t *buf = rx_buf[i];
    int n, fl, rl;

    n = recv(c->sock, buf + c->len, TCP_SERVER_BUF_SIZE - c->len, 0);
    if(n == 0)
    {
        close_conn(i);
        return 1;
    }
    if(n < 0)
    {
        if(is_again())
        {
            return 0;
        }
        LOG(INFO, "tcp conn %d closed, errno %d\n", i, errno);
        close_conn(i);
        return 1;
    }
    c->len += n;

    while(c->len > 0)
    {
        fl = cfg.frame_len(buf, c->len);
        if(fl < 0 || fl > TCP_SERVER_BUF_SIZE)
        {
            LOG(ERR, "tcp conn %d illegal frame, close\n", i);
            close_conn(i);
            return 1;
        }
        if(fl == 0)
        {
            /* 缓冲满了还凑不成一帧，只能是协议不对 */
            if(c->len >= TCP_SERVER_BUF_SIZE)
            {
                LOG(ERR, "tcp conn %d frame too long, close\n", i);
                close_conn(i);
            }
            break;
        }
        rl = cfg.handle(buf, (uint16_t)fl, tx_buf, sizeof(tx_buf));
        if(rl > 0 && send_all(c->sock, tx_buf, rl) < 0)
        {
            LOG(INFO, "tcp conn %d send failed, close\n", i);
            close_conn(i);
            return 1;
        }
        c->len -= fl;
        memmove(buf, buf + fl, c->len);
    }
    return 1;
}

static void accept_conn(int listen_sock)
{
    struct sockaddr_in from;
    socklen_t from_len = sizeof(from);
    int sock, i;

    sock = accept(listen_sock, (struct sockaddr *)&from, &from_len);
    if(sock < 0)
    {
        return;
    }
    for(i = 0; i < TCP_SERVER_MAX_CONN; i++)
    {
        if(conns[i].sock < 0)
        {
            break;
        }
    }
    if(i >= TCP_SERVER_MAX_CONN)
    {
        LOG(ERR, "tcp connections exceeded, refuse %s\n", inet_ntoa(from.sin_addr));
        closesocket(sock);
        return;
    }
    conn_options(sock);
    conns[i].sock = sock;
    conns[i].len = 0;
    LOG(INFO, "tcp conn %d accepted from %s:%d\n", i, inet_ntoa(from.sin_addr), ntohs(from.sin_port));
}

static void tcp_server_task(void *arg)
{
    int listen_sock = -1, i, busy;

    (void)arg;
    while(1)
    {
        soft_wdg_report(wdg_id);
        if(listen_sock < 0)
        {
            listen_sock = open_listen(cfg.port);
            if(listen_sock < 0)
            {
                delay_ms(RETRY_DELAY_MS);
                continue;
            }
            LOG(INFO, "tcp server listen on port %d\n", cfg.port);
        }

        accept_conn(listen_sock);

        busy = 0;
        for(i = 0; i < TCP_SERVER_MAX_CONN; i++)
        {
            if(conns[i].sock >= 0)
            {
                busy |= serve_conn(i);
            }
        }
        delay_ms(busy ? POLL_BUSY_MS : POLL_IDLE_MS);
    }
}

int tcp_server_start(const tcp_server_cfg_t *c)
{
    int i, ret;

    if(c == NULL || c->port == 0 || c->frame_len == NULL || c->handle == NULL)
    {
        return -1;
    }
    if(started)
    {
        return -2;
    }
    cfg = *c;
    for(i = 0; i < TCP_SERVER_MAX_CONN; i++)
    {
        conns[i].sock = -1;
        conns[i].len = 0;
    }
    ret = task_create("tcp_srv", tcp_server_task, NULL, TCP_TASK_STACK, TCP_TASK_PRIORITY);
    if(ret != 0)
    {
        return -3;
    }
    started = 1;
    wdg_id = soft_wdg_register("tcp_srv");
    if(wdg_id < 0)
    {
        LOG(ERR, "tcp server task register soft wdg failed\n");
    }
    return 0;
}
