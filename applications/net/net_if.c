
#include <string.h>

#include <rtthread.h>
#include <sys/socket.h>
#include <sal_low_lvl.h>
#include <netdev.h>

#include "sys/log.h"
#include "config/config.h"
#include "net_if.h"

#define ETH_NETDEV_NAME     "e0"

/* 点分十进制转地址，不合法返回 -1。ip_addr_t 是 netdev 自带的地址类型（本配置不开 IPv6，等同 ip4_addr_t） */
static int parse_ip(const char *text, ip_addr_t *out)
{
    return netdev_ip4addr_aton(text, (ip4_addr_t *)out) == 0 ? -1 : 0;
}

int net_if_init(void)
{
    struct netdev *dev = netdev_get_by_name(ETH_NETDEV_NAME);
    ip_addr_t ip, mask, gw, dns;

    if(dev == RT_NULL)
    {
        LOG(ERR, "netdev %s not found\n", ETH_NETDEV_NAME);
        return -1;
    }
    if(network_cfg.auto_ip)
    {
        netdev_dhcp_enabled(dev, RT_TRUE);
        return 0;
    }

    /* 四项地址先全部解析，任何一项不合法都不改 e0，免得配成半截 */
    if(parse_ip(network_cfg.ip_addr, &ip) != 0 || parse_ip(network_cfg.subnet_mask, &mask) != 0 ||
       parse_ip(network_cfg.gateway, &gw) != 0 || parse_ip(network_cfg.dns, &dns) != 0)
    {
        LOG(ERR, "invalid static address in config (ip %s mask %s gw %s dns %s), e0 unchanged\n",
            network_cfg.ip_addr, network_cfg.subnet_mask, network_cfg.gateway, network_cfg.dns);
        return -2;
    }
    netdev_dhcp_enabled(dev, RT_FALSE);
    netdev_set_ipaddr(dev, &ip);
    netdev_set_netmask(dev, &mask);
    netdev_set_gw(dev, &gw);
    netdev_set_dns_server(dev, 0, &dns);
    return 0;
}

int net_if_get_ip(char *buf, int size)
{
    struct netdev *dev;

    if(buf == NULL || size < 16)
    {
        return -2;
    }
    buf[0] = '\0';
    dev = netdev_get_by_name(ETH_NETDEV_NAME);
    if(dev == RT_NULL)
    {
        return -1;
    }
    if(ip_addr_isany(&dev->ip_addr))
    {
        return 0;
    }
    netdev_ip4addr_ntoa_r((const ip4_addr_t *)&dev->ip_addr, buf, size);
    return 0;
}
