
#include <stdlib.h>
#include <string.h>

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST
#include <drv_gpio.h>

#include "board_io.h"
#include "do_store.h"
#include "indicator.h"
#include "io.h"
#include "pulse.h"

/*
 * DI/DO/脉冲/DO 保持的板上自测，命令：
 *   io_test                   自测。不会改变任何输出；do_store 的测试用 other 分区的前 3 个扇区
 *   io_test status            显示通道数、DI、DO 和脉冲计数
 *   io_test do <ch> <0|1|2>   写一路 DO（0 关，1 开，2 翻转），继电器会动作
 */
static int check(const char *name, int ok)
{
    rt_kprintf("  %-54s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static int test_pulse(void)
{
    pulse_t p;
    int n, pass = 1;

    /* 下降沿计数，去抖 10ms */
    pulse_init(&p, 1);
    pulse_step(&p, 1, 0, 10, 0);
    pulse_step(&p, 0, 1, 10, 0);
    pulse_step(&p, 0, 5, 10, 0);
    pass &= check("falling edge is not counted before the debounce time", p.count == 0);
    pulse_step(&p, 0, 10, 10, 0);
    pass &= check("not counted at 9 ms", p.count == 0);
    pulse_step(&p, 0, 11, 10, 0);
    pass &= check("counted once the level has held for 10 ms", p.count == 1);

    /* 毛刺：电平回到原值，候选被取消 */
    pulse_step(&p, 1, 20, 10, 0);
    pulse_step(&p, 0, 24, 10, 0);
    pulse_step(&p, 0, 40, 10, 0);
    pass &= check("a 4 ms glitch is ignored", p.count == 1 && p.stable == 0);

    /* 上升沿的确认不计数（计数的是下降沿） */
    pulse_step(&p, 1, 50, 10, 0);
    pulse_step(&p, 1, 61, 10, 0);
    pass &= check("the rising edge is confirmed but not counted", p.stable == 1 && p.count == 1);

    pulse_step(&p, 0, 70, 10, 0);
    pulse_step(&p, 0, 80, 10, 0);
    pass &= check("the next falling edge is counted", p.count == 2);

    /* 抖动：每 1 ms 翻转一次，一直达不到 10 ms，不能计数 */
    pulse_init(&p, 1);
    for(n = 0; n < 200; n++)
    {
        pulse_step(&p, n & 1, (uint32_t)(1000 + n), 10, 0);
    }
    pass &= check("200 ms of 1 ms chatter counts nothing", p.count == 0);

    /* 去抖为 0：第一次采样到新电平就确认 */
    pulse_init(&p, 0);
    pass &= check("debounce 0 counts on the first sample",
                  pulse_step(&p, 1, 5, 0, 1) == 1 && p.count == 1);

    /* 上升沿计数 */
    pulse_init(&p, 0);
    pulse_step(&p, 1, 0, 10, 1);
    pulse_step(&p, 1, 10, 10, 1);
    pass &= check("rising edge counting", p.count == 1);

    /* 32 位毫秒时间回绕 */
    pulse_init(&p, 1);
    pulse_step(&p, 0, 0xFFFFFFF8u, 10, 0);
    pulse_step(&p, 0, 0x00000005u, 10, 0);
    pass &= check("counts correctly across the 32 bit tick wrap", p.count == 1);

    pulse_init(&p, 1);
    pass &= check("non-zero levels are treated as 1", pulse_step(&p, 7, 0, 10, 1) == 0 && p.stable == 1);
    return pass;
}

/* 在 other 分区的前 3 个扇区测试追加记录 */
static int test_store(void)
{
    const struct fal_partition *part = fal_partition_find("other");
    do_store_t s;
    uint32_t i, junk = 0x444F5354u;
    int pass = 1;

    if(part == NULL)
    {
        rt_kprintf("  partition other not found\n");
        return 0;
    }
    fal_partition_erase(part, 0, 3 * DO_STORE_SECTOR_SIZE);

    pass &= check("open a blank area", do_store_open(&s, "other", 3) == 0);
    pass &= check("a blank area has no value (not 'all on')", s.has_value == 0 && s.next_slot == 0);
    pass &= check("save 0x5", do_store_save(&s, 0x5) == 0);
    pass &= check("saving the same value again writes nothing", do_store_save(&s, 0x5) == 0 && s.next_slot == 1);
    pass &= check("save 0xA", do_store_save(&s, 0xA) == 0);
    pass &= check("reopen finds the last value",
                  do_store_open(&s, "other", 3) == 0 && s.has_value && s.bits == 0xA && s.seq == 2 && s.next_slot == 2);

    /* 写到一半断电：只有魔数，CRC 和数据都没写 */
    fal_partition_write(part, 2 * DO_STORE_SLOT_SIZE, (const uint8_t *)&junk, 4);
    pass &= check("a torn record is skipped",
                  do_store_open(&s, "other", 3) == 0 && s.bits == 0xA && s.seq == 2 && s.next_slot == 3);
    pass &= check("the next save goes after the torn slot",
                  do_store_save(&s, 0x3) == 0 && do_store_open(&s, "other", 3) == 0 && s.bits == 0x3 && s.seq == 3 && s.next_slot == 4);

    /* 数据位被破坏：把最后一条记录的 CRC 低字节清零 */
    {
        uint8_t zero = 0;
        fal_partition_write(part, 3 * DO_STORE_SLOT_SIZE + 12, &zero, 1);
    }
    pass &= check("a corrupted record falls back to the previous one",
                  do_store_open(&s, "other", 3) == 0 && s.bits == 0xA && s.seq == 2 && s.next_slot == 4);

    /* 写满扇区后换到下一个扇区，并在整个区域绕一圈 */
    fal_partition_erase(part, 0, 3 * DO_STORE_SECTOR_SIZE);
    do_store_open(&s, "other", 3);
    for(i = 1; i <= 700; i++)
    {
        if(do_store_save(&s, i) != 0)
        {
            break;
        }
    }
    pass &= check("700 saves succeed", i == 701);
    pass &= check("they span three sectors and reopen correctly",
                  do_store_open(&s, "other", 3) == 0 && s.bits == 700 && s.seq == 700 &&
                  s.cur_sector == 2 && s.next_slot == 700 - 512);
    for(i = 701; i <= 800; i++)
    {
        if(do_store_save(&s, i) != 0)
        {
            break;
        }
    }
    pass &= check("the log wraps around to the first sector (erased)",
                  i == 801 && do_store_open(&s, "other", 3) == 0 && s.bits == 800 && s.seq == 800 &&
                  s.cur_sector == 0 && s.next_slot == 800 - 768);

    pass &= check("unknown partition rejected", do_store_open(&s, "no_such_part", 0) < 0);
    pass &= check("NULL arguments rejected", do_store_open(NULL, "other", 3) < 0 && do_store_save(NULL, 1) < 0);

    fal_partition_erase(part, 0, 3 * DO_STORE_SECTOR_SIZE);
    return pass;
}

/* 越界通道不能碰到任何引脚，旧代码里数组没填满的元素指向 PA0（4G 电源） */
static int test_bounds(void)
{
    rt_base_t lte = GET_PIN(A, 0);
    int before = rt_pin_read(lte);
    uint32_t pulse_value = 0;
    int pass = 1;
    int i, d_before[BOARD_DO_NUM];

    for(i = 0; i < BOARD_DO_NUM; i++)
    {
        d_before[i] = board_do_get(i);
    }

    pass &= check("di and do counts never exceed the board",
                  io_di_count() <= BOARD_DI_NUM && io_do_count() <= BOARD_DO_NUM);
    pass &= check("read_digital: DI channel out of range", read_digital(DI_TYPE, 200) == -1 && read_digital(DI_TYPE, io_di_count()) == -1);
    pass &= check("read_digital: DO channel out of range", read_digital(DO_TYPE, 200) == -1 && read_digital(DO_TYPE, io_do_count()) == -1);
    pass &= check("read_digital: unknown type", read_digital(AI_TYPE, 0) < 0);
    pass &= check("write_digital: bad channel and bad state rejected",
                  write_digital(200, GPIO_HIGH) == -1 && write_digital(io_do_count(), GPIO_HIGH) == -1 &&
                  write_digital(0, 7) == -1);
    digital_action(200, GPIO_HIGH);
    digital_action((uint8_t)io_do_count(), GPIO_HIGH);
    digital_action((uint8_t)io_do_count(), GPIO_FLIP);
    indicator_cond(0);
    pass &= check("read_pulse: bad channel and NULL rejected",
                  read_pulse(200, &pulse_value) == -1 && read_pulse(0, NULL) == -1);
    pass &= check("the 4G power pin PA0 was not touched", rt_pin_read(lte) == before);
    for(i = 0; i < BOARD_DO_NUM; i++)
    {
        if(board_do_get(i) != d_before[i])
        {
            break;
        }
    }
    pass &= check("no DO output changed", i == BOARD_DO_NUM);
    pass &= check("board level bounds", board_di_level(-1) == -1 && board_di_level(BOARD_DI_NUM) == -1 &&
                  board_do_get(BOARD_DO_NUM) == -1 && board_do_set(BOARD_DO_NUM, 1) == -1);
    return pass;
}

static void show_status(void)
{
    int i;
    uint32_t v;

    rt_kprintf("channels: DI %d/%d  DO %d/%d (configured/board)\n", io_di_count(), BOARD_DI_NUM, io_do_count(), BOARD_DO_NUM);
    rt_kprintf("DI active:");
    for(i = 0; i < io_di_count(); i++)
        rt_kprintf(" %d", read_digital(DI_TYPE, (uint8_t)i));
    rt_kprintf("\nDO output:");
    for(i = 0; i < io_do_count(); i++)
        rt_kprintf(" %d", read_digital(DO_TYPE, (uint8_t)i));
    rt_kprintf("\npulse    :");
    for(i = 0; i < io_di_count(); i++)
    {
        read_pulse((uint8_t)i, &v);
        rt_kprintf(" %u", (unsigned)v);
    }
    rt_kprintf("\n");
}

int io_test(int argc, char **argv)
{
    int pass = 1;

    if(argc >= 4 && strcmp(argv[1], "do") == 0)
    {
        int ch = atoi(argv[2]), val = atoi(argv[3]);

        rt_kprintf("write_digital = %d\n", write_digital((uint8_t)ch, val == 2 ? GPIO_FLIP : (val ? GPIO_HIGH : GPIO_LOW)));
        show_status();
        return 0;
    }
    if(argc >= 2 && strcmp(argv[1], "status") == 0)
    {
        show_status();
        return 0;
    }

    rt_kprintf("pulse:\n");
    pass &= test_pulse();
    rt_kprintf("do store:\n");
    pass &= test_store();
    rt_kprintf("bounds:\n");
    pass &= test_bounds();
    rt_kprintf("io_test: %s\n", pass ? "ALL PASS" : "FAILED");
    return pass ? 0 : -1;
}
MSH_CMD_EXPORT(io_test, io self-test: io_test [status | do <ch> <0|1|2>]);

#endif /* ENABLE_SELF_TEST */
