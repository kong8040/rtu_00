#include <string.h>

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST

#include "sntp.h"

/* 板上测试命令：sntp_test。纯逻辑自测，不碰网络，不改变设备时间 */

#define COOKIE_HI   0x11223344UL
#define COOKIE_LO   0xAABBCCDDUL

static int check(const char *name, int ok)
{
    rt_kprintf("  %-56s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* 做一个合法的服务器应答：版本 4、服务器模式、层级 2，回显 cookie，发送时间戳为 unix_sec（UTC）加 frac */
static void make_rsp(uint8_t *b, int64_t unix_sec, uint32_t frac)
{
    memset(b, 0, SNTP_PACKET_SIZE);
    b[0] = (uint8_t)((0 << 6) | (4 << 3) | 4);
    b[1] = 2;
    put32(&b[24], COOKIE_HI);
    put32(&b[28], COOKIE_LO);
    put32(&b[40], (uint32_t)((uint64_t)unix_sec + 2208988800ULL));
    put32(&b[44], frac);
}

static int tm_is(const struct tm *t, int y, int mo, int d, int h, int mi, int s, int wday, int yday)
{
    return t->tm_year + 1900 == y && t->tm_mon + 1 == mo && t->tm_mday == d && t->tm_hour == h &&
           t->tm_min == mi && t->tm_sec == s && t->tm_wday == wday && t->tm_yday == yday;
}

static int sntp_test(int argc, char **argv)
{
    uint8_t b[SNTP_PACKET_SIZE];
    uint8_t req[SNTP_PACKET_SIZE];
    int64_t t = 0;
    struct tm tm;
    int pass = 1, i, zero;

    (void)argc;
    (void)argv;

    rt_kprintf("request:\n");
    sntp_build_request(req, COOKIE_HI, COOKIE_LO);
    zero = 1;
    for(i = 1; i < 40; i++)
    {
        zero &= (req[i] == 0);
    }
    pass &= check("request: byte0 0x23 (v4, client), 1..39 zero", req[0] == 0x23 && zero);
    pass &= check("request: cookie at 40..47 big endian",
                  req[40] == 0x11 && req[41] == 0x22 && req[42] == 0x33 && req[43] == 0x44 &&
                  req[44] == 0xAA && req[45] == 0xBB && req[46] == 0xCC && req[47] == 0xDD);

    rt_kprintf("response:\n");
    make_rsp(b, 1800000000LL, 0);
    pass &= check("valid response -> unix 1800000000", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK && t == 1800000000LL);
    make_rsp(b, 1800000000LL, 0x7FFFFFFFUL);
    pass &= check("fraction just below 0.5 rounds down", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK && t == 1800000000LL);
    make_rsp(b, 1800000000LL, 0x80000000UL);
    pass &= check("fraction 0.5 rounds up", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK && t == 1800000001LL);
    make_rsp(b, 2208988800LL, 0);
    pass &= check("era 1 (2040-01-01): timestamp wraps, still right", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK && t == 2208988800LL);
    pass &= check("longer packet (with extension) accepted", ({ uint8_t big[68]; memset(big, 0, sizeof(big)); make_rsp(big, 1800000000LL, 0); sntp_parse_response(big, 68, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK; }));

    make_rsp(b, 1800000000LL, 0); b[0] = (uint8_t)((0 << 6) | (4 << 3) | 3);
    pass &= check("client-mode packet rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_MODE);
    make_rsp(b, 1800000000LL, 0); b[0] = (uint8_t)((0 << 6) | (4 << 3) | 5);
    pass &= check("broadcast-mode packet rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_MODE);
    make_rsp(b, 1800000000LL, 0); b[0] = (uint8_t)((0 << 6) | (2 << 3) | 4);
    pass &= check("version 2 rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_MODE);
    make_rsp(b, 1800000000LL, 0); b[0] = (uint8_t)((0 << 6) | (3 << 3) | 4);
    pass &= check("version 3 accepted", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK);
    make_rsp(b, 1800000000LL, 0); b[0] |= (uint8_t)(3 << 6);
    pass &= check("LI = 3 (server not synchronized) rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_SERVER);
    make_rsp(b, 1800000000LL, 0); b[1] = 0;
    pass &= check("stratum 0 (kiss-o'-death) rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_SERVER);
    make_rsp(b, 1800000000LL, 0); b[1] = 16;
    pass &= check("stratum 16 rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_SERVER);
    make_rsp(b, 1800000000LL, 0); b[1] = 15;
    pass &= check("stratum 15 accepted", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK);
    make_rsp(b, 1800000000LL, 0); b[1] = 1;
    pass &= check("stratum 1 accepted", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK);
    make_rsp(b, 1800000000LL, 0);
    pass &= check("cookie high word differs -> not our response", sntp_parse_response(b, 48, COOKIE_HI + 1, COOKIE_LO, &t) == SNTP_ERR_COOKIE);
    pass &= check("cookie low word differs -> not our response", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO ^ 1, &t) == SNTP_ERR_COOKIE);
    pass &= check("47 bytes -> length error", sntp_parse_response(b, 47, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_LEN);
    pass &= check("NULL arguments rejected", sntp_parse_response(NULL, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_ARG &&
                  sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, NULL) == SNTP_ERR_ARG);
    make_rsp(b, 1800000000LL, 0); put32(&b[40], 0);
    pass &= check("transmit timestamp 0 rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_TIME);
    make_rsp(b, SNTP_UNIX_MIN - 1, 0);
    pass &= check("2023-12-31 23:59:59 rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_TIME);
    make_rsp(b, SNTP_UNIX_MIN, 0);
    pass &= check("2024-01-01 00:00:00 accepted", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK && t == SNTP_UNIX_MIN);
    make_rsp(b, SNTP_UNIX_MAX - 1, 0);
    pass &= check("2099-12-31 23:59:59 accepted", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_OK);
    make_rsp(b, SNTP_UNIX_MAX, 0);
    pass &= check("2100-01-01 00:00:00 rejected", sntp_parse_response(b, 48, COOKIE_HI, COOKIE_LO, &t) == SNTP_ERR_TIME);

    rt_kprintf("date conversion:\n");
    pass &= check("1700000000 UTC = 2023-11-14 22:13:20 Tue yday 317", sntp_unix_to_tm(1700000000LL, 0, &tm) == 0 && tm_is(&tm, 2023, 11, 14, 22, 13, 20, 2, 317));
    pass &= check("1700000000 +8h = 2023-11-15 06:13:20 Wed yday 318", sntp_unix_to_tm(1700000000LL, 8 * 3600, &tm) == 0 && tm_is(&tm, 2023, 11, 15, 6, 13, 20, 3, 318));
    pass &= check("2024-01-01 00:00 UTC +8h = 08:00 Mon yday 0", sntp_unix_to_tm(1704067200LL, 8 * 3600, &tm) == 0 && tm_is(&tm, 2024, 1, 1, 8, 0, 0, 1, 0));
    pass &= check("2000-02-29 12:00 leap day Tue yday 59", sntp_unix_to_tm(951825600LL, 0, &tm) == 0 && tm_is(&tm, 2000, 2, 29, 12, 0, 0, 2, 59));
    pass &= check("2024-02-29 23:59:59 UTC +8h = 03-01 07:59:59 yday 60", sntp_unix_to_tm(1709251199LL, 8 * 3600, &tm) == 0 && tm_is(&tm, 2024, 3, 1, 7, 59, 59, 5, 60));
    pass &= check("2038-01-19 03:14:07 Tue yday 18", sntp_unix_to_tm(2147483647LL, 0, &tm) == 0 && tm_is(&tm, 2038, 1, 19, 3, 14, 7, 2, 18));
    pass &= check("2100-01-01 00:00:00 Fri yday 0 (2100 is not leap)", sntp_unix_to_tm(4102444800LL, 0, &tm) == 0 && tm_is(&tm, 2100, 1, 1, 0, 0, 0, 5, 0));
    pass &= check("2100-03-01 yday 59 (no Feb 29)", sntp_unix_to_tm(4102444800LL + 59 * 86400LL, 0, &tm) == 0 && tm_is(&tm, 2100, 3, 1, 0, 0, 0, 1, 59));
    pass &= check("1970-01-01 00:00:00 Thu", sntp_unix_to_tm(0, 0, &tm) == 0 && tm_is(&tm, 1970, 1, 1, 0, 0, 0, 4, 0));
    pass &= check("negative time rejected", sntp_unix_to_tm(-1, 0, &tm) == -1 && sntp_unix_to_tm(0, -3600, &tm) == -1);
    pass &= check("NULL output rejected", sntp_unix_to_tm(1700000000LL, 0, NULL) == -1);

    rt_kprintf("tm to unix:\n");
    pass &= check("1970-01-01 00:00:00 = 0", sntp_tm_to_unix(1970, 1, 1, 0, 0, 0) == 0);
    pass &= check("2023-11-14 22:13:20 = 1700000000", sntp_tm_to_unix(2023, 11, 14, 22, 13, 20) == 1700000000LL);
    pass &= check("2000-02-29 12:00:00 = 951825600", sntp_tm_to_unix(2000, 2, 29, 12, 0, 0) == 951825600LL);
    pass &= check("2024-03-01 00:00:00 = 1709251200", sntp_tm_to_unix(2024, 3, 1, 0, 0, 0) == 1709251200LL);
    pass &= check("2100-01-01 is out of the supported range", sntp_tm_to_unix(2100, 1, 1, 0, 0, 0) == -1);
    pass &= check("2099-12-31 23:59:59 = 4102444799", sntp_tm_to_unix(2099, 12, 31, 23, 59, 59) == 4102444799LL);
    pass &= check("2023-02-29 rejected (not leap)", sntp_tm_to_unix(2023, 2, 29, 0, 0, 0) == -1);
    pass &= check("2024-02-30 rejected", sntp_tm_to_unix(2024, 2, 30, 0, 0, 0) == -1);
    pass &= check("month 13, day 0, hour 24, minute 60, second 60 rejected",
                  sntp_tm_to_unix(2024, 13, 1, 0, 0, 0) == -1 && sntp_tm_to_unix(2024, 1, 0, 0, 0, 0) == -1 &&
                  sntp_tm_to_unix(2024, 1, 1, 24, 0, 0) == -1 && sntp_tm_to_unix(2024, 1, 1, 0, 60, 0) == -1 &&
                  sntp_tm_to_unix(2024, 1, 1, 0, 0, 60) == -1);
    pass &= check("round trip unix -> tm -> unix", ({ int64_t u = 1790000123LL; struct tm x; int ok = (sntp_unix_to_tm(u, 0, &x) == 0) && sntp_tm_to_unix(x.tm_year + 1900, x.tm_mon + 1, x.tm_mday, x.tm_hour, x.tm_min, x.tm_sec) == u; ok; }));

    rt_kprintf("sntp_test: %s\n", pass ? "ALL PASS" : "FAILED");
    return 0;
}
MSH_CMD_EXPORT(sntp_test, SNTP packet logic self-test);

#endif /* ENABLE_SELF_TEST */
