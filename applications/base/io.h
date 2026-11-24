
#ifndef _IO_H_
#define _IO_H_

#include <stdint.h>

enum
{
    DI_TYPE = 0,
    DO_TYPE,
    AI_TYPE
};
enum
{
    GPIO_LOW = 0,
    GPIO_HIGH,
    GPIO_FLIP
};

/*
 * 数字量输入输出和脉冲计数。通道数取 option 里配置的数量和板子硬件数量的较小值，
 * 超出的通道一律返回错误，不会碰到别的引脚。
 * 配置（option、di_cfg、do_cfg）只在 init_io 时读取，修改后重启生效。
 */

/* 创建工作任务、恢复 DO 状态。返回 0 成功，负数失败 */
int init_io(void);

/* DI 返回 1 表示输入有效（光耦导通）；DO 返回当前输出。通道越界或类型不对返回负数 */
int read_digital(uint8_t type, uint8_t ch);

/* state 为 GPIO_LOW、GPIO_HIGH 或 GPIO_FLIP。通道越界返回 -1 */
int write_digital(uint8_t ch, int state);

/* 条件动作和云端下发用，与 write_digital 相同，另外点亮条件动作指示灯 */
void digital_action(uint8_t ch, uint8_t arg);

/* DI 的脉冲计数，只有 di_cfg.pulse_mode 打开时才计数。通道越界返回 -1 */
int read_pulse(uint8_t ch, uint32_t *pulse);

/* 实际可用的通道数 */
int io_di_count(void);
int io_do_count(void);

#endif
