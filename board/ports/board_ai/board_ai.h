#ifndef _BOARD_AI_H_
#define _BOARD_AI_H_

#include <stdint.h>

/*
 * 板级模拟量输入。8 路输入经 CD4051 八选一后接 CS1237（24 位 ADC），
 * 选通地址 S0=PB9、S1=PE0、S2=PE1，RTD 通道选择 PA15 上电保持低电平。
 * 业务层（base/ai.c）只用这里的接口，不出现具体芯片。换板子或换 ADC 时只改本目录。
 *
 * 返回值统一：0 成功，BOARD_AI_ERR_* 见下。
 */
#define BOARD_AI_NUM            8
#define BOARD_AI_FULL_SCALE     8388607     /* 24 位有符号的满量程码值 */

#define BOARD_AI_OK             0
#define BOARD_AI_ERR_ARG        (-1)        /* 参数错误，包括通道越界 */
#define BOARD_AI_ERR_TIMEOUT    (-2)        /* ADC 没有等到转换完成，芯片没有应答或掉电了 */
#define BOARD_AI_ERR_INIT       (-3)        /* ADC 初始化失败：写配置超时、读回超时或读回的值不一致 */

/* 配置 ADC 并读回校验。芯片不在位或配置没写进去返回 BOARD_AI_ERR_INIT */
int board_ai_init(void);

/*
 * 选通第 ch 路，等输入稳定，读一次，code 返回带符号的补码值（-8388608 ~ 8388607）。
 * 稳定时间约 500 ms（板上实测：满量程到零的台阶要 300~400 ms 才稳定），由调用线程承担，
 * 所以只能在线程里调用，同一时刻只能有一个线程调用。
 */
int board_ai_sample(int ch, int32_t *code);

/* 读回当前选通的通道，用于自测 */
int board_ai_selected(void);

/* 只选通，不等待不读数，诊断用。通道越界返回 BOARD_AI_ERR_ARG，不改变选通 */
int board_ai_select(int ch);

/* 诊断：读 ADC 的配置寄存器。第一次就绪和初始化用了多少毫秒，没有则为 -1 */
int board_ai_reg_read(uint8_t *reg);
int board_ai_first_ready_ms(void);
int board_ai_init_ms(void);

/* 诊断：不经过选通和等待，直接读一次 ADC */
int board_ai_read_now(int32_t *code);

#endif
