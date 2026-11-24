
#include <drv_gpio.h>

#include "cs1237.h"

static void delay_us(int arg)
{
	rt_hw_us_delay(arg);
}
static void cs1237_scl_h()
{
	rt_pin_write(GET_PIN(B, 3), PIN_HIGH);
}
static void cs1237_scl_l()
{
	rt_pin_write(GET_PIN(B, 3), PIN_LOW);
}
static void cs1237_scl_out()
{
	rt_pin_mode(GET_PIN(B, 3), PIN_MODE_OUTPUT);
}
static void cs1237_one_clk()
{
	cs1237_scl_h();
	delay_us(10);
	cs1237_scl_l();
	delay_us(10);
}


static void cs1237_sda_in()
{
	rt_pin_mode(GET_PIN(B, 4), PIN_MODE_INPUT);
}
static void cs1237_sda_out()
{
	rt_pin_mode(GET_PIN(B, 4), PIN_MODE_OUTPUT);
}
static void cs1237_sda_h()
{
	rt_pin_mode(GET_PIN(B, 4), PIN_MODE_OUTPUT);
	rt_pin_write(GET_PIN(B, 4), PIN_HIGH);
}
static void cs1237_sda_l()
{
	rt_pin_mode(GET_PIN(B, 4), PIN_MODE_OUTPUT);
	rt_pin_write(GET_PIN(B, 4), PIN_LOW);
}
static int cs1237_sda_state()
{
	return rt_pin_read(GET_PIN(B, 4));
}


uint8_t cs1237_read_reg()
{
	uint8_t i = 0;
	uint8_t temp = 0;
	
	cs1237_scl_l();
	delay_us(50);
	cs1237_sda_in();
	while(cs1237_sda_state())
	{
		delay_us(10);
		if(i++ > 20)
		{
			return 0;
		}
	}
	
	for(i = 0; i < 27; i++) // 1-26 clk
	{
		cs1237_one_clk();
	}
	
	cs1237_sda_h(); // 27 clk
	cs1237_one_clk(); // 28 clk
	cs1237_one_clk(); // 29 clk
	
	temp = 0xAC; // read cmd 0x56 left shift 1
	for(i = 0; i < 7; i++) //30-36 clk
	{
		if(temp & 0x80)
			cs1237_sda_h();
		else
			cs1237_sda_l();
		temp <<= 1;
		cs1237_one_clk();
	}
	
	cs1237_sda_in();
	cs1237_one_clk(); //37 clk
	
	for(i = 0; i < 8; i++) //38-45 clk
	{
		temp <<= 1;
		cs1237_one_clk();
		if(cs1237_sda_state())
			temp++;
	}
	
	cs1237_one_clk(); //46 clk
	
	return temp;
}
int cs1237_write_reg(uint8_t arg)
{
	uint8_t i = 0;
	uint8_t temp = 0;
	
	cs1237_scl_l();
	delay_us(50);
	cs1237_sda_in();
	
	while(cs1237_sda_state())
	{
		delay_us(10 * 1000);
		if(i++ > 200)
		{
			return -1;
		}
	}
	
	for(i = 0; i < 27; i++) // 1-26 clk
	{
		cs1237_one_clk();
	}
	
	cs1237_sda_h(); // 27 clk
	cs1237_one_clk(); // 28 clk
	cs1237_one_clk(); // 29 clk
	
	temp = 0xCA; // write cmd 0x65 left shift 1
	for(i = 0; i < 7; i++) //30-36 clk
	{
		if(temp & 0x80)
			cs1237_sda_h();
		else
			cs1237_sda_l();
		temp <<= 1;
		cs1237_one_clk();
	}
	
	cs1237_sda_out();
	cs1237_one_clk(); //37 clk
	
	for(i = 0; i < 8; i++) //38-45 clk
	{
		if(arg & 0x80)
			cs1237_sda_h();
		else 
			cs1237_sda_l();
		arg <<= 1;
		cs1237_one_clk();
	}
	
	cs1237_sda_in();
	cs1237_one_clk(); //46 clk
	
	return 0;
}
int c1237_read_adc()
{
	uint8_t i = 0;
	int rdata = 0;
	
	cs1237_scl_l();
	delay_us(50);
	cs1237_sda_in();
	while(cs1237_sda_state())
	{
		delay_us(1000);
		if(i++ > 110)
		{
			return -1;
		}
	}
	
	for (i = 0; i < 24; i++)
	{
		rdata <<= 1;
		cs1237_one_clk();
		if(cs1237_sda_state())
			rdata++;
	}
	cs1237_one_clk();
	cs1237_one_clk();
	cs1237_one_clk();
	return rdata;
}
void cs1237_init(uint8_t refout, uint8_t pga, uint8_t ch, uint8_t speed)
{
	cs1237_scl_out();
	uint8_t temp = 0;
	temp = ((refout & 0x01) << 6) | ((speed & 0x03) << 4) |
		((pga & 0x03) << 2) | (ch & 0x03);
	cs1237_write_reg(temp);
}
