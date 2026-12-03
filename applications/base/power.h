#ifndef _POWER_H_
#define _POWER_H_

#include <stdint.h>

/*
 * 外部供电电压状态：判断掉电和恢复。只做检测和日志，不触发别的动作。
 *
 * 判定：VIN < POWER_OUTAGE_MV 为掉电，VIN >= POWER_RESTORE_MV 为恢复，
 * 两者之间保持上一状态（回差）；连续 POWER_DEBOUNCE 次采样一致才切换。
 * 采样由空闲任务每圈调用 power_poll（约 250ms 一次）。
 * 电源轨在掉电后很快塌掉，这里的响应速度不足以在掉电后再做 Flash 操作。
 */
#define POWER_OUTAGE_MV     7000
#define POWER_RESTORE_MV    9000
#define POWER_DEBOUNCE      2

typedef struct
{
    int outage;         /* 当前状态：1 掉电，0 正常 */
    int pending;        /* 连续多少次采样与当前状态相反 */
} power_state_t;

/* 纯逻辑：喂一次采样（毫伏），返回 1 表示这次状态发生了切换 */
int power_judge(power_state_t *st, int vin_mv);

/* 读一次 VIN 并更新状态，状态切换时打日志。读不到电压时不改变状态 */
void power_poll(void);

/* 最近一次读到的 VIN（毫伏），还没读到过返回 -1 */
int power_vin_mv(void);

/* 当前是否掉电 */
int power_is_outage(void);

#endif
