#ifndef _MB_SERIAL_MASTER_BLL_H_
#define _MB_SERIAL_MASTER_BLL_H_

/*
 * 串口 Modbus RTU 主站业务线程：mb_serial_cfg[].mode 为 MASTER_MODE 的业务口，
 * 按各自的寄存器表轮询从站，结果写入数据池；同时接管云端下行里不是 DO 的键，
 * 按 tag 找到串口主站点位后写入从站。一个任务轮流处理所有主站口。
 * 配置只在开机时读取，修改后重启生效。要在 init_serial_port_bll 之后调用（端口已经打开）。
 * 返回：0 成功或者没有主站口、没有可用点位，负数失败
 */
int init_mb_serial_master_bll(void);

/* 主站任务是否已启动（设备状态页用） */
int mb_serial_master_bll_running(void);

#endif
