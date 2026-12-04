#include <string.h>

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST
#include <sys/socket.h>
#include <sal_low_lvl.h>
#include <netdev.h>
#include <sal_socket.h>

#include "config/config.h"
#include "net_egress.h"

/*
 * 板上测试命令：egress_test
 * 对四种出口配置各建一个 socket，看它落在哪块网卡上，并核对解锁后默认网卡回到 e0。
 * 不连接任何服务器；测试期间临时改 system_cfg.netdev_default，结束时恢复。
 * 预期按各网卡当时是否可用推算：4G 没有 IP 就按没有 4G，e0 没有 IP 就按没有以太网。
 */

static int check(const char *name, int ok)
{
    rt_kprintf("  %-52s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

/* 在 uplink 指定的方式下建一个 socket，返回它所属网卡名；建不出来返回 NULL。lock_ret 带回加锁结果 */
static const char *socket_netdev(int uplink, int *lock_ret)
{
    static char name[RT_NAME_MAX + 1];
    struct sal_socket *ss;
    int sock;

    name[0] = '\0';
    *lock_ret = net_egress_lock(uplink);
    if(*lock_ret != 0)
    {
        return NULL;
    }
    sock = socket(AF_INET, SOCK_STREAM, 0);
    net_egress_unlock();
    if(sock < 0)
    {
        return NULL;
    }
    ss = sal_get_socket(sock);
    if(ss != NULL && ss->netdev != NULL)
    {
        rt_strncpy(name, ss->netdev->name, RT_NAME_MAX);
        name[RT_NAME_MAX] = '\0';
    }
    closesocket(sock);
    return name[0] != '\0' ? name : NULL;
}

static int egress_test(int argc, char **argv)
{
    static const char *mode_name[] = { "CELLULAR_CH", "ETH_CH", "AUTO_CELLULAR_FIRST", "AUTO_ETH_FIRST" };
    struct netdev *eth = netdev_get_by_name("e0");
    struct netdev *cell = netdev_get_by_name("ec800");
    uint8_t saved = system_cfg.netdev_default;
    int cell_ok, eth_ok;
    int pass = 1;
    int mode, lr;
    const char *n;
    const char *want;
    char msg[64];

    (void)argc;
    (void)argv;
    rt_kprintf("e0: %s, ec800: %s, default now: %s\n", eth ? "found" : "missing",
               cell ? "found" : "missing", netdev_default ? netdev_default->name : "none");
    pass &= check("default netdev is e0", netdev_default == eth);

    for(mode = CELLULAR_CH; mode <= AUTO_ETH_FIRST; mode++)
    {
        system_cfg.netdev_default = (uint8_t)mode;
        rt_kprintf("mode %s: pick=%s\n", mode_name[mode], net_egress_pick_name() ? net_egress_pick_name() : "none");
    }

    /* 4G 是否可用，用「4G 优先」时的选择结果判断 */
    system_cfg.netdev_default = CELLULAR_CH;
    cell_ok = (net_egress_pick_name() != NULL);
    system_cfg.netdev_default = ETH_CH;
    eth_ok = (net_egress_pick_name() != NULL);
    rt_kprintf("cellular usable: %s, ethernet usable: %s\n", cell_ok ? "yes" : "no", eth_ok ? "yes" : "no");

    for(mode = CELLULAR_CH; mode <= AUTO_ETH_FIRST; mode++)
    {
        system_cfg.netdev_default = (uint8_t)mode;
        if(mode == CELLULAR_CH)
            want = cell_ok ? "ec800" : NULL;
        else if(mode == ETH_CH)
            want = eth_ok ? "e0" : NULL;
        else if(mode == AUTO_CELLULAR_FIRST)
            want = cell_ok ? "ec800" : (eth_ok ? "e0" : NULL);
        else
            want = eth_ok ? "e0" : (cell_ok ? "ec800" : NULL);

        n = socket_netdev(1, &lr);
        rt_snprintf(msg, sizeof(msg), "%s: uplink socket on %s", mode_name[mode], want ? want : "nothing (no egress)");
        if(want == NULL)
            pass &= check(msg, lr != 0);
        else
            pass &= check(msg, lr == 0 && n != NULL && strcmp(n, want) == 0);
        rt_snprintf(msg, sizeof(msg), "%s: default restored to e0", mode_name[mode]);
        pass &= check(msg, netdev_default == eth);
    }

    /* 本地 socket 不管出口配置怎么选，都在 e0 */
    system_cfg.netdev_default = CELLULAR_CH;
    n = socket_netdev(0, &lr);
    pass &= check("local socket stays on e0 (config CELLULAR_CH)", lr == 0 && n != NULL && strcmp(n, "e0") == 0);

    /* 加锁、解锁可以反复来 */
    system_cfg.netdev_default = AUTO_ETH_FIRST;
    if(eth_ok || cell_ok)
    {
        int i, ok = 1;

        for(i = 0; i < 100; i++)
        {
            if(net_egress_lock(i & 1) != 0)
            {
                ok = 0;
                break;
            }
            net_egress_unlock();
        }
        pass &= check("lock/unlock 100 times", ok);
    }
    pass &= check("default is e0 after the loop", netdev_default == eth);

    system_cfg.netdev_default = saved;
    rt_kprintf("egress_test: %s\n", pass ? "ALL PASS" : "FAILED");
    return 0;
}
MSH_CMD_EXPORT(egress_test, network egress test);

#endif /* ENABLE_SELF_TEST */
