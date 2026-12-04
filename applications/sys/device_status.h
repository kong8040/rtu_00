#ifndef _DEVICE_STATUS_H_
#define _DEVICE_STATUS_H_

#include <stdint.h>

/*
 * 设备状态采集：把 4G、以太网、MQTT、Modbus 主从站的运行状态填进协议里的 tool_status_t。
 * 由 main 注册给 config_tool（config_tool 本身不碰网络和 RT-Thread）。
 * 返回 0 成功，负数失败。
 */
int device_status_fill(uint8_t *out, uint16_t size);

#endif
