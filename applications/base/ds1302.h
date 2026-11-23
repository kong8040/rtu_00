
#ifndef _DS1302_H_
#define _DS1302_H_

#include <stdint.h>
#include <time.h>

void ds1302_set_time(uint8_t hour, uint8_t min, uint8_t sec);
void ds1302_set_date(uint16_t year, uint8_t mon, uint8_t day, uint8_t week);
struct tm ds1302_get_time();
struct tm ds1302_get_date();
void init_ds1302();
void test_ds1302();
	
#endif
