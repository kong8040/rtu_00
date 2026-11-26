
#ifndef _SERIAL_PORT_BLL_H_
#define _SERIAL_PORT_BLL_H_

/*
 * 串口业务线程：
 *   业务口（从站模式）跑 Modbus RTU 从站，按 mb_serial_cfg[].slave.addr 过滤站号；
 *   上位机配置口（UART1）处理配置协议帧，RESTART、RESTORE_DEFAULT 执行成功后发完应答再复位。
 * 要在 init_io、init_ai 之后调用（Modbus 数据源要用硬件通道数）。
 * 主站、透传模式暂不处理。没有需要处理的端口时不创建任务。
 * 返回 0 成功，负数失败。
 */
int init_serial_port_bll(void);

#endif
