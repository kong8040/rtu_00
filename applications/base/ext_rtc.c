
#include "ds1302.h"
#include "ext_rtc.h"

int ext_rtc_init(void)
{
    return ds1302_init();
}

int ext_rtc_get(struct tm *t)
{
    return ds1302_get(t);
}

int ext_rtc_set(const struct tm *t)
{
    return ds1302_set(t);
}
