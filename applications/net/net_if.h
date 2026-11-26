
#ifndef _NET_IF_H_
#define _NET_IF_H_

/*
 * 以太网口 e0 的地址管理。
 *
 * net_if_init 把配置里的网络参数（network_cfg）应用到 e0：
 *   auto_ip 为 AUTO_IP：打开 DHCP
 *   否则关闭 DHCP，设静态 IP、子网掩码、网关、DNS
 * 配置只在开机时读取，修改后重启生效。
 * 本文件用到 RT-Thread 的 netdev 接口，网络栈相关的 RT-Thread 调用都收在 net 目录里。
 */

/* 返回 0 成功；找不到 e0 或配置里的地址串不合法返回负数（此时 e0 保持原状） */
int net_if_init(void);

/* 把 e0 当前的 IP 写成点分十进制字符串。没有地址（还没拿到 DHCP、网线没插）时写空串。
 * 返回 0 成功，负数表示找不到 e0 或缓冲太小 */
int net_if_get_ip(char *buf, int size);

#endif
