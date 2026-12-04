
#ifndef _MB_MASTER_BLL_H_
#define _MB_MASTER_BLL_H_

/*
 * Modbus TCP 主站业务线程：连接 mb_tcp_cfg 里配置的从站，按寄存器表轮询，结果写入数据池；
 * 同时接管云端下行里不是 DO 的键，按 tag 找到点位后写入从站。
 * 配置只在开机时读取，修改后重启生效。
 * 返回：0 成功或者没有启用（enable 为 false、没有可用点位），负数失败
 */
int init_mb_master_bll(void);

/* 主站当前是否已连上从站（设备状态页用） */
int mb_master_bll_connected(void);

#endif
