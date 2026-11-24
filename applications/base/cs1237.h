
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

uint8_t cs1237_read_reg();
int cs1237_write_reg(uint8_t arg);
int c1237_read_adc();
void cs1237_init(uint8_t refout, uint8_t pga, uint8_t ch, uint8_t speed);

#endif