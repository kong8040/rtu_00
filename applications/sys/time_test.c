
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <rtthread.h>

#include "base/ds1302.h"
#include "sys_time.h"

/*
 * 时间接口的板上自测：
 *   time_test                       显示片内时间和 DS1302 时间
 *   time_test init                  执行 sys_time_init（DS1302 同步到片内）
 *   time_test set Y M D h m s       调用 sys_time_set
 *   time_test raw                   显示 DS1302 的 8 个原始寄存器字节
 *   time_test stress                连续读 1000 次 DS1302，检查时间不倒退、不跳变
 */
static void show_tm(const char *name, int ret, const struct tm *t)
{
    if(ret != 0)
    {
        rt_kprintf("%-8s ret=%d (invalid)\n", name, ret);
        return;
    }
    rt_kprintf("%-8s %04d-%02d-%02d %02d:%02d:%02d wday=%d yday=%d\n", name,
               t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
               t->tm_hour, t->tm_min, t->tm_sec, t->tm_wday, t->tm_yday);
}

static long tm_secs(const struct tm *t)
{
    return t->tm_yday * 86400L + t->tm_hour * 3600L + t->tm_min * 60L + t->tm_sec;
}

static int stress(void)
{
    struct tm a, b;
    int bad = 0, i;

    if(ds1302_get(&a) != 0)
    {
        rt_kprintf("ds1302 invalid, set the time first\n");
        return -1;
    }
    for(i = 0; i < 1000; i++)
    {
        int ret = ds1302_get(&b);
        long d = tm_secs(&b) - tm_secs(&a);
        /* 同一年内，相邻两次读取只允许相同或前进，1000 次读取耗时远小于 2 秒 */
        if(ret != 0 || (b.tm_year == a.tm_year && (d < 0 || d > 2)))
        {
            bad++;
            rt_kprintf("  bad read %d: ret=%d diff=%ld\n", i, ret, d);
        }
        a = b;
    }
    rt_kprintf("stress: %s (%d bad of 1000)\n", bad ? "FAILED" : "PASS", bad);
    return bad ? -1 : 0;
}

int time_test(int argc, char **argv)
{
    struct tm t;
    int ret;

    /* 引脚只在 ds1302_init 里配置，main 还没有调用 sys_time_init，这里先初始化，保证各子命令单独可用 */
    ds1302_init();

    if(argc >= 2 && strcmp(argv[1], "init") == 0)
    {
        rt_kprintf("sys_time_init = %d (0 synced, 1 ds1302 invalid)\n", sys_time_init());
    }
    else if(argc >= 2 && strcmp(argv[1], "raw") == 0)
    {
        uint8_t b[8];
        ds1302_read_raw(b);
        rt_kprintf("raw: %02X %02X %02X %02X %02X %02X %02X %02X\n", b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]);
        return 0;
    }
    else if(argc >= 2 && strcmp(argv[1], "stress") == 0)
    {
        return stress();
    }
    else if(argc >= 8 && strcmp(argv[1], "set") == 0)
    {
        memset(&t, 0, sizeof(t));
        t.tm_year = atoi(argv[2]) - 1900;
        t.tm_mon = atoi(argv[3]) - 1;
        t.tm_mday = atoi(argv[4]);
        t.tm_hour = atoi(argv[5]);
        t.tm_min = atoi(argv[6]);
        t.tm_sec = atoi(argv[7]);
        rt_kprintf("sys_time_set = %d\n", sys_time_set(&t));
    }
    else if(argc >= 2)
    {
        rt_kprintf("usage: time_test [init | raw | stress | set Y M D h m s]\n");
        return -1;
    }

    ret = sys_time_get(&t);
    show_tm("on-chip", ret, &t);
    ret = ds1302_get(&t);
    show_tm("ds1302", ret, &t);
    return 0;
}
MSH_CMD_EXPORT(time_test, time self-test: time_test [init|raw|stress|set Y M D h m s]);
