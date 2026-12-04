
#ifndef _TCP_SERVER_BLL_H_
#define _TCP_SERVER_BLL_H_

/*
 * Modbus TCP 从站：监听 tcp_slave_cfg.port，按 MBAP 长度字段分帧，请求交给 Modbus 从站处理。
 * 要在 init_io、init_ai 之后调用（数据源要用到硬件通道数）。端口配置修改后重启生效。
 * 返回 0 成功，负数失败。
 */
int init_tcp_server_bll(void);

/* 从站是否已启动（设备状态页用） */
int tcp_server_bll_running(void);

#endif
