/*
 * Network interface probe.
 *
 *   net_probe <netdev> [host] [port]
 *
 * Temporarily makes <netdev> the default network interface, resolves host and
 * creates a TCP socket, puts the old default back at once, then prints which
 * netdev the socket was bound to and tries a connect. Used to check that a
 * socket created while another netdev is the default stays on that netdev.
 * Default target: www.baidu.com:80.
 */

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST
#include <string.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/errno.h>
#include <netdb.h>
#include <netdev.h>
#include <sal_low_lvl.h>

static void net_probe(int argc, char **argv)
{
    const char *host = "www.baidu.com";
    const char *port = "80";
    struct netdev *target;
    struct netdev *old;
    struct addrinfo addr;
    struct addrinfo *res = RT_NULL;
    struct sal_socket *ss;
    struct timeval tv;
    unsigned char *ip;
    int sock = -1;
    int ret;

    if (argc < 2)
    {
        rt_kprintf("usage: net_probe <netdev> [host] [port]   e.g. net_probe ec800\n");
        return;
    }
    if (argc > 2)
        host = argv[2];
    if (argc > 3)
        port = argv[3];

    target = netdev_get_by_name(argv[1]);
    if (target == RT_NULL)
    {
        rt_kprintf("net_probe: netdev %s not found\n", argv[1]);
        return;
    }
    if (!netdev_is_up(target))
    {
        rt_kprintf("net_probe: netdev %s is not up\n", argv[1]);
        return;
    }

    old = netdev_default;
    rt_kprintf("net_probe: default before: %s, probing via %s\n", old ? old->name : "none", target->name);

    netdev_set_default(target);

    memset(&addr, 0, sizeof(addr));
    addr.ai_family = AF_INET;
    addr.ai_socktype = SOCK_STREAM;
    addr.ai_protocol = IPPROTO_TCP;
    ret = getaddrinfo(host, port, &addr, &res);
    if (ret != 0 || res == RT_NULL)
    {
        if (old)
            netdev_set_default(old);
        rt_kprintf("net_probe: resolve %s via %s failed (%d)\n", host, target->name, ret);
        return;
    }

    sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);

    /* put the default netdev back before anything else */
    if (old)
        netdev_set_default(old);

    ip = (unsigned char *)&((struct sockaddr_in *)res->ai_addr)->sin_addr.s_addr;
    rt_kprintf("net_probe: %s resolved to %u.%u.%u.%u\n", host,
               (unsigned int)ip[0], (unsigned int)ip[1], (unsigned int)ip[2], (unsigned int)ip[3]);
    rt_kprintf("net_probe: default after: %s\n", netdev_default ? netdev_default->name : "none");

    if (sock < 0)
    {
        rt_kprintf("net_probe: socket failed\n");
        freeaddrinfo(res);
        return;
    }

    ss = sal_get_socket(sock);
    rt_kprintf("net_probe: socket %d is on netdev %s\n", sock,
               (ss && ss->netdev) ? ss->netdev->name : "unknown");

    tv.tv_sec = 5;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    ret = connect(sock, res->ai_addr, res->ai_addrlen);
    rt_kprintf("net_probe: connect %s:%s -> %s (ret %d, errno %d)\n", host, port,
               ret == 0 ? "OK" : "failed", ret, errno);

    closesocket(sock);
    freeaddrinfo(res);
}
MSH_CMD_EXPORT(net_probe, check which netdev a new socket lands on: net_probe <netdev> [host] [port]);

#endif /* ENABLE_SELF_TEST */
