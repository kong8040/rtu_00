#include <stddef.h>

#include <rtthread.h>
#include <sys/socket.h>
#include <sal_low_lvl.h>
#include <netdev.h>

#include "sys/log.h"
#include "sys/mutex.h"
#include "config/config.h"
#include "net_egress.h"

#define ETH_NAME        "e0"
#define CELLULAR_NAME   "ec800"

static struct netdev *eth_dev;
static int inited;

/* 网卡是否可用：存在、已 up、链路 up、IP 不为 0 */
static int usable(struct netdev *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    if(!netdev_is_up(dev) || !netdev_is_link_up(dev))
    {
        return 0;
    }
    return ((ip4_addr_t *)&dev->ip_addr)->addr != 0;
}

/* 按配置选出口，没有可用的返回 NULL。4G 网卡是开机后才注册的，所以每次都重新查 */
static struct netdev *pick(void)
{
    struct netdev *eth = netdev_get_by_name(ETH_NAME);
    struct netdev *cell = netdev_get_by_name(CELLULAR_NAME);

    switch(system_cfg.netdev_default)
    {
    case CELLULAR_CH:
        return usable(cell) ? cell : NULL;
    case ETH_CH:
        return usable(eth) ? eth : NULL;
    case AUTO_ETH_FIRST:
        if(usable(eth))
        {
            return eth;
        }
        return usable(cell) ? cell : NULL;
    case AUTO_CELLULAR_FIRST:
    default:
        if(usable(cell))
        {
            return cell;
        }
        return usable(eth) ? eth : NULL;
    }
}

int net_egress_init(void)
{
    int ret;

    eth_dev = netdev_get_by_name(ETH_NAME);
    if(eth_dev == NULL)
    {
        LOG(ERR, "netdev %s not found\n", ETH_NAME);
        return -1;
    }
    ret = init_mutex(NET_EGRESS_MUTEX);
    if(ret != 0)
    {
        LOG(ERR, "create egress mutex failed (%d)\n", ret);
        return -2;
    }
    netdev_set_default(eth_dev);
    inited = 1;
    return 0;
}

int net_egress_lock(int uplink)
{
    struct netdev *dev;

    if(!inited)
    {
        return -1;
    }
    if(take_mutex(NET_EGRESS_MUTEX) != 0)
    {
        return -2;
    }
    if(uplink)
    {
        dev = pick();
        if(dev == NULL)
        {
            release_mutex(NET_EGRESS_MUTEX);
            return -3;
        }
        netdev_set_default(dev);
    }
    return 0;
}

void net_egress_unlock(void)
{
    if(!inited)
    {
        return;
    }
    netdev_set_default(eth_dev);
    release_mutex(NET_EGRESS_MUTEX);
}

const char *net_egress_pick_name(void)
{
    struct netdev *dev = pick();

    return dev != NULL ? dev->name : NULL;
}

int net_egress_pick_is_cellular(void)
{
    struct netdev *dev = pick();

    return dev != NULL && dev == netdev_get_by_name(CELLULAR_NAME);
}
