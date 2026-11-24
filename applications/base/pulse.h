
#ifndef _PULSE_H_
#define _PULSE_H_

#include <stdint.h>

/*
 * 采样去抖的脉冲计数，纯逻辑，不依赖任何系统接口。
 * 由调用者周期性（约 1ms）传入引脚电平和当前毫秒时间：
 * 电平变化后必须保持 debounce_ms 不变才算一次有效跳变，更短的毛刺被忽略。
 * 有效跳变的结果电平等于 count_level 时计一次数。
 * 时间用无符号相减，32 位毫秒计数回绕不影响结果。
 */
typedef struct
{
    uint8_t stable;     /* 已确认的电平 */
    uint8_t cand;       /* 正在等待确认的新电平 */
    uint32_t t0;        /* 新电平第一次出现的时刻 */
    uint32_t count;
} pulse_t;

void pulse_init(pulse_t *p, int level);

/* 返回 1 表示这一次采样确认了一个需要计数的跳变 */
int pulse_step(pulse_t *p, int level, uint32_t now_ms, uint32_t debounce_ms, int count_level);

#endif
