
#ifndef _SYS_TICK_H_
#define _SYS_TICK_H_

#include <stdint.h>

/*
 * 开机后的毫秒计数，不会失败，不受校时影响。
 * 32 位计数约 49 天回绕，只用于无符号相减求时间间隔：
 *     elapsed = sys_tick_ms() - start;
 * 换单片机时只需要重写 sys_tick.c 这一个函数。
 */
uint32_t sys_tick_ms(void);

#endif
