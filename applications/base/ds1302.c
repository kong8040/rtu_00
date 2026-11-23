
#include <stdio.h>
#include <time.h>
#include <drv_gpio.h>
#include <rthw.h>

#include "sys/log.h"
#include "ds1302.h"

#define DS1302_CE   GET_PIN(A, 4)
#define DS1302_CLK  GET_PIN(A, 5)
#define DS1302_DATA  GET_PIN(A, 6)

#define DS1302_SEC_ADR 0x80
#define DS1302_MIN_ADR 0x82
#define DS1302_HOUR_ADR 0x84
#define DS1302_DAY_ADR 0x86
#define DS1302_MON_ADR 0x88
#define DS1302_WEEK_ADR 0x8A
#define DS1302_YEAR_ADR 0x8C
#define DS1302_WP_ADR 0x8E
#define DS1302_BAT_ADR 0x90

static void delay_us(int arg)
{
	rt_hw_us_delay(arg);
}
static int dec_to_bcd(int dec)
{
    return ((dec / 10) << 4 | (dec % 10));
}
static int bcd_to_dec(int bcd)
{
    return ((bcd & 0xF0) >> 4) * 10 + (bcd & 0x0F);
}
static void ds1302_ce_h()
{
    rt_pin_write(DS1302_CE, PIN_HIGH);
}
static void ds1302_ce_l()
{
    rt_pin_write(DS1302_CE, PIN_LOW);
}
static void ds1302_clk_h()
{
    rt_pin_write(DS1302_CLK, PIN_HIGH);
}
static void ds1302_clk_l()
{
    rt_pin_write(DS1302_CLK, PIN_LOW);
}
static void ds1302_sda_out()
{
    rt_pin_mode(DS1302_DATA, PIN_MODE_OUTPUT);
}
static void ds1302_sda_in()
{
    rt_pin_mode(DS1302_DATA, PIN_MODE_INPUT);
}
static void ds1302_sda_h()
{
    rt_pin_write(DS1302_DATA, PIN_HIGH);
}
static void ds1302_sda_l()
{
    rt_pin_write(DS1302_DATA, PIN_LOW);
}
static uint8_t ds1302_sda_pin()
{
	return rt_pin_read(DS1302_DATA);
}
static uint8_t ds1302_read_byte()
{
	uint8_t dat = 0;
	ds1302_sda_in();
	for(uint8_t i = 0; i < 8; i++)
	{
		dat >>= 1;
		if(ds1302_sda_pin())
			dat |= 0x80;
		delay_us(2);
		ds1302_clk_h();
		delay_us(2);
		ds1302_clk_l();
	}
	return dat;
}
static void ds1302_write_byte(uint8_t dat)
{
	ds1302_sda_out();
	for(uint8_t i = 0; i < 8; i++)
	{
		if(dat & 0x01)
			ds1302_sda_h();
		else
			ds1302_sda_l();
		
		dat >>= 1;
		delay_us(2);
		ds1302_clk_h();
		delay_us(2);
		ds1302_clk_l();
	}
}
static uint8_t ds1302_read(uint8_t addr)
{
	uint8_t dat = 0;
	ds1302_ce_l();
	ds1302_clk_l();
	
	ds1302_ce_h();
	delay_us(2);
	ds1302_write_byte(addr + 1);
	dat = ds1302_read_byte();
	ds1302_ce_l();
	
	return dat;
}
static void ds1302_write(uint8_t addr, uint8_t dat)
{
	ds1302_ce_l();
	ds1302_clk_l();
	
	ds1302_ce_h();
	delay_us(2);
	ds1302_write_byte(addr);
	ds1302_write_byte(dat);
	ds1302_ce_l();
}
static void ds1302_reset_protect()
{
	ds1302_write(DS1302_WP_ADR, 0x00);
}
static void ds1302_set_protect()
{
	ds1302_write(DS1302_WP_ADR, 0x80);
}
static void ds1302_not_bat()
{
	ds1302_reset_protect();
	ds1302_write(DS1302_BAT_ADR, 0x0);
	ds1302_set_protect();
}

void ds1302_set_time(uint8_t hour, uint8_t min, uint8_t sec)
{
	LOG(INFO, "ds1302 set time : %02d:%02d:%02d\n", hour, min, sec);
	ds1302_reset_protect();
	ds1302_write(DS1302_HOUR_ADR, dec_to_bcd(hour));
	ds1302_write(DS1302_MIN_ADR, dec_to_bcd(min));
	ds1302_write(DS1302_SEC_ADR, dec_to_bcd(sec));
	ds1302_set_protect();
}
void ds1302_set_date(uint16_t year, uint8_t mon, uint8_t day, uint8_t week)
{
	ds1302_reset_protect();
	ds1302_write(DS1302_YEAR_ADR, dec_to_bcd(year));
	ds1302_write(DS1302_MON_ADR, dec_to_bcd(mon));
	ds1302_write(DS1302_DAY_ADR, dec_to_bcd(day));
	ds1302_write(DS1302_WEEK_ADR, dec_to_bcd(week));
	ds1302_set_protect();
}
struct tm ds1302_get_time()
{
	struct tm t;
	uint8_t dat = ds1302_read(DS1302_HOUR_ADR);
	if(dat & 0x80)
	{
		dat -= 0x80;
	}
	t.tm_hour = bcd_to_dec(dat);
	t.tm_min = bcd_to_dec(ds1302_read(DS1302_MIN_ADR));
	dat = ds1302_read(DS1302_SEC_ADR);
	if(dat & 0x80)
		dat -= 0x80;
	t.tm_sec = bcd_to_dec(dat);
	
	return t;
}
struct tm ds1302_get_date()
{
	struct tm t;
	t.tm_year = bcd_to_dec(ds1302_read(DS1302_YEAR_ADR)) + 2000;
	t.tm_mon = bcd_to_dec(ds1302_read(DS1302_MON_ADR));
	t.tm_mday = bcd_to_dec(ds1302_read(DS1302_DAY_ADR));
	t.tm_wday = bcd_to_dec(ds1302_read(DS1302_WEEK_ADR));
	return t;
}
void init_ds1302()
{
    rt_pin_mode(DS1302_CE, PIN_MODE_OUTPUT);
    rt_pin_mode(DS1302_CLK, PIN_MODE_OUTPUT);
	ds1302_not_bat();
}
void test_ds1302()
{
	init_ds1302();
	
//	ds1302_set_date(25, 6, 4, 1);
//	ds1302_set_time(21, 5, 6);
	struct tm t = ds1302_get_date();
	printf("%d - %d - %d - %d ", t.tm_year, t.tm_mon, t.tm_mday, t.tm_wday);
	t = ds1302_get_time();
	printf("%d : %d : %d\n", t.tm_hour, t.tm_min, t.tm_sec);
}