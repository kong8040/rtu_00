#include <string.h>

#include <rtthread.h>
#include <sys/socket.h>
#include <sal_low_lvl.h>
#include <netdev.h>

#include "sys/sys_tick.h"
#include "sys/sys_time.h"
#include "config/config.h"
#include "config/config_tool.h"
#include "net/mqtt/mqtt_client.h"
#include "bll/tcp_server_bll.h"
#include "bll/serial_port_bll.h"
#include "bll/mb_master_bll.h"
#include "bll/mb_serial_master_bll.h"
#include "base/power.h"
#include "cellular.h"
#include "device_status.h"

#define ETH_NETDEV_NAME     "e0"
#define CELL_NETDEV_NAME    "ec800"

/* 把网卡地址写成点分十进制，没有地址时写 0.0.0.0 */
static void copy_ip(char *buf, uint16_t size, const ip_addr_t *addr)
{
    if(size == 0)
    {
        return;
    }
    if(addr->addr == 0)
    {
        strncpy(buf, "0.0.0.0", size - 1);
        buf[size - 1] = '\0';
        return;
    }
    netdev_ip4addr_ntoa_r((const ip4_addr_t *)addr, buf, size);
}

int device_status_fill(uint8_t *out, uint16_t size)
{
    tool_status_t *st = (tool_status_t *)out;
    struct netdev *eth, *cell;

    if(out == RT_NULL || size < sizeof(tool_status_t))
    {
        return -1;
    }
    memset(st, 0, sizeof(*st));

    eth = netdev_get_by_name(ETH_NETDEV_NAME);
    if(eth != RT_NULL)
    {
        if(eth->flags & NETDEV_FLAG_LINK_UP)
        {
            st->flags |= CFG_STATUS_ETH_LINK_UP;
        }
        copy_ip(st->eth_ip, sizeof(st->eth_ip), &eth->ip_addr);
        copy_ip(st->eth_mask, sizeof(st->eth_mask), &eth->netmask);
        copy_ip(st->eth_gw, sizeof(st->eth_gw), &eth->gw);
    }

    cell = netdev_get_by_name(CELL_NETDEV_NAME);
    if(cell != RT_NULL)
    {
        st->flags |= CFG_STATUS_CELL_PRESENT;
        if(cell->flags & NETDEV_FLAG_LINK_UP)
        {
            st->flags |= CFG_STATUS_CELL_LINK_UP;
        }
        copy_ip(st->cell_ip, sizeof(st->cell_ip), &cell->ip_addr);
    }

    if(mqtt_cfg.enable)
    {
        st->flags |= CFG_STATUS_MQTT_ENABLE;
    }
    if(mqtt_client_is_connected())
    {
        st->flags |= CFG_STATUS_MQTT_CONNECTED;
    }
    st->mqtt_port = (uint16_t)mqtt_cfg.port;
    strncpy(st->mqtt_server, mqtt_cfg.server, sizeof(st->mqtt_server) - 1);

    if(tcp_server_bll_running())
    {
        st->flags |= CFG_STATUS_TCP_SLAVE;
    }
    if(serial_port_bll_running())
    {
        st->flags |= CFG_STATUS_SERIAL_SLAVE;
    }
    if(mb_master_bll_connected())
    {
        st->flags |= CFG_STATUS_TCP_MASTER;
    }
    st->serial_master = mb_serial_master_bll_running() ? 1 : 0;

    st->uptime_sec = sys_tick_ms() / 1000;
    strncpy(st->version, version, sizeof(st->version) - 1);

    /* 设备本地时间：时间没设置过（DS1302/NTP 都没有）时保持全 0 */
    {
        struct tm t;
        if(sys_time_get(&t) == SYS_TIME_OK)
        {
            st->year = (uint16_t)(t.tm_year + 1900);
            st->month = (uint8_t)(t.tm_mon + 1);
            st->day = (uint8_t)t.tm_mday;
            st->hour = (uint8_t)t.tm_hour;
            st->minute = (uint8_t)t.tm_min;
            st->second = (uint8_t)t.tm_sec;
        }
    }

    /* 4G 模块信息读的是后台线程的缓存，不会阻塞 */
    {
        int csq = 99, reg = 0xFF;
        cellular_module_info(st->cell_model, sizeof(st->cell_model), &csq, &reg);
        st->cell_csq = (uint8_t)csq;
        st->cell_reg = (uint8_t)reg;
    }

    {
        int mv = power_vin_mv();
        st->vin_mv = (uint16_t)(mv > 0 ? mv : 0);
    }
    return 0;
}
