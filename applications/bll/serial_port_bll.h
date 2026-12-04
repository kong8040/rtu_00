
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

/*
 * 运行时把 UART1 在「调试控制台」和「上位机配置口」之间切换（短按按键调用）。
 * on 为 1 时打开配置口并摘掉控制台（之后日志、shell 都没有输出），为 0 时反过来。
 * 打开失败会回退到控制台并返回负数。切换会等串口任务处理完当前一帧，最长几秒。
 * 返回 0 成功（重复设置同一个状态也算成功），负数失败。
 */
int serial_port_bll_config_mode(int on);

/* 当前是不是配置口模式：1 配置口，0 控制台 */
int serial_port_bll_config_mode_get(void);

/* 串口业务任务是否已创建（设备状态页用） */
int serial_port_bll_running(void);

#endif
