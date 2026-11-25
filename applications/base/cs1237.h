
#ifndef _CS1237_H_
#define _CS1237_H_

#include <stdint.h>

typedef enum
{
	REF_OUT_ON = 0,
	REF_OUT_OFF = 1
}cs123_ref;
typedef enum
{
	ADC_CH = 0,
	TEMP_CH = 2,
	INTER_SHORT = 3	
}cs1237_ch;
typedef enum
{
	PGA_1 = 0,
	PGA_2 = 1, 
	PGA_64 = 2,
	PGA_128 = 3
}cs1237_pga;
typedef enum
{
	SP_10HZ = 0,
	SP_40HZ = 1,
	SP_640HZ = 2,
	SP_1280HZ = 3
}cs1237_speed;

/*
 * 返回值统一：0 成功，-1 等不到数据就绪（超过 200 ms，芯片没有应答或掉电了），-2 参数错误。
 * 需要在线程里调用：等待时会让出 CPU。
 * 读写寄存器和读数据都是同一组两根线上的位操作，调用者要保证同一时刻只有一个线程在访问。
 */
int cs1237_read_reg(uint8_t *reg);
int cs1237_write_reg(uint8_t arg);

/* code 是符号扩展后的 24 位补码，范围 -8388608 ~ 8388607 */
int cs1237_read_adc(int32_t *code);

/* 写配置并读回比较。返回 0 成功，-1 写失败，-2 读回失败，-3 读回的值与写入的不一致 */
int cs1237_init(uint8_t refout, uint8_t pga, uint8_t ch, uint8_t speed);

/* 诊断：开机后第一次等到数据就绪用了多少毫秒，还没有等到过返回 -1 */
int cs1237_first_ready_ms(void);

/* 诊断：cs1237_init 整个过程用了多少毫秒，还没有调用过返回 -1 */
int cs1237_init_ms(void);

#endif