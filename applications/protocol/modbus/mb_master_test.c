
#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST
#include <string.h>

#include "common/crc.h"
#include "mb.h"
#include "mb_master.h"

/*
 * mb_master 纯逻辑自测：mb_master_test
 * 覆盖帧划分、取值换算、读写请求组包、应答解析。不碰网络和 Flash。
 */

/* 寄存器表约 1.9KB，由 mb_master_test 申请、用完释放，不占静态内存 */
static register_cfg_t *regs;
static mb_poll_t plan[MB_MASTER_MAX_FRAMES];
static uint8_t wbuf[MB_MASTER_WRITE_SIZE];

static int check(const char *name, int ok)
{
    rt_kprintf("  %-46s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static int near_eq(double a, double b)
{
    return (a - b) < 1e-6 && (b - a) < 1e-6;
}

static void set_reg(register_cfg_t *r, uint8_t unit, uint8_t func, uint16_t addr, uint8_t type, float ratio)
{
    memset(r, 0, sizeof(*r));
    r->enable = true;
    r->device_id = unit;
    r->addr = addr;
    r->reg_type = func;
    r->data_type = type;
    r->ratio = ratio;
}

static int test_plan(void)
{
    int pass = 1, n, i;

    rt_kprintf("plan:\n");
    memset(regs, 0, sizeof(register_cfg_t) * MAX_REG_NUM);
    set_reg(&regs[0], 1, 3, 0, UINT16_TYPE, 1);
    set_reg(&regs[1], 1, 3, 1, INT16_TYPE, 1);
    set_reg(&regs[2], 1, 3, 2, FLOAT_TYPE, 1);
    set_reg(&regs[3], 1, 3, 4, UINT32_TYPE, 1);
    set_reg(&regs[4], 1, 3, 10, UINT16_TYPE, 1);    /* 地址断开 */
    set_reg(&regs[5], 2, 3, 11, UINT16_TYPE, 1);    /* 设备号不同 */
    set_reg(&regs[6], 1, 1, 0, BOOL_TYPE, 1);
    set_reg(&regs[7], 1, 1, 1, BOOL_TYPE, 1);
    /* regs[8] 未启用，划分到这里结束 */
    n = mb_master_plan(regs, MAX_REG_NUM, plan, MB_MASTER_MAX_FRAMES);
    pass &= check("4 frames", n == 4);
    pass &= check("f0 unit1 func3 addr0 count6 first0 points4",
                  plan[0].unit == 1 && plan[0].func == 3 && plan[0].addr == 0 && plan[0].count == 6 &&
                  plan[0].first == 0 && plan[0].points == 4);
    pass &= check("f1 addr10 count1 first4", plan[1].addr == 10 && plan[1].count == 1 && plan[1].first == 4 && plan[1].points == 1);
    pass &= check("f2 unit2 addr11", plan[2].unit == 2 && plan[2].addr == 11 && plan[2].first == 5);
    pass &= check("f3 coils addr0 count2 points2", plan[3].func == 1 && plan[3].addr == 0 && plan[3].count == 2 && plan[3].points == 2);

    /* 40 个 DOUBLE（每个 4 个寄存器），一帧最多 125 个寄存器：31 个点 124 个寄存器，剩下 9 个点 */
    memset(regs, 0, sizeof(register_cfg_t) * MAX_REG_NUM);
    for(i = 0; i < MAX_REG_NUM; i++)
    {
        set_reg(&regs[i], 1, 3, (uint16_t)(i * 4), DOUBLE_TYPE, 1);
    }
    n = mb_master_plan(regs, MAX_REG_NUM, plan, MB_MASTER_MAX_FRAMES);
    pass &= check("125 limit: 2 frames", n == 2);
    pass &= check("125 limit: f0 count124 points31", plan[0].count == 124 && plan[0].points == 31);
    pass &= check("125 limit: f1 addr124 count36 first31", plan[1].addr == 124 && plan[1].count == 36 && plan[1].first == 31 && plan[1].points == 9);

    /* 不支持的点位跳过，并且后面的点另起一帧 */
    memset(regs, 0, sizeof(register_cfg_t) * MAX_REG_NUM);
    set_reg(&regs[0], 1, 3, 0, UINT16_TYPE, 1);
    set_reg(&regs[1], 1, 3, 1, UINT8_TYPE, 1);
    set_reg(&regs[2], 1, 3, 1, UINT16_TYPE, 1);
    n = mb_master_plan(regs, MAX_REG_NUM, plan, MB_MASTER_MAX_FRAMES);
    pass &= check("unsupported point skipped, 2 frames", n == 2 && plan[1].first == 2);

    /* 放不下的帧被丢弃，不越界 */
    n = mb_master_plan(regs, MAX_REG_NUM, plan, 1);
    pass &= check("max frames respected", n == 1);
    pass &= check("NULL / empty args", mb_master_plan(NULL, 1, plan, 1) == 0 && mb_master_plan(regs, 0, plan, 1) == 0);
    return pass;
}

static int test_extract(void)
{
    static const uint8_t d[12] = { 0x01, 0x02, 0xFF, 0xFE, 0x3F, 0xC0, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02 };
    static const uint8_t bits[1] = { 0x02 };
    int pass = 1;
    mb_poll_t f0, fb;
    register_cfg_t r;
    data_t v;

    rt_kprintf("extract:\n");
    memset(&f0, 0, sizeof(f0));
    f0.unit = 1; f0.func = 3; f0.addr = 0; f0.count = 6; f0.first = 0; f0.points = 4;
    memset(&fb, 0, sizeof(fb));
    fb.unit = 1; fb.func = 1; fb.addr = 0; fb.count = 2; fb.points = 2;

    set_reg(&r, 1, 3, 0, UINT16_TYPE, 1);
    pass &= check("uint16 = 258", mb_master_extract(&r, &f0, d, sizeof(d), &v) == 0 && v.type == UINT16_TYPE && v.n_data.u16_data == 258 && v.status == 1);
    set_reg(&r, 1, 3, 1, INT16_TYPE, 1);
    pass &= check("int16 = -2", mb_master_extract(&r, &f0, d, sizeof(d), &v) == 0 && v.n_data.i16_data == -2);
    set_reg(&r, 1, 3, 2, FLOAT_TYPE, 1);
    pass &= check("float = 1.5", mb_master_extract(&r, &f0, d, sizeof(d), &v) == 0 && v.type == FLOAT_TYPE && v.n_data.float_data == 1.5f);
    set_reg(&r, 1, 3, 4, UINT32_TYPE, 1);
    pass &= check("uint32 = 65538", mb_master_extract(&r, &f0, d, sizeof(d), &v) == 0 && v.n_data.u32_data == 65538u);
    set_reg(&r, 1, 3, 0, UINT16_TYPE, 0.1f);
    pass &= check("ratio 0.1: type double, 25.8", mb_master_extract(&r, &f0, d, sizeof(d), &v) == 0 && v.type == DOUBLE_TYPE && near_eq(v.n_data.double_data, 258.0 * (double)0.1f));
    set_reg(&r, 1, 3, 2, FLOAT_TYPE, 2);
    pass &= check("float ratio 2 = 3.0, stays float", mb_master_extract(&r, &f0, d, sizeof(d), &v) == 0 && v.type == FLOAT_TYPE && v.n_data.float_data == 3.0f);
    set_reg(&r, 1, 3, 2, FLOAT_TYPE, 1);
    pass &= check("short data rejected", mb_master_extract(&r, &f0, d, 4, &v) < 0);
    set_reg(&r, 1, 3, 6, UINT16_TYPE, 1);
    pass &= check("point outside frame rejected", mb_master_extract(&r, &f0, d, sizeof(d), &v) < 0);
    pass &= check("NULL args", mb_master_extract(NULL, &f0, d, sizeof(d), &v) < 0);

    set_reg(&r, 1, 1, 0, BOOL_TYPE, 1);
    pass &= check("coil bit0 = 0", mb_master_extract(&r, &fb, bits, 1, &v) == 0 && v.type == BOOL_TYPE && v.n_data.bool_data == 0);
    set_reg(&r, 1, 1, 1, BOOL_TYPE, 1);
    pass &= check("coil bit1 = 1", mb_master_extract(&r, &fb, bits, 1, &v) == 0 && v.n_data.bool_data == 1);
    return pass;
}

static int test_read_frame(void)
{
    static const uint8_t req_exp[12] = { 0x01, 0x02, 0, 0, 0, 6, 1, 3, 0, 0, 0, 6 };
    uint8_t rsp[21] = { 0x01, 0x02, 0, 0, 0x00, 0x0F, 1, 3, 12,
                        0x01, 0x02, 0xFF, 0xFE, 0x3F, 0xC0, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02 };
    uint8_t req[12];
    uint8_t exc[9] = { 0x01, 0x02, 0, 0, 0, 3, 1, 0x83, 0x02 };
    int pass = 1;
    mb_poll_t f;
    const uint8_t *data = NULL;
    uint16_t dlen = 0;

    rt_kprintf("read frame:\n");
    memset(&f, 0, sizeof(f));
    f.unit = 1; f.func = 3; f.addr = 0; f.count = 6; f.points = 4;
    pass &= check("build read request bytes", mb_master_build_read(&f, 0x0102, req, sizeof(req)) == 12 && memcmp(req, req_exp, 12) == 0);
    pass &= check("build read: small buffer rejected", mb_master_build_read(&f, 1, req, 11) < 0);

    pass &= check("parse ok", mb_master_parse_read(&f, 0x0102, rsp, sizeof(rsp), &data, &dlen) == 0 && dlen == 12 && data == &rsp[9]);
    pass &= check("wrong tid -> -3", mb_master_parse_read(&f, 0x0103, rsp, sizeof(rsp), &data, &dlen) == -3);
    rsp[6] = 2;
    pass &= check("wrong unit -> -3", mb_master_parse_read(&f, 0x0102, rsp, sizeof(rsp), &data, &dlen) == -3);
    rsp[6] = 1; rsp[7] = 4;
    pass &= check("wrong func -> -3", mb_master_parse_read(&f, 0x0102, rsp, sizeof(rsp), &data, &dlen) == -3);
    rsp[7] = 3; rsp[8] = 10;
    pass &= check("wrong byte count -> -4", mb_master_parse_read(&f, 0x0102, rsp, sizeof(rsp), &data, &dlen) == -4);
    rsp[8] = 12; rsp[5] = 0x0E;
    pass &= check("wrong MBAP length -> -1", mb_master_parse_read(&f, 0x0102, rsp, sizeof(rsp), &data, &dlen) == -1);
    rsp[5] = 0x0F; rsp[3] = 1;
    pass &= check("protocol id not 0 -> -1", mb_master_parse_read(&f, 0x0102, rsp, sizeof(rsp), &data, &dlen) == -1);
    pass &= check("too short -> -1", mb_master_parse_read(&f, 0x0102, rsp, 8, &data, &dlen) == -1);
    pass &= check("exception -> -2", mb_master_parse_read(&f, 0x0102, exc, sizeof(exc), &data, &dlen) == -2);
    return pass;
}

static int test_write(void)
{
    static const uint8_t u16_exp[12] = { 0, 7, 0, 0, 0, 6, 1, 6, 0, 5, 0x01, 0x2C };
    static const uint8_t f32_exp[17] = { 0, 8, 0, 0, 0, 0x0B, 1, 0x10, 0, 5, 0, 2, 4, 0x3F, 0xC0, 0, 0 };
    static const uint8_t coil_exp[12] = { 0, 9, 0, 0, 0, 6, 1, 5, 0, 3, 0xFF, 0 };
    static const uint8_t coil_off[12] = { 0, 9, 0, 0, 0, 6, 1, 5, 0, 3, 0x00, 0 };
    static const uint8_t f32_rsp[12] = { 0, 8, 0, 0, 0, 6, 1, 0x10, 0, 5, 0, 2 };
    uint8_t rsp[12];
    uint8_t exc[9] = { 0, 8, 0, 0, 0, 3, 1, 0x90, 2 };
    int pass = 1, n;
    register_cfg_t r;
    uint8_t req16[17];

    rt_kprintf("write:\n");
    set_reg(&r, 1, 3, 5, UINT16_TYPE, 1);
    n = mb_master_build_write(&r, 300, 7, wbuf, sizeof(wbuf));
    pass &= check("uint16 300 -> func 6", n == 12 && memcmp(wbuf, u16_exp, 12) == 0);
    set_reg(&r, 1, 3, 5, UINT16_TYPE, 0.1f);
    n = mb_master_build_write(&r, 30.0, 7, wbuf, sizeof(wbuf));
    pass &= check("ratio 0.1: 30.0 -> raw 300", n == 12 && memcmp(wbuf, u16_exp, 12) == 0);
    set_reg(&r, 1, 3, 5, FLOAT_TYPE, 1);
    n = mb_master_build_write(&r, 1.5, 8, wbuf, sizeof(wbuf));
    pass &= check("float 1.5 -> func 0x10, 2 regs", n == 17 && memcmp(wbuf, f32_exp, 17) == 0);
    memcpy(req16, wbuf, 17);
    set_reg(&r, 1, 1, 3, BOOL_TYPE, 1);
    n = mb_master_build_write(&r, 1, 9, wbuf, sizeof(wbuf));
    pass &= check("coil on -> func 5, FF00", n == 12 && memcmp(wbuf, coil_exp, 12) == 0);
    n = mb_master_build_write(&r, 0, 9, wbuf, sizeof(wbuf));
    pass &= check("coil off -> func 5, 0000", n == 12 && memcmp(wbuf, coil_off, 12) == 0);

    set_reg(&r, 1, 4, 0, UINT16_TYPE, 1);
    pass &= check("input register is read only -> -2", mb_master_build_write(&r, 1, 1, wbuf, sizeof(wbuf)) == -2);
    set_reg(&r, 1, 2, 0, BOOL_TYPE, 1);
    pass &= check("discrete input is read only -> -2", mb_master_build_write(&r, 1, 1, wbuf, sizeof(wbuf)) == -2);
    set_reg(&r, 1, 3, 0, UINT16_TYPE, 1);
    pass &= check("70000 out of uint16 -> -3", mb_master_build_write(&r, 70000, 1, wbuf, sizeof(wbuf)) == -3);
    pass &= check("-1 out of uint16 -> -3", mb_master_build_write(&r, -1, 1, wbuf, sizeof(wbuf)) == -3);
    set_reg(&r, 1, 3, 0, INT16_TYPE, 1);
    n = mb_master_build_write(&r, -2, 1, wbuf, sizeof(wbuf));
    pass &= check("int16 -2 -> FFFE", n == 12 && wbuf[10] == 0xFF && wbuf[11] == 0xFE);
    set_reg(&r, 1, 3, 0, UINT8_TYPE, 1);
    pass &= check("unsupported type -> -1", mb_master_build_write(&r, 1, 1, wbuf, sizeof(wbuf)) == -1);
    set_reg(&r, 1, 3, 0, UINT16_TYPE, 1);
    pass &= check("small buffer -> -1", mb_master_build_write(&r, 1, 1, wbuf, 11) == -1);

    /* 写应答：功能码 0x10 的应答长度字段和请求不同，旧代码比较前 12 字节会总判失败 */
    pass &= check("0x10 response ok", mb_master_parse_write(req16, f32_rsp, 12) == 0);
    memcpy(rsp, f32_rsp, 12);
    rsp[9] = 6;
    pass &= check("echo address mismatch -> -4", mb_master_parse_write(req16, rsp, 12) == -4);
    memcpy(rsp, f32_rsp, 12);
    rsp[1] = 9;
    pass &= check("tid mismatch -> -3", mb_master_parse_write(req16, rsp, 12) == -3);
    pass &= check("exception -> -2", mb_master_parse_write(req16, exc, sizeof(exc)) == -2);
    pass &= check("too short -> -1", mb_master_parse_write(req16, f32_rsp, 8) == -1);
    pass &= check("0x05 echo ok", mb_master_parse_write(coil_exp, coil_exp, 12) == 0);
    return pass;
}

static void rtu_crc(uint8_t *buf, int len)
{
    uint16_t crc = calculate_crc(buf, (uint16_t)(len - 2));

    buf[len - 2] = (uint8_t)crc;
    buf[len - 1] = (uint8_t)(crc >> 8);
}

static int test_rtu(void)
{
    mb_poll_t f = { 1, MB_READ_HOLDING_REGISTERS, 0x0010, 3, 0, 3 };
    mb_poll_t fc = { 1, MB_READ_COILS, 0x0001, 10, 0, 10 };
    uint8_t req[MB_MASTER_REQ_SIZE];
    uint8_t rsp[16];
    uint8_t wr[MB_MASTER_WRITE_SIZE];
    const uint8_t *data = NULL;
    uint16_t dlen = 0;
    register_cfg_t r;
    int pass = 1, n;

    rt_kprintf("rtu frames:\n");
    n = mb_master_build_read_rtu(&f, req, sizeof(req));
    pass &= check("rtu read request: 8 bytes, unit/func/addr/count", n == 8 && req[0] == 1 && req[1] == 3 && req[2] == 0 && req[3] == 0x10 && req[4] == 0 && req[5] == 3);
    pass &= check("rtu read request crc", calculate_crc(req, 6) == (uint16_t)(req[6] | (req[7] << 8)));
    pass &= check("rtu read request: small buffer rejected", mb_master_build_read_rtu(&f, req, 7) < 0);

    /* 应答：站号 1、功能码 3、6 字节数据 */
    rsp[0] = 1; rsp[1] = 3; rsp[2] = 6;
    rsp[3] = 0x01; rsp[4] = 0x02; rsp[5] = 0xFF; rsp[6] = 0xFE; rsp[7] = 0x3F; rsp[8] = 0xC0;
    rtu_crc(rsp, 11);
    pass &= check("rtu parse read ok", mb_master_parse_read_rtu(&f, rsp, 11, &data, &dlen) == 0 && dlen == 6 && data == &rsp[3]);
    rsp[5] ^= 0x01;
    pass &= check("rtu corrupted data -> crc error -1", mb_master_parse_read_rtu(&f, rsp, 11, &data, &dlen) == -1);
    rsp[5] ^= 0x01;
    pass &= check("rtu too short -> -1", mb_master_parse_read_rtu(&f, rsp, 4, &data, &dlen) == -1);
    rsp[0] = 2; rtu_crc(rsp, 11);
    pass &= check("rtu wrong unit -> -3", mb_master_parse_read_rtu(&f, rsp, 11, &data, &dlen) == -3);
    rsp[0] = 1; rsp[1] = 4; rtu_crc(rsp, 11);
    pass &= check("rtu wrong func -> -3", mb_master_parse_read_rtu(&f, rsp, 11, &data, &dlen) == -3);
    rsp[1] = 3; rsp[2] = 4; rtu_crc(rsp, 11);
    pass &= check("rtu byte count mismatch -> -4", mb_master_parse_read_rtu(&f, rsp, 11, &data, &dlen) == -4);
    rsp[2] = 6; rtu_crc(rsp, 11);
    rsp[0] = 1; rsp[1] = 0x83; rsp[2] = 2; rtu_crc(rsp, 5);
    pass &= check("rtu exception 0x83/02 -> -2", mb_master_parse_read_rtu(&f, rsp, 5, &data, &dlen) == -2);

    /* 线圈：10 位 = 2 字节 */
    rsp[0] = 1; rsp[1] = 1; rsp[2] = 2; rsp[3] = 0xA5; rsp[4] = 0x02;
    rtu_crc(rsp, 7);
    pass &= check("rtu coils: 2 data bytes", mb_master_parse_read_rtu(&fc, rsp, 7, &data, &dlen) == 0 && dlen == 2);

    /* 写：0x06 单寄存器、0x10 双寄存器、0x05 线圈 */
    set_reg(&r, 1, MB_READ_HOLDING_REGISTERS, 0x0020, UINT16_TYPE, 1.0f);
    n = mb_master_build_write_rtu(&r, 300, wr, sizeof(wr));
    pass &= check("rtu write 0x06 bytes", n == 8 && wr[0] == 1 && wr[1] == 6 && wr[2] == 0 && wr[3] == 0x20 && wr[4] == 0x01 && wr[5] == 0x2C);
    pass &= check("rtu write 0x06 crc", calculate_crc(wr, 6) == (uint16_t)(wr[6] | (wr[7] << 8)));
    memcpy(rsp, wr, 8);
    pass &= check("rtu write echo ok", mb_master_parse_write_rtu(wr, rsp, 8) == 0);
    rsp[5] ^= 0x01; rtu_crc(rsp, 8);
    pass &= check("rtu write echo value differs -> -4", mb_master_parse_write_rtu(wr, rsp, 8) == -4);
    memcpy(rsp, wr, 8); rsp[7] ^= 0xFF;
    pass &= check("rtu write bad crc -> -1", mb_master_parse_write_rtu(wr, rsp, 8) == -1);
    rsp[0] = 1; rsp[1] = 0x86; rsp[2] = 2; rtu_crc(rsp, 5);
    pass &= check("rtu write exception -> -2", mb_master_parse_write_rtu(wr, rsp, 5) == -2);
    memcpy(rsp, wr, 8); rsp[0] = 3; rtu_crc(rsp, 8);
    pass &= check("rtu write wrong unit -> -3", mb_master_parse_write_rtu(wr, rsp, 8) == -3);

    set_reg(&r, 1, MB_READ_HOLDING_REGISTERS, 0x0030, FLOAT_TYPE, 1.0f);
    n = mb_master_build_write_rtu(&r, 1.5, wr, sizeof(wr));
    pass &= check("rtu write 0x10 float: 13 bytes", n == 13 && wr[1] == 0x10 && wr[5] == 2 && wr[6] == 4);
    {
        uint8_t ack[8] = { 1, 0x10, 0x00, 0x30, 0x00, 0x02, 0, 0 };

        rtu_crc(ack, 8);
        pass &= check("rtu write 0x10 ack (addr, count) ok", mb_master_parse_write_rtu(wr, ack, 8) == 0);
    }
    set_reg(&r, 1, MB_READ_COILS, 0x0004, BOOL_TYPE, 1.0f);
    n = mb_master_build_write_rtu(&r, 1, wr, sizeof(wr));
    pass &= check("rtu write 0x05 coil on", n == 8 && wr[1] == 5 && wr[4] == 0xFF && wr[5] == 0x00);
    set_reg(&r, 1, MB_READ_INPUT_REGISTERS, 0x0004, UINT16_TYPE, 1.0f);
    pass &= check("rtu write to read-only func rejected", mb_master_build_write_rtu(&r, 1, wr, sizeof(wr)) < 0);
    set_reg(&r, 1, MB_READ_HOLDING_REGISTERS, 0x0004, UINT16_TYPE, 1.0f);
    pass &= check("rtu write value out of range rejected", mb_master_build_write_rtu(&r, 70000, wr, sizeof(wr)) < 0);
    pass &= check("rtu write small buffer rejected", mb_master_build_write_rtu(&r, 1, wr, 8) < 0);
    return pass;
}

static void mb_master_test(int argc, char **argv)
{
    int pass = 1;

    (void)argc;
    (void)argv;
    regs = (register_cfg_t *)rt_malloc(sizeof(register_cfg_t) * MAX_REG_NUM);
    if(regs == NULL)
    {
        rt_kprintf("mb_master_test: no memory\n");
        return;
    }
    pass &= test_plan();
    pass &= test_extract();
    pass &= test_read_frame();
    pass &= test_write();
    pass &= test_rtu();
    rt_free(regs);
    regs = NULL;
    rt_kprintf("mb_master_test: %s\n", pass ? "ALL PASS" : "FAILED");
}
MSH_CMD_EXPORT(mb_master_test, Modbus master logic self test);

#endif /* ENABLE_SELF_TEST */
