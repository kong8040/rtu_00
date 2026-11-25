
#include <string.h>
#include <drv_gpio.h>
#include <rthw.h>

#include "ds1302.h"

#define DS1302_CE   GET_PIN(A, 4)
#define DS1302_CLK  GET_PIN(A, 5)
#define DS1302_DATA GET_PIN(A, 6)

#define DS1302_WP_ADR       0x8E
#define DS1302_BAT_ADR      0x90
#define DS1302_BURST_WRITE  0xBE    /* 突发写：秒、分、时、日、月、星期、年、写保护 共 8 字节 */
#define DS1302_BURST_READ   0xBF
#define DS1302_BURST_LEN    8

static void delay_us(int arg)
{
    rt_hw_us_delay(arg);
}
static uint8_t dec_to_bcd(int dec)
{
    return (uint8_t)(((dec / 10) << 4) | (dec % 10));
}
static int bcd_valid(uint8_t bcd)
{
    return (bcd & 0x0F) <= 9 && (bcd >> 4) <= 9;
}
static int bcd_to_dec(uint8_t bcd)
{
    return (bcd >> 4) * 10 + (bcd & 0x0F);
}

static void ds1302_ce_h(void)  { rt_pin_write(DS1302_CE, PIN_HIGH); }
static void ds1302_ce_l(void)  { rt_pin_write(DS1302_CE, PIN_LOW); }
static void ds1302_clk_h(void) { rt_pin_write(DS1302_CLK, PIN_HIGH); }
static void ds1302_clk_l(void) { rt_pin_write(DS1302_CLK, PIN_LOW); }
static void ds1302_sda_out(void) { rt_pin_mode(DS1302_DATA, PIN_MODE_OUTPUT); }
static void ds1302_sda_in(void)  { rt_pin_mode(DS1302_DATA, PIN_MODE_INPUT); }
static void ds1302_sda_h(void) { rt_pin_write(DS1302_DATA, PIN_HIGH); }
static void ds1302_sda_l(void) { rt_pin_write(DS1302_DATA, PIN_LOW); }
static uint8_t ds1302_sda_pin(void) { return (uint8_t)rt_pin_read(DS1302_DATA); }

static uint8_t ds1302_read_byte(void)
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

/* 单字节写，只用于写保护和充电寄存器 */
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
static void burst_read(uint8_t *buf)
{
    ds1302_ce_l();
    ds1302_clk_l();
    ds1302_ce_h();
    delay_us(2);
    ds1302_write_byte(DS1302_BURST_READ);
    for(int i = 0; i < DS1302_BURST_LEN; i++)
        buf[i] = ds1302_read_byte();
    ds1302_ce_l();
}
static void burst_write(const uint8_t *buf)
{
    ds1302_ce_l();
    ds1302_clk_l();
    ds1302_ce_h();
    delay_us(2);
    ds1302_write_byte(DS1302_BURST_WRITE);
    for(int i = 0; i < DS1302_BURST_LEN; i++)
        ds1302_write_byte(buf[i]);
    ds1302_ce_l();
}

/* 星期，0 为周日，year 为完整年份 */
static int calc_wday(int year, int mon, int day)
{
    static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};

    if(mon < 3)
        year--;
    return (year + year / 4 - year / 100 + year / 400 + t[mon - 1] + day) % 7;
}
static int is_leap(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}
static int days_in_month(int year, int mon)
{
    static const int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if(mon == 2 && is_leap(year))
        return 29;
    return d[mon - 1];
}
static int calc_yday(int year, int mon, int day)
{
    int yday = day - 1;

    for(int m = 1; m < mon; m++)
        yday += days_in_month(year, m);
    return yday;
}

void ds1302_read_raw(uint8_t *buf)
{
    if(buf != NULL)
        burst_read(buf);
}

int ds1302_init(void)
{
    rt_pin_mode(DS1302_CE, PIN_MODE_OUTPUT);
    rt_pin_mode(DS1302_CLK, PIN_MODE_OUTPUT);
    ds1302_ce_l();
    ds1302_clk_l();

    /* 关闭涓流充电，备用电池是否可充由硬件决定，不在软件里打开 */
    ds1302_write(DS1302_WP_ADR, 0x00);
    ds1302_write(DS1302_BAT_ADR, 0x00);
    ds1302_write(DS1302_WP_ADR, 0x80);
    return DS1302_OK;
}

int ds1302_get(struct tm *t)
{
    uint8_t b[DS1302_BURST_LEN];
    int sec, min, hour, mday, mon, year;

    if(t == NULL)
        return DS1302_ERR_ARG;
    memset(t, 0, sizeof(struct tm));

    burst_read(b);

    /* 秒寄存器 bit7 是时钟停止位，此时时间不可信 */
    if(b[0] & 0x80)
        return DS1302_ERR_HALTED;

    /* 小时寄存器 bit7 为 1 表示 12 小时制，bit5 为 PM，其余为 BCD */
    if(b[2] & 0x80)
    {
        uint8_t h = b[2] & 0x1F;
        if(!bcd_valid(h))
            return DS1302_ERR_INVALID;
        hour = bcd_to_dec(h);
        if(hour < 1 || hour > 12)
            return DS1302_ERR_INVALID;
        if(hour == 12)
            hour = 0;
        if(b[2] & 0x20)
            hour += 12;
    }
    else
    {
        uint8_t h = b[2] & 0x3F;
        if(!bcd_valid(h))
            return DS1302_ERR_INVALID;
        hour = bcd_to_dec(h);
    }

    if(!bcd_valid(b[0]) || !bcd_valid(b[1]) || !bcd_valid(b[3]) ||
       !bcd_valid(b[4]) || !bcd_valid(b[6]))
        return DS1302_ERR_INVALID;

    sec = bcd_to_dec(b[0]);
    min = bcd_to_dec(b[1]);
    mday = bcd_to_dec(b[3]);
    mon = bcd_to_dec(b[4]);
    year = 2000 + bcd_to_dec(b[6]);

    if(sec > 59 || min > 59 || hour > 23 || mon < 1 || mon > 12 ||
       mday < 1 || mday > days_in_month(year, mon))
        return DS1302_ERR_INVALID;

    t->tm_sec = sec;
    t->tm_min = min;
    t->tm_hour = hour;
    t->tm_mday = mday;
    t->tm_mon = mon - 1;
    t->tm_year = year - 1900;
    t->tm_wday = calc_wday(year, mon, mday);
    t->tm_yday = calc_yday(year, mon, mday);
    t->tm_isdst = 0;
    return DS1302_OK;
}

int ds1302_set(const struct tm *t)
{
    uint8_t b[DS1302_BURST_LEN];
    int year, mon;

    if(t == NULL)
        return DS1302_ERR_ARG;
    year = t->tm_year + 1900;
    mon = t->tm_mon + 1;
    if(year < 2000 || year > 2099 || mon < 1 || mon > 12 ||
       t->tm_mday < 1 || t->tm_mday > days_in_month(year, mon) ||
       t->tm_hour < 0 || t->tm_hour > 23 || t->tm_min < 0 || t->tm_min > 59 ||
       t->tm_sec < 0 || t->tm_sec > 59)
        return DS1302_ERR_ARG;

    b[0] = dec_to_bcd(t->tm_sec);               /* bit7 为 0，同时启动时钟 */
    b[1] = dec_to_bcd(t->tm_min);
    b[2] = dec_to_bcd(t->tm_hour);              /* 24 小时制 */
    b[3] = dec_to_bcd(t->tm_mday);
    b[4] = dec_to_bcd(mon);
    b[5] = (uint8_t)(calc_wday(year, mon, t->tm_mday) + 1);   /* 芯片星期为 1~7 */
    b[6] = dec_to_bcd(year - 2000);
    b[7] = 0x00;                                /* 突发写的最后一字节是写保护，先保持解除 */

    ds1302_write(DS1302_WP_ADR, 0x00);
    burst_write(b);
    ds1302_write(DS1302_WP_ADR, 0x80);
    return DS1302_OK;
}
