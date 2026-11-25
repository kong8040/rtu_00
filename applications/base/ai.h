
#ifndef _AI_H_
#define _AI_H_

#include <stdint.h>

/*
 * 模拟量输入：8 路经 CD4051 轮流选通，由 CS1237 采样。
 * 通道数取 option.ai_num 和板子硬件数量的较小值，配置只在 init_ai 时读取，修改后重启生效。
 *
 * 换算按 ai_cfg.mode：
 *   电流型：mA，满量程码值对应 40.16 mA（10 V / 249 Ω）
 *   电压型：V，满量程码值对应 10 V
 * 校准斜率和偏移作用在换算后的 mA 或 V 上（斜率为 0 时只加偏移）。
 */

/* 码值换算成工程值。code 是 CS1237 符号扩展后的 24 位补码，mode 取 CURRENT_TYPE 或 VOLTAGE_TYPE。
 * 返回 0 成功；mode 不认识返回 -1。负值按旧代码处理成 0 */
int ai_convert(int32_t code, int mode, float *value);

/* 启动采集任务。返回 0 成功（没有配置 AI 通道也返回 0）；负数失败，此时不启动任务 */
int init_ai(void);

/* 读一路的值（已校准）。通道越界返回 -1，这一路最近一次采样失败或还没有采过返回 -3 */
int read_analog(uint8_t ch, float *value);

/* 调试用：最近一次的带符号码值。通道越界返回 -1，这一路没有有效采样返回 -3 */
int ai_raw_code(uint8_t ch, int32_t *code);

int ai_count(void);

/* 诊断用：暂停或恢复采集任务，暂停时任务不再改动通道选通。on 为 1 时等任务停稳再返回，
 * 超时返回 -1（任务没有运行时直接返回 0） */
int ai_hold(int on);

#endif
