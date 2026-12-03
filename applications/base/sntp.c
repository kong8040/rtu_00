#include <stddef.h>

#include "sntp.h"

#define NTP_TO_UNIX     2208988800ULL       /* 1900-01-01 到 1970-01-01 的秒数 */
#define NTP_ERA1_BASE   2085978496ULL       /* 2^32 - 2208988800：时间戳回绕后（2036 年起）的偏移 */

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t get_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

void sntp_build_request(uint8_t *buf, uint32_t cookie_hi, uint32_t cookie_lo)
{
    int i;

    if(buf == NULL)
    {
        return;
    }
    for(i = 0; i < SNTP_PACKET_SIZE; i++)
    {
        buf[i] = 0;
    }
    buf[0] = (uint8_t)((0 << 6) | (4 << 3) | 3);    /* LI 0，版本 4，客户端模式 */
    put_be32(&buf[40], cookie_hi);
    put_be32(&buf[44], cookie_lo);
}

int sntp_parse_response(const uint8_t *buf, int len, uint32_t cookie_hi, uint32_t cookie_lo,
                        int64_t *unix_sec)
{
    uint32_t secs, frac;
    int64_t t;
    int li, vn, mode, stratum;

    if(buf == NULL || unix_sec == NULL)
    {
        return SNTP_ERR_ARG;
    }
    if(len < SNTP_PACKET_SIZE)
    {
        return SNTP_ERR_LEN;
    }
    li = buf[0] >> 6;
    vn = (buf[0] >> 3) & 7;
    mode = buf[0] & 7;
    stratum = buf[1];
    if(mode != 4 || (vn != 3 && vn != 4))
    {
        return SNTP_ERR_MODE;
    }
    if(li == 3 || stratum == 0 || stratum > 15)
    {
        return SNTP_ERR_SERVER;
    }
    /* 应答里的「原始时间戳」是服务器回显的请求发送时间戳 */
    if(get_be32(&buf[24]) != cookie_hi || get_be32(&buf[28]) != cookie_lo)
    {
        return SNTP_ERR_COOKIE;
    }
    secs = get_be32(&buf[40]);
    frac = get_be32(&buf[44]);
    if(secs == 0)
    {
        return SNTP_ERR_TIME;
    }
    if(secs >= NTP_TO_UNIX)
    {
        t = (int64_t)((uint64_t)secs - NTP_TO_UNIX);
    }
    else
    {
        t = (int64_t)((uint64_t)secs + NTP_ERA1_BASE);
    }
    if(frac >= 0x80000000UL)
    {
        t += 1;
    }
    if(t < SNTP_UNIX_MIN || t >= SNTP_UNIX_MAX)
    {
        return SNTP_ERR_TIME;
    }
    *unix_sec = t;
    return SNTP_OK;
}

int sntp_unix_to_tm(int64_t unix_sec, int tz_offset_sec, struct tm *out)
{
    int64_t t, days, rem, z, era, doe, yoe, y, doy, mp;
    int m, d;

    if(out == NULL || unix_sec < 0)
    {
        return -1;
    }
    t = unix_sec + tz_offset_sec;
    if(t < 0)
    {
        return -1;
    }
    days = t / 86400;
    rem = t % 86400;

    /* 天数换算成公历日期（Howard Hinnant 的 civil_from_days） */
    z = days + 719468;
    era = z / 146097;
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1);
    m = (int)(mp < 10 ? mp + 3 : mp - 9);
    if(m <= 2)
    {
        y += 1;
    }

    out->tm_year = (int)(y - 1900);
    out->tm_mon = m - 1;
    out->tm_mday = d;
    out->tm_hour = (int)(rem / 3600);
    out->tm_min = (int)((rem % 3600) / 60);
    out->tm_sec = (int)(rem % 60);
    out->tm_wday = (int)((days + 4) % 7);       /* 1970-01-01 是星期四 */
    {
        static const int cum[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
        int leap = ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0);

        out->tm_yday = cum[m - 1] + d - 1 + ((leap && m > 2) ? 1 : 0);
    }
    out->tm_isdst = 0;
    return 0;
}

int64_t sntp_tm_to_unix(int year, int mon, int day, int hour, int min, int sec)
{
    static const int mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int64_t y, era, yoe, doy, doe, days;
    int leap, md;

    if(year < 1970 || year > 2099 || mon < 1 || mon > 12 || day < 1 || hour < 0 || hour > 23 ||
       min < 0 || min > 59 || sec < 0 || sec > 59)
    {
        return -1;
    }
    leap = ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0);
    md = mdays[mon - 1] + ((leap && mon == 2) ? 1 : 0);
    if(day > md)
    {
        return -1;
    }

    /* 公历日期换算成天数（Howard Hinnant 的 days_from_civil） */
    y = year - (mon <= 2 ? 1 : 0);
    era = y / 400;
    yoe = y - era * 400;
    doy = (153 * (mon + (mon > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    days = era * 146097 + doe - 719468;
    return days * 86400 + hour * 3600 + min * 60 + sec;
}
