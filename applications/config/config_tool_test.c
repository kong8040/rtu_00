
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST

#include "common/crc.h"
#include "sys/sys_time.h"
#include "config_tool.h"

/*
 * config_tool 协议的板上自测，命令：
 *   cfgtool_test            全部检查，只改暂存区，结束时恢复，不写 Flash（只有 COMMIT 的合法用例会写一次，
 *                           内容等于当前配置）
 *   cfgtool_test restore    额外执行一次 RESTORE_DEFAULT，会把默认值写进 cfg 分区
 */
#define TEST_IP     "192.168.1.100"

static uint8_t *req;        /* 请求帧缓冲，用 malloc，测试结束释放，不占常驻 RAM */
static uint8_t *rsp;        /* 应答缓冲 */
#define REQ_SIZE    1100
#define RSP_SIZE    (CFG_TOOL_MAX_REPLY + 16)

static int check(const char *name, int ok)
{
    rt_kprintf("  %-52s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static void put_crc(uint8_t *f, uint16_t n)
{
    uint16_t crc = calculate_crc(f, n);

    f[n] = (uint8_t)crc;
    f[n + 1] = (uint8_t)(crc >> 8);
    f[n + 2] = '*';
}

static uint16_t build(uint8_t cmd, uint8_t arg, const void *data, uint16_t dlen)
{
    memset(req, 0, 6);
    req[0] = '#';
    req[CMD] = cmd;
    req[ARG] = arg;
    if(dlen > 0)
    {
        memcpy(&req[DATA], data, dlen);
    }
    put_crc(req, (uint16_t)(CFG_TOOL_HEADER + dlen));
    return (uint16_t)(CFG_TOOL_OVERHEAD + dlen);
}

static int xchg(uint8_t cmd, uint8_t arg, const void *data, uint16_t dlen)
{
    uint16_t len = build(cmd, arg, data, dlen);

    memset(rsp, 0xEE, RSP_SIZE);
    return handle_config_tool(req, len, rsp, RSP_SIZE, TEST_IP);
}

/* 应答是完整合法的帧：起止符、CRC、CMD 回显 */
static int frame_ok(int n, uint8_t cmd)
{
    return n >= CFG_TOOL_OVERHEAD && rsp[0] == '#' && rsp[n - 1] == '*' &&
           rsp[CMD] == cmd &&
           calculate_crc(rsp, (uint16_t)(n - 3)) == (uint16_t)(rsp[n - 3] | (rsp[n - 2] << 8));
}
static int is_ok(int n, uint8_t cmd)
{
    return frame_ok(n, cmd) && rsp[STATUS] == 0;
}
static int is_err(int n, uint8_t cmd, uint16_t code)
{
    return frame_ok(n, cmd) && rsp[STATUS] == 0xFF &&
           (uint16_t)(rsp[ERRCODE] | (rsp[ERRCODE + 1] << 8)) == code;
}

static int test_info(void)
{
    broadcast_reply_t b;
    connect_reply_t c;
    int n, pass = 1;

    n = xchg(BROADCAST_CMD, 0, NULL, 0);
    pass &= check("broadcast reply", is_ok(n, BROADCAST_CMD) && n == CFG_TOOL_OVERHEAD + (int)sizeof(b));
    memcpy(&b, &rsp[DATA], sizeof(b));
    pass &= check("broadcast carries ip and device name",
                  strcmp(b.ip, TEST_IP) == 0 && strcmp(b.device_name, machine_cfg.device_name) == 0);

    n = handle_config_tool(req, build(BROADCAST_CMD, 0, NULL, 0), rsp, RSP_SIZE, NULL);
    memcpy(&b, &rsp[DATA], sizeof(b));
    pass &= check("broadcast without ip gives an empty string", is_ok(n, BROADCAST_CMD) && b.ip[0] == '\0');

    n = xchg(CONNECT_CMD, 0, NULL, 0);
    memcpy(&c, &rsp[DATA], sizeof(c));
    pass &= check("connect carries version, cfg ver and length",
                  is_ok(n, CONNECT_CMD) && c.version_code == version_code &&
                  c.cfg_ver == CFG_VER && c.cfg_len == config_blob_size() &&
                  strcmp(c.device_model, machine_cfg.device_model) == 0);
    return pass;
}

static int test_read(void)
{
    uint8_t expect[CFG_TOOL_CHUNK];
    uint32_t size = config_blob_size(), off;
    int n, pass = 1, chunks = 0, same = 1;
    rw_req_t r;

    for(off = 0; off < size; off += CFG_TOOL_CHUNK)
    {
        uint16_t len = (uint16_t)((size - off > CFG_TOOL_CHUNK) ? CFG_TOOL_CHUNK : size - off);

        r.offset = (uint16_t)off;
        r.len = len;
        n = xchg(READ_CMD, 0, &r, sizeof(r));
        config_blob_read(off, expect, len);
        if(!is_ok(n, READ_CMD) || n != (int)(CFG_TOOL_OVERHEAD + sizeof(r) + len) ||
           memcmp(&rsp[DATA], &r, sizeof(r)) != 0 ||
           memcmp(&rsp[DATA + sizeof(r)], expect, len) != 0)
        {
            same = 0;
        }
        chunks++;
    }
    pass &= check("read the whole blob chunk by chunk", same && chunks == (int)((size + CFG_TOOL_CHUNK - 1) / CFG_TOOL_CHUNK));

    r.offset = 0; r.len = 0;
    pass &= check("read len 0 rejected", is_err(xchg(READ_CMD, 0, &r, 4), READ_CMD, CFG_TOOL_ERR_RANGE));
    r.len = CFG_TOOL_CHUNK + 1;
    pass &= check("read len over the chunk limit rejected", is_err(xchg(READ_CMD, 0, &r, 4), READ_CMD, CFG_TOOL_ERR_RANGE));
    r.offset = (uint16_t)(size - 10); r.len = 20;
    pass &= check("read past the end rejected", is_err(xchg(READ_CMD, 0, &r, 4), READ_CMD, CFG_TOOL_ERR_RANGE));
    r.offset = (uint16_t)size; r.len = 1;
    pass &= check("read at offset == size rejected", is_err(xchg(READ_CMD, 0, &r, 4), READ_CMD, CFG_TOOL_ERR_RANGE));
    r.offset = 0xFFFF; r.len = 512;
    pass &= check("read with offset near 65535 rejected", is_err(xchg(READ_CMD, 0, &r, 4), READ_CMD, CFG_TOOL_ERR_RANGE));
    pass &= check("read with 2 data bytes rejected", is_err(xchg(READ_CMD, 0, &r, 2), READ_CMD, CFG_TOOL_ERR_LENGTH));
    pass &= check("read with no data rejected", is_err(xchg(READ_CMD, 0, NULL, 0), READ_CMD, CFG_TOOL_ERR_LENGTH));
    {
        uint8_t pad[8];

        memset(pad, 0, sizeof(pad));
        pad[2] = 8;     /* offset 0, len 8，后面多出 4 个字节 */
        pass &= check("read with extra data rejected", is_err(xchg(READ_CMD, 0, pad, 8), READ_CMD, CFG_TOOL_ERR_LENGTH));
    }

    /* 应答缓冲不够放一整个块：不能越界写，要回错误 */
    r.offset = 0; r.len = CFG_TOOL_CHUNK;
    n = handle_config_tool(req, build(READ_CMD, 0, &r, 4), rsp, 100, TEST_IP);
    pass &= check("small reply buffer gives an error, no overflow", n > 0 && n <= 100 && rsp[STATUS] == 0xFF &&
                  (rsp[ERRCODE] | (rsp[ERRCODE + 1] << 8)) == CFG_TOOL_ERR_REPLY_SIZE && rsp[100] == 0xEE);
    pass &= check("reply buffer below the minimum frame",
                  handle_config_tool(req, build(READ_CMD, 0, &r, 4), rsp, 8, TEST_IP) == CFG_TOOL_DROP_BUFFER);
    return pass;
}

static int test_frames(void)
{
    uint16_t len = build(CONNECT_CMD, 0, NULL, 0);
    uint8_t zeros[64];
    int pass = 1;

    memset(zeros, 0, sizeof(zeros));

    pass &= check("frame shorter than 9 bytes dropped", handle_config_tool(req, 8, rsp, RSP_SIZE, TEST_IP) == CFG_TOOL_DROP_FRAME);
    pass &= check("frame of length 0 dropped", handle_config_tool(req, 0, rsp, RSP_SIZE, TEST_IP) == CFG_TOOL_DROP_FRAME);
    req[0] = '!';
    pass &= check("wrong start byte dropped", handle_config_tool(req, len, rsp, RSP_SIZE, TEST_IP) == CFG_TOOL_DROP_FRAME);
    len = build(CONNECT_CMD, 0, NULL, 0);
    req[len - 1] = '#';
    pass &= check("wrong end byte dropped", handle_config_tool(req, len, rsp, RSP_SIZE, TEST_IP) == CFG_TOOL_DROP_FRAME);
    len = build(CONNECT_CMD, 0, NULL, 0);
    req[len - 3] ^= 0x01;
    pass &= check("bad crc dropped", handle_config_tool(req, len, rsp, RSP_SIZE, TEST_IP) == CFG_TOOL_DROP_CRC);
    len = build(CONNECT_CMD, 0, NULL, 0);
    pass &= check("truncated frame dropped", handle_config_tool(req, (uint16_t)(len - 1), rsp, RSP_SIZE, TEST_IP) < 0);
    pass &= check("unknown command rejected", is_err(xchg(99, 0, NULL, 0), 99, CFG_TOOL_ERR_UNSUPPORTED));
    pass &= check("upgrade is rejected for now", is_err(xchg(UPGRADE, 0, zeros, 64), UPGRADE, CFG_TOOL_ERR_UNSUPPORTED));
    pass &= check("restart is acknowledged without data", is_ok(xchg(RESTART, 0, NULL, 0), RESTART));
    return pass;
}

/* 写入、回读，再整体放弃修改 */
static int test_write(void)
{
    uint8_t buf[CFG_TOOL_CHUNK + 8], back[16], keep[16];
    const uint16_t off = (uint16_t)offsetof(config_blob_t, machine_cfg.device_name);
    rw_req_t r;
    int n, pass = 1;

    config_blob_read(off, keep, sizeof(keep));
    r.offset = off; r.len = 8;
    memcpy(buf, &r, 4);
    memcpy(buf + 4, "TOOLTEST", 8);
    n = xchg(WRITE_CMD, 0, buf, 12);
    pass &= check("write a chunk to the staging area", is_ok(n, WRITE_CMD) && memcmp(&rsp[DATA], &r, 4) == 0 && n == CFG_TOOL_OVERHEAD + 4);
    n = (config_blob_read(off, back, 8) == 0 && memcmp(back, "TOOLTEST", 8) == 0);
    pass &= check("the written bytes are in the staging area", n);
    pass &= check("running config is not changed by a write", strncmp(machine_cfg.device_name, "TOOLTEST", 8) != 0);

    r.len = 8;
    memcpy(buf, &r, 4);
    pass &= check("write with short data rejected", is_err(xchg(WRITE_CMD, 0, buf, 4 + 5), WRITE_CMD, CFG_TOOL_ERR_LENGTH));
    pass &= check("write with long data rejected", is_err(xchg(WRITE_CMD, 0, buf, 4 + 9), WRITE_CMD, CFG_TOOL_ERR_LENGTH));
    r.offset = (uint16_t)(config_blob_size() - 4); r.len = 8;
    memcpy(buf, &r, 4);
    pass &= check("write past the end rejected", is_err(xchg(WRITE_CMD, 0, buf, 4 + 8), WRITE_CMD, CFG_TOOL_ERR_RANGE));
    r.offset = 0; r.len = 0;
    memcpy(buf, &r, 4);
    pass &= check("write len 0 rejected", is_err(xchg(WRITE_CMD, 0, buf, 4), WRITE_CMD, CFG_TOOL_ERR_RANGE));
    r.offset = 0; r.len = CFG_TOOL_CHUNK + 1;
    memcpy(buf, &r, 4);
    pass &= check("write len over the chunk limit rejected", is_err(xchg(WRITE_CMD, 0, buf, 4 + CFG_TOOL_CHUNK + 1), WRITE_CMD, CFG_TOOL_ERR_RANGE));

    config_blob_reload();
    n = (config_blob_read(off, back, 8) == 0 && memcmp(back, keep, 8) == 0);
    pass &= check("reload drops the uncommitted write", n);
    return pass;
}

static int test_commit(void)
{
    uint8_t buf[8];
    const uint16_t off = (uint16_t)offsetof(config_blob_t, mqtt_cfg.upload_cycle);
    rw_req_t r;
    int n, pass = 1;
    int zero = 0;

    /* upload_cycle = 0 是非法值（段号 8），提交必须被拒绝，Flash 不能被写 */
    r.offset = off; r.len = 4;
    memcpy(buf, &r, 4);
    memcpy(buf + 4, &zero, 4);
    pass &= check("write upload_cycle = 0", is_ok(xchg(WRITE_CMD, 0, buf, 8), WRITE_CMD));
    n = xchg(COMMIT_CMD, 0, NULL, 0);
    pass &= check("commit rejects it with the section number", is_err(n, COMMIT_CMD, CFG_TOOL_ERR_VALIDATE | 8));

    config_blob_reload();
    n = xchg(COMMIT_CMD, 0, NULL, 0);
    pass &= check("commit of valid staging succeeds", is_ok(n, COMMIT_CMD) && n == CFG_TOOL_OVERHEAD);
    return pass;
}

static int test_time(void)
{
    calibration_time_data_t c;
    struct tm t0, t1;
    int pass = 1, dt;

    if(sys_time_get(&t0) != SYS_TIME_OK)
    {
        rt_kprintf("  time is not set, skip calibration checks\n");
        return 1;
    }
    memset(&c, 0, sizeof(c));
    c.year = (uint16_t)(t0.tm_year + 1900);
    c.month = (uint8_t)(t0.tm_mon + 1);
    c.day = (uint8_t)t0.tm_mday;
    c.hour = (uint8_t)t0.tm_hour;
    c.minute = (uint8_t)t0.tm_min;
    c.second = (uint8_t)t0.tm_sec;
    pass &= check("calibration with the current time", is_ok(xchg(CALIBRATION_TIME, 0, &c, sizeof(c)), CALIBRATION_TIME));
    sys_time_get(&t1);
    dt = (t1.tm_hour * 3600 + t1.tm_min * 60 + t1.tm_sec) - (t0.tm_hour * 3600 + t0.tm_min * 60 + t0.tm_sec);
    pass &= check("the clock reads back the same time", t1.tm_year == t0.tm_year && t1.tm_mday == t0.tm_mday && dt >= 0 && dt <= 3);

    c.month = 13;
    pass &= check("month 13 rejected", is_err(xchg(CALIBRATION_TIME, 0, &c, sizeof(c)), CALIBRATION_TIME, CFG_TOOL_ERR_TIME));
    pass &= check("short calibration data rejected", is_err(xchg(CALIBRATION_TIME, 0, &c, 3), CALIBRATION_TIME, CFG_TOOL_ERR_LENGTH));
    return pass;
}

int cfgtool_test(int argc, char **argv)
{
    int pass = 1;

    req = (uint8_t *)malloc(REQ_SIZE);
    rsp = (uint8_t *)malloc(RSP_SIZE);
    if(req == NULL || rsp == NULL)
    {
        rt_kprintf("out of memory\n");
        free(req);
        free(rsp);
        return -1;
    }

    rt_kprintf("info:\n");
    pass &= test_info();
    rt_kprintf("read:\n");
    pass &= test_read();
    rt_kprintf("frames:\n");
    pass &= test_frames();
    rt_kprintf("write:\n");
    pass &= test_write();
    rt_kprintf("commit:\n");
    pass &= test_commit();
    rt_kprintf("time:\n");
    pass &= test_time();

    if(argc > 1 && strcmp(argv[1], "restore") == 0)
    {
        config_blob_t *d = (config_blob_t *)malloc(sizeof(config_blob_t));
        uint8_t chunk[CFG_TOOL_CHUNK];

        rt_kprintf("restore default:\n");
        pass &= check("restore default succeeds", is_ok(xchg(RESTORE_DEFAULT, 0, NULL, 0), RESTORE_DEFAULT));
        if(d != NULL)
        {
            config_default(d);
            config_validate(d);
            config_blob_read(0, chunk, CFG_TOOL_CHUNK);
            pass &= check("staging equals the default config", memcmp(chunk, d, CFG_TOOL_CHUNK) == 0);
            free(d);
        }
    }
    free(req);
    free(rsp);
    rt_kprintf("cfgtool_test: %s\n", pass ? "ALL PASS" : "FAILED");
    return pass ? 0 : -1;
}
MSH_CMD_EXPORT(cfgtool_test, config tool protocol self-test: cfgtool_test [restore]);

/*
 * 联调用的控制台桥：把上位机真实的请求帧喂给 handle_config_tool，应答以十六进制打印。
 * udp_bll、serial_port_bll 还没有迁移，控制台又限制一行 80 个字符（FINSH_CMD_SIZE），
 * 所以分段输入：
 *   cfgtool_hex clr            清空缓冲
 *   cfgtool_hex add <hex>      追加一段（每段最多 60 个十六进制字符）
 *   cfgtool_hex run            处理整帧，输出 "RSP <hex>" 或 "DROP <code>"
 */
static uint8_t hex_buf[CFG_TOOL_MAX_REPLY + 16];
static int hex_len;

static int hex_digit(char c)
{
    if(c >= '0' && c <= '9') return c - '0';
    if(c >= 'a' && c <= 'f') return c - 'a' + 10;
    if(c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int cfgtool_hex(int argc, char **argv)
{
    uint8_t *outbuf;
    int i, r;

    if(argc >= 2 && strcmp(argv[1], "clr") == 0)
    {
        hex_len = 0;
        rt_kprintf("OK\n");
        return 0;
    }
    if(argc >= 3 && strcmp(argv[1], "add") == 0)
    {
        const char *s = argv[2];

        while(hex_digit(s[0]) >= 0 && hex_digit(s[1]) >= 0 && hex_len < (int)sizeof(hex_buf))
        {
            hex_buf[hex_len++] = (uint8_t)(hex_digit(s[0]) * 16 + hex_digit(s[1]));
            s += 2;
        }
        rt_kprintf("OK %d\n", hex_len);
        return 0;
    }
    if(argc >= 2 && strcmp(argv[1], "run") == 0)
    {
        outbuf = (uint8_t *)malloc(CFG_TOOL_MAX_REPLY + 16);
        if(outbuf == NULL)
        {
            return -1;
        }
        r = handle_config_tool(hex_buf, (uint16_t)hex_len, outbuf, CFG_TOOL_MAX_REPLY + 16, "192.168.1.100");
        if(r < 0)
        {
            rt_kprintf("DROP %d\n", r);
        }
        else
        {
            rt_kprintf("RSP ");
            for(i = 0; i < r; i++)
            {
                rt_kprintf("%02X", outbuf[i]);
            }
            rt_kprintf("\n");
        }
        free(outbuf);
        hex_len = 0;
        return 0;
    }
    rt_kprintf("usage: cfgtool_hex clr | add <hex> | run\n");
    return -1;
}
MSH_CMD_EXPORT(cfgtool_hex, config tool console bridge: cfgtool_hex clr|add <hex>|run);

#endif /* ENABLE_SELF_TEST */
