
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST

#include "board_ai.h"
#include "config/config.h"
#include "ai.h"

/*
 * AI 的板上自测，命令：
 *   ai_test            换算和选通自测（选通完成后恢复到 0 通道）
 *   ai_test status     显示 ADC 配置寄存器、模式和每一路的码值、已校准的值
 *   ai_test reg <n>    连续读 n 次配置寄存器，统计成功次数（默认 20）
 *   ai_test sel <ch>   暂停采集任务并选通一路，用万用表或 J-Link 看地址线
 *   ai_test release    恢复采集任务
 *   ai_scan            暂停采集任务，手动扫两遍 8 路，同一路两遍一致才说明读到的是这一路
 * 访问 ADC 的命令都会先暂停采集任务，两边同时在同一组引脚上做位操作会互相打乱时序。
 */
static int check(const char *name, int ok)
{
    rt_kprintf("  %-56s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static int near(float a, float b, float tol)
{
    return fabsf(a - b) <= tol;
}

static int test_convert(void)
{
    float v = -1;
    int pass = 1;

    /* 新板 JW02_1V1：REF3025 供 2.5 V，差分满量程 ±1.25 V，56 Ω 采样。
     * 满量程码值对应 1.25 / 56 × 1000 = 22.3214 mA；
     * 4 mA = 0.224 V = 码值 1,503,238，20 mA = 1.120 V = 码值 7,516,192 */
    pass &= check("current: full scale code is 22.3214 mA",
                  ai_convert(8388607, CURRENT_TYPE, &v) == 0 && near(v, 22.3214f, 0.001f));
    pass &= check("current: 20 mA is code 7516192",
                  ai_convert(7516192, CURRENT_TYPE, &v) == 0 && near(v, 20.0f, 0.001f));
    pass &= check("current: 4 mA is code 1503238",
                  ai_convert(1503238, CURRENT_TYPE, &v) == 0 && near(v, 4.0f, 0.001f));
    pass &= check("current: 12 mA is exactly half way between 4 and 20 mA codes",
                  ai_convert(4509715, CURRENT_TYPE, &v) == 0 && near(v, 12.0f, 0.002f));
    pass &= check("current: 0 code is 0 mA", ai_convert(0, CURRENT_TYPE, &v) == 0 && v == 0.0f);
    pass &= check("current: one code is 2.660922e-6 mA",
                  ai_convert(1, CURRENT_TYPE, &v) == 0 && near(v, 2.660922e-6f, 1e-12f));
    pass &= check("negative codes give 0, like the old code",
                  ai_convert(-1, CURRENT_TYPE, &v) == 0 && v == 0.0f &&
                  ai_convert(-700, CURRENT_TYPE, &v) == 0 && v == 0.0f &&
                  ai_convert(-8388608, CURRENT_TYPE, &v) == 0 && v == 0.0f);
    /* 本版硬件没有分压网络，电压型应当被拒绝，配置里的模式字段仍然保留 */
    v = 123.0f;
    pass &= check("voltage mode rejected by this board, the value is left alone",
                  ai_convert(1000, VOLTAGE_TYPE, &v) == -1 && v == 123.0f);
    pass &= check("unknown mode rejected and the value is left alone",
                  ai_convert(1000, 7, &v) == -1 && v == 123.0f);
    pass &= check("NULL output rejected", ai_convert(1000, CURRENT_TYPE, NULL) == -1);
    return pass;
}

static int test_select(void)
{
    int ch, ok = 1;

    for(ch = 0; ch < BOARD_AI_NUM; ch++)
    {
        if(board_ai_select(ch) != 0 || board_ai_selected() != ch)
        {
            ok = 0;
        }
    }
    board_ai_select(0);
    return check("select 0..7 and read each address back", ok) &
           check("channel out of range rejected and the selection kept",
                 board_ai_select(BOARD_AI_NUM) == -1 && board_ai_select(-1) == -1 && board_ai_selected() == 0);
}

static int test_bounds(void)
{
    float v;
    int32_t c;

    return check("read_analog: channel out of range and NULL rejected",
                 read_analog(200, &v) == -1 && read_analog((uint8_t)ai_count(), &v) == -1 && read_analog(0, NULL) == -1) &
           check("ai_raw_code: channel out of range and NULL rejected",
                 ai_raw_code(200, &c) == -1 && ai_raw_code(0, NULL) == -1) &
           check("board ai: NULL arguments rejected",
                 board_ai_reg_read(NULL) == BOARD_AI_ERR_ARG && board_ai_read_now(NULL) == BOARD_AI_ERR_ARG && board_ai_sample(0, NULL) == BOARD_AI_ERR_ARG) &
           check("channel count never exceeds the board", ai_count() <= BOARD_AI_NUM);
}

static void show_status(void)
{
    int i, r;
    float v;
    int32_t c;
    uint8_t reg = 0;

    rt_kprintf("mode: %s, channels %d/%d (configured/board), adc first ready %d ms, init %d ms\n",
               ai_cfg.mode == CURRENT_TYPE ? "current (mA)" : "voltage (V) not supported by this board",
               ai_count(), BOARD_AI_NUM, board_ai_first_ready_ms(), board_ai_init_ms());
    if(ai_hold(1) == 0)
    {
        r = board_ai_reg_read(&reg);
        ai_hold(0);
        if(r == 0)
            rt_kprintf("adc config register: 0x%02X (expect 0x40)\n", reg);
        else
            rt_kprintf("adc config register: read failed (%d)\n", r);
    }
    for(i = 0; i < ai_count(); i++)
    {
        r = ai_raw_code((uint8_t)i, &c);
        if(r == 0 && read_analog((uint8_t)i, &v) == 0)
            /* rt_kprintf 不支持浮点，换成整数的千分之一单位 */
            rt_kprintf("  ai%d  code %8d  value %d.%03d\n", i, (int)c, (int)v, (int)((v - (int)v) * 1000.0f + 0.5f));
        else
            rt_kprintf("  ai%d  no valid sample (%d)\n", i, r);
    }
}

/* 连续读配置寄存器。旧驱动只等 200 us 就绪，20 次里只有 8 次读到，改成等一个转换周期后应当全部成功 */
static int reg_probe(int n)
{
    int i, ok = 0, bad = 0, timeout = 0;
    uint8_t reg;

    if(ai_hold(1) != 0)
    {
        rt_kprintf("the ai task did not stop\n");
        return -1;
    }
    for(i = 0; i < n; i++)
    {
        int r = board_ai_reg_read(&reg);

        if(r == 0 && reg == 0x40) ok++;
        else if(r == BOARD_AI_ERR_TIMEOUT) timeout++;
        else bad++;
    }
    ai_hold(0);
    rt_kprintf("adc reg x%d: ok=%d timeout=%d other=%d\n", n, ok, timeout, bad);
    return (ok == n) ? 0 : -1;
}

static int ai_scan_once(int argc, char **argv)
{
    int ch, pass_no, settle = 600;

    if(argc >= 2)
    {
        settle = atoi(argv[1]);
    }
    if(ai_hold(1) != 0)
    {
        rt_kprintf("the ai task did not stop, the selection would be overwritten\n");
        return -1;
    }
    for(pass_no = 0; pass_no < 2; pass_no++)
    {
        for(ch = 0; ch < BOARD_AI_NUM; ch++)
        {
            int32_t code = 0;
            int r;

            board_ai_select(ch);
            rt_thread_mdelay(settle);
            r = board_ai_read_now(&code);
            rt_kprintf("  pass %d select %d (S2S1S0=%d%d%d)  read=%d code %8d\n", pass_no, ch,
                       (ch >> 2) & 1, (ch >> 1) & 1, ch & 1, r, (int)code);
        }
    }
    board_ai_select(0);
    ai_hold(0);
    return 0;
}
MSH_CMD_EXPORT_ALIAS(ai_scan_once, ai_scan, select each channel and read the adc: ai_scan [settle_ms]);

int ai_test(int argc, char **argv)
{
    int pass = 1;

    if(argc >= 2 && strcmp(argv[1], "status") == 0)
    {
        show_status();
        return 0;
    }
    if(argc >= 2 && strcmp(argv[1], "reg") == 0)
    {
        return reg_probe(argc >= 3 ? atoi(argv[2]) : 20);
    }
    if(argc >= 3 && strcmp(argv[1], "sel") == 0)
    {
        /* 先让采集任务停住，否则它会在下一路开始前把选通改走 */
        int held = ai_hold(1);

        rt_kprintf("hold = %d, select = %d, readback %d (call ai_test release to resume)\n",
                   held, board_ai_select(atoi(argv[2])), board_ai_selected());
        return 0;
    }
    if(argc >= 2 && strcmp(argv[1], "release") == 0)
    {
        ai_hold(0);
        rt_kprintf("ai task resumed\n");
        return 0;
    }

    rt_kprintf("convert:\n");
    pass &= test_convert();
    /* 选通线由采集任务轮流改，自测要改它，先让任务停住 */
    if(ai_hold(1) != 0)
    {
        rt_kprintf("the ai task did not stop, skip the select test\n");
        pass = 0;
    }
    else
    {
        rt_kprintf("select:\n");
        pass &= test_select();
        ai_hold(0);
    }
    rt_kprintf("bounds:\n");
    pass &= test_bounds();
    rt_kprintf("ai_test: %s\n", pass ? "ALL PASS" : "FAILED");
    return pass ? 0 : -1;
}
MSH_CMD_EXPORT(ai_test, ai self-test: ai_test [status | reg <n> | sel <ch> | release]);

#endif /* ENABLE_SELF_TEST */
