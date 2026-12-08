
#ifndef _AI_H_
#define _AI_H_

#include <stdint.h>

/*
 * 模拟量输入：8 路经 74HC4051 轮流选通，由 CS1237 采样。
 * 通道数取 option.ai_num 和板子硬件数量的较小值，配置只在 init_ai 时读取，修改后重启生效。
 *
 * 当前硬件 JW02_1V1 只有电流型（第 15 页：R337 贴 0R、R338 不贴，没有分压网络）：
 *   电流型：mA，CS1237 的 REFI 由 REF3025 供 2.5 V，差分满量程 ±1.25 V；
 *          前端每路 56 Ω 0.10% 采样电阻，满量程码值对应 22.3214 mA（1.25 V / 56 Ω）
 *   电压型：本版不支持，ai_convert 返回 -1。配置结构和上位机的模式字段保留，
 *          以后焊上 110k + 14k 分压再实现
 * 校准斜率和偏移作用在换算后的 mA 上（斜率为 0 时只加偏移）。
 */

/* 码值换算成工程值。code 是 CS1237 符号扩展后的 24 位补码，mode 目前只接受 CURRENT_TYPE。
 * 返回 0 成功；mode 是电压型或其它值返回 -1（value 不变）。负值按旧代码处理成 0 */
int ai_convert(int32_t code, int mode, float *value);

/* 启动采集任务。返回 0 成功（没有配置 AI 通道也返回 0）；负数失败，此时不启动任务。
 * ai_cfg.mode 不是电流型时直接返回 -1（本版硬件没有电压型前端） */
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
