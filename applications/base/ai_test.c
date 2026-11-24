
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <rtthread.h>

#include "board_ai.h"
#include "config/config.h"
#include "ai.h"
#include "cs1237.h"

/*
 * AI 的板上自测，命令：
 *   ai_test            换算和选通自测（选通完成后恢复到 0 通道）
 *   ai_test status     显示 CS1237 配置寄存器、模式和每一路的原始码值、已校准的值
 *   ai_test sel <ch>   暂停采集任务并选通一路，用万用表或 J-Link 看地址线
 *   ai_test release    恢复采集任务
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

    pass &= check("voltage: full scale code is 10 V",
                  ai_convert(8388607, VOLTAGE_TYPE, &v) == 0 && near(v, 10.0f, 0.0001f));
    pass &= check("voltage: half scale code is 5 V",
                  ai_convert(4194304, VOLTAGE_TYPE, &v) == 0 && near(v, 5.0f, 0.001f));
    pass &= check("voltage: 0 code is 0 V", ai_convert(0, VOLTAGE_TYPE, &v) == 0 && v == 0.0f);
    pass &= check("current: full scale code is 40.16 mA",
                  ai_convert(8388607, CURRENT_TYPE, &v) == 0 && near(v, 40.16f, 0.0001f));
    pass &= check("current: 4 mA and 20 mA codes",
                  ai_convert((int32_t)(4.0f / 40.16f * 8388607.0f), CURRENT_TYPE, &v) == 0 && near(v, 4.0f, 0.001f) &&
                  ai_convert((int32_t)(20.0f / 40.16f * 8388607.0f), CURRENT_TYPE, &v) == 0 && near(v, 20.0f, 0.001f));
    pass &= check("same code reads 4.016 times larger as mA than as V",
                  (ai_convert(1000000, CURRENT_TYPE, &v) == 0) && near(v / (1000000.0f * 10.0f / 8388607.0f), 4.016f, 0.001f));
    pass &= check("negative code (bit 23 set) gives 0, like the old code",
                  ai_convert(0x800000, VOLTAGE_TYPE, &v) == 0 && v == 0.0f &&
                  ai_convert(0xFFFFFF, CURRENT_TYPE, &v) == 0 && v == 0.0f);
    v = 123.0f;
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
           check("channel count never exceeds the board", ai_count() <= BOARD_AI_NUM);
}

static void show_status(void)
{
    int i;
    float v;
    int32_t c;
    int r;

    rt_kprintf("mode: %s, channels %d/%d (configured/board)\n",
               ai_cfg.mode == CURRENT_TYPE ? "current (mA)" : "voltage (V)", ai_count(), BOARD_AI_NUM);
    rt_kprintf("cs1237 config register: 0x%02X (expect 0x40)\n", cs1237_read_reg());
    for(i = 0; i < ai_count(); i++)
    {
        r = ai_raw_code((uint8_t)i, &c);
        if(r == 0 && read_analog((uint8_t)i, &v) == 0)
            /* rt_kprintf 不支持浮点，换成整数的千分之一单位；码值是 24 位有符号数，高位为 1 是负值 */
            rt_kprintf("  ai%d  code %8d (signed %8d)  value %d.%03d\n", i, (int)c,
                       (int)((c & 0x800000) ? (c | ~0xFFFFFF) : c), (int)v, (int)((v - (int)v) * 1000.0f + 0.5f));
        else
            rt_kprintf("  ai%d  no valid sample (%d)\n", i, r);
    }
}

int ai_test(int argc, char **argv)
{
    int pass = 1;

    if(argc >= 2 && strcmp(argv[1], "status") == 0)
    {
        show_status();
        return 0;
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
    rt_kprintf("select:\n");
    pass &= test_select();
    rt_kprintf("bounds:\n");
    pass &= test_bounds();
    rt_kprintf("ai_test: %s\n", pass ? "ALL PASS" : "FAILED");
    return pass ? 0 : -1;
}
MSH_CMD_EXPORT(ai_test, ai self-test: ai_test [status | sel <ch>]);

/* 诊断：连续读配置寄存器，统计有多少次读回期望值。
 * cs1237_read_reg 只等 200 us 看数据就绪，没有就绪就返回 0，所以单次读 0 不能说明芯片不在 */
static int cs1237_reg_probe(int argc, char **argv)
{
    int i, ok = 0, zero = 0, other = 0, n = 20;
    int first = -1;

    if(argc >= 2)
    {
        n = atoi(argv[1]);
    }
    for(i = 0; i < n; i++)
    {
        int r = cs1237_read_reg();
        if(i == 0)
        {
            first = r;
        }
        if(r == 0x40) ok++;
        else if(r == 0) zero++;
        else other++;
        rt_thread_mdelay(37);   /* 与转换周期错开，让就绪时刻落在不同位置 */
    }
    rt_kprintf("cs1237 reg x%d: 0x40=%d zero=%d other=%d first=0x%02X\n", n, ok, zero, other, first);
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cs1237_reg_probe, cs1237_probe, read the cs1237 config register repeatedly);

/* 诊断：停住采集以外的干扰，手动选通每一路并读 CS1237，看码值是否随通道变化。
 * 不依赖采集任务，用来区分"地址线没接对"和"输入悬空" */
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
    /* 扫两遍，同一通道两次读数一致才说明读到的是这一路的输入 */
    for(pass_no = 0; pass_no < 2; pass_no++)
    {
        for(ch = 0; ch < BOARD_AI_NUM; ch++)
        {
            int code;

            board_ai_select(ch);
            rt_thread_mdelay(settle);
            code = c1237_read_adc();
            rt_kprintf("  pass %d select %d (S2S1S0=%d%d%d)  code %8d  signed %8d\n", pass_no, ch,
                       (ch >> 2) & 1, (ch >> 1) & 1, ch & 1, code,
                       (code >= 0 && (code & 0x800000)) ? (code | ~0xFFFFFF) : code);
        }
    }
    board_ai_select(0);
    ai_hold(0);
    return 0;
}
MSH_CMD_EXPORT_ALIAS(ai_scan_once, ai_scan, select each channel and read the cs1237 once: ai_scan [settle_ms]);
