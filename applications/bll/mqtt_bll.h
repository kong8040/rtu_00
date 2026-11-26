
#ifndef _MQTT_BLL_H_
#define _MQTT_BLL_H_

/*
 * MQTT 上云业务线程：连接、断线重连、周期上传或变化上传、处理云端下发。
 * 配置只在开机时读取，修改后重启生效。
 * 返回：0 成功或者没有启用（配置里 enable 为 false），负数失败（配置不合法或建任务失败）
 */
int init_mqtt_bll(void);

#endif
