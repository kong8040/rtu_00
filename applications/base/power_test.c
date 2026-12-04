#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST

#include "board_adc.h"
#include "power.h"

/* 板上测试命令：power_test。判定逻辑自测，并打印当前 VIN。不改变任何状态 */

static int check(const char *name, int ok)
{
    rt_kprintf("  %-56s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static int power_test(int argc, char **argv)
{
    power_state_t s = { 0, 0 };
    int pass = 1;

    (void)argc;
    (void)argv;

    pass &= check("normal: 12 V stays normal", power_judge(&s, 12000) == 0 && !s.outage);
    pass &= check("one glitch below 7 V does not switch", power_judge(&s, 3000) == 0 && !s.outage);
    pass &= check("glitch is forgotten after a good sample", power_judge(&s, 12000) == 0 && power_judge(&s, 3000) == 0 && !s.outage);
    pass &= check("two consecutive low samples switch to outage", power_judge(&s, 3000) == 1 && s.outage);
    pass &= check("outage: stays outage at 0 V", power_judge(&s, 0) == 0 && s.outage);
    pass &= check("hysteresis: 8 V keeps outage", power_judge(&s, 8000) == 0 && power_judge(&s, 8000) == 0 && s.outage);
    pass &= check("hysteresis sample resets the restore count",
                  power_judge(&s, 12000) == 0 && power_judge(&s, 8000) == 0 && power_judge(&s, 12000) == 0 && s.outage);
    pass &= check("two consecutive high samples restore", power_judge(&s, 12000) == 1 && !s.outage);
    pass &= check("boundary: 7000 mV is not an outage", power_judge(&s, 7000) == 0 && power_judge(&s, 7000) == 0 && !s.outage);
    pass &= check("boundary: 6999 mV twice is an outage", power_judge(&s, 6999) == 0 && power_judge(&s, 6999) == 1 && s.outage);
    pass &= check("boundary: 9000 mV twice restores", power_judge(&s, 9000) == 0 && power_judge(&s, 9000) == 1 && !s.outage);
    pass &= check("hysteresis: 8 V keeps normal", power_judge(&s, 8000) == 0 && power_judge(&s, 8000) == 0 && !s.outage);

    rt_kprintf("VIN now: %d mV (task reading %d mV), outage flag: %d\n", board_vin_mv(), power_vin_mv(), power_is_outage());
    rt_kprintf("power_test: %s\n", pass ? "ALL PASS" : "FAILED");
    return 0;
}
MSH_CMD_EXPORT(power_test, power outage judge test);

#endif /* ENABLE_SELF_TEST */
