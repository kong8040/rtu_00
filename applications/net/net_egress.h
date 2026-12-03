#ifndef _NET_EGRESS_H_
#define _NET_EGRESS_H_

/*
 * 网络出口：默认网卡固定为以太网 e0，只在创建上行连接（MQTT 等）的瞬间，
 * 在互斥锁保护下临时切到配置选定的出口，创建完 socket 立刻恢复成 e0。
 * socket 创建时会记住所属网卡，之后的 connect、收发不再看默认网卡。
 *
 * 出口取自 system_cfg.netdev_default：
 *   CELLULAR_CH         只用 4G（ec800）
 *   ETH_CH              只用 e0
 *   AUTO_CELLULAR_FIRST 4G 优先，4G 不可用时用 e0
 *   AUTO_ETH_FIRST      e0 优先，e0 不可用时用 4G
 * 网卡可用 = 存在、已 up、链路 up、IP 不为 0。
 * 只在每次建立连接时选一次：已建立的连接不会迁移，优先网卡恢复后也不主动切回。
 * 本文件用到 RT-Thread 的 netdev 接口，网络栈相关的 RT-Thread 调用都收在 net 目录里。
 */

/* 建锁，并把默认网卡固定为 e0。返回 0 成功，负数失败（找不到 e0 或建锁失败） */
int net_egress_init(void);

/*
 * 加锁，并在 uplink 为 1 时把默认网卡切到选出的出口。
 * 返回 0 成功，之后必须调用 net_egress_unlock；返回负数表示没有可用出口、
 * 没有初始化或加锁失败，此时没有加锁，不要调用 unlock。
 * uplink 为 0 只加锁，默认网卡本来就是 e0，本地 socket（Modbus、UDP 配置通道）用它，
 * 避免创建 socket 时正好撞上别的线程的切换窗口。
 */
int net_egress_lock(int uplink);

/* 恢复默认网卡为 e0 并解锁 */
void net_egress_unlock(void);

/* 当前配置下选出的出口名，没有可用出口返回 NULL。不加锁，诊断用 */
const char *net_egress_pick_name(void);

/* 当前配置下选出的出口是不是 4G（ec800）。没有可用出口或选出的是以太网返回 0 */
int net_egress_pick_is_cellular(void);

#endif
