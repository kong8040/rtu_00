
#ifndef _UDP_BLL_H_
#define _UDP_BLL_H_

/*
 * 上位机的 UDP 配置通道：监听 TOOL_LISTEN_PORT，每收到一帧交给 handle_config_tool，
 * 把应答发回发送方。收到 RESTART 或 RESTORE_DEFAULT 并且执行成功后，发完应答再复位。
 * 返回 0 成功，负数失败（任务没有启动）。
 */
int init_udp_bll(void);

#endif
