
#include <stdlib.h>
#include <string.h>

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST
#include <fal.h>

#include "config_store.h"
#include "config.h"

/*
 * 配置模块的板上自测。
 *   cfg_test          存储层、校验、暂存区读写的自测，破坏性测试只用 other 分区，
 *                     不会改动真实的 cfg/opt 配置
 *   cfg_test commit   额外把当前暂存区提交到 cfg 分区（内容等于运行配置）
 *   cfg_opt           显示 opt 里的硬件选项
 *   cfg_opt <di> <do> <ai> [serial]   设置路数并写入 opt 分区，重启后生效
 */

#define TEST_PART   "other"
#define TEST_MAGIC  0x54455354
#define TEST_LEN    300

static int check(const char *name, int ok)
{
    rt_kprintf("  %-44s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static int store_test(void)
{
    static uint8_t out[TEST_LEN];
    uint8_t in[TEST_LEN];
    uint32_t seq = 0;
    uint8_t zero = 0;
    const struct fal_partition *part = fal_partition_find(TEST_PART);
    int pass = 1;

    if(part == NULL)
    {
        rt_kprintf("  partition %s not found\n", TEST_PART);
        return 0;
    }
    memset(in, 0xA5, sizeof(in));

    pass &= check("save", cfg_store_save(TEST_PART, TEST_MAGIC, 1, in, TEST_LEN, 7) == CFG_STORE_OK);
    memset(out, 0, sizeof(out));
    pass &= check("load returns same data and seq",
                  cfg_store_load(TEST_PART, TEST_MAGIC, 1, out, TEST_LEN, &seq) == CFG_STORE_OK &&
                  memcmp(in, out, TEST_LEN) == 0 && seq == 7);
    pass &= check("wrong version rejected",
                  cfg_store_load(TEST_PART, TEST_MAGIC, 2, out, TEST_LEN, NULL) == CFG_STORE_ERR_VER);
    pass &= check("wrong length rejected",
                  cfg_store_load(TEST_PART, TEST_MAGIC, 1, out, TEST_LEN - 1, NULL) == CFG_STORE_ERR_HEADER);
    pass &= check("wrong magic rejected",
                  cfg_store_load(TEST_PART, TEST_MAGIC + 1, 1, out, TEST_LEN, NULL) == CFG_STORE_ERR_HEADER);

    /* NOR Flash 只能把 1 写成 0，写 0x00 一定合法，用来模拟位翻转 */
    fal_partition_write(part, sizeof(cfg_header_t) + 10, &zero, 1);
    pass &= check("corrupted payload detected by CRC",
                  cfg_store_load(TEST_PART, TEST_MAGIC, 1, out, TEST_LEN, NULL) == CFG_STORE_ERR_CRC);

    pass &= check("save again after corruption",
                  cfg_store_save(TEST_PART, TEST_MAGIC, 1, in, TEST_LEN, 8) == CFG_STORE_OK);
    {
        uint32_t zero32 = 0;
        fal_partition_write(part, 0, (const uint8_t *)&zero32, sizeof(zero32));
    }
    pass &= check("destroyed header detected",
                  cfg_store_load(TEST_PART, TEST_MAGIC, 1, out, TEST_LEN, NULL) == CFG_STORE_ERR_HEADER);

    fal_partition_erase(part, 0, 4096);
    pass &= check("blank partition rejected",
                  cfg_store_load(TEST_PART, TEST_MAGIC, 1, out, TEST_LEN, NULL) == CFG_STORE_ERR_HEADER);
    pass &= check("missing partition",
                  cfg_store_load("no_such_part", TEST_MAGIC, 1, out, TEST_LEN, NULL) == CFG_STORE_ERR_PART);
    pass &= check("too large for partition",
                  cfg_store_save("opt", TEST_MAGIC, 1, out, 60000, 1) == CFG_STORE_ERR_ARG);
    return pass;
}

static int validate_test(void)
{
    /* config_blob_t 有 6824 字节，用堆临时申请，不占静态内存（堆很紧，见 fix-log 第 18 节） */
    config_blob_t *b = (config_blob_t *)rt_malloc(sizeof(config_blob_t));
    uint8_t raw = 2;
    option_t o;
    int pass = 1;

    if(b == NULL)
    {
        rt_kprintf("  validate_test: no memory\n");
        return 0;
    }
    config_default(b);
    pass &= check("default config is valid", config_validate(b) == 0);
    pass &= check("default edge is FALLING", b->di_cfg.edge_trigger == FALLING && b->di_cfg.anti_shake_time == 10);

    b->serial_port_cfg[0].baud_rate = 0;
    pass &= check("baud rate 0 rejected", config_validate(b) == -1);
    config_default(b);

    b->mqtt_cfg.upload_cycle = 0;
    pass &= check("upload cycle 0 rejected", config_validate(b) == -8);
    config_default(b);

    memset(b->machine_cfg.device_name, 'x', sizeof(b->machine_cfg.device_name));
    pass &= check("missing terminator is fixed",
                  config_validate(b) == 0 &&
                  b->machine_cfg.device_name[sizeof(b->machine_cfg.device_name) - 1] == '\0');
    config_default(b);

    memcpy(&b->di_cfg.pulse_mode, &raw, 1);
    pass &= check("bool 2 is normalised to 1", config_validate(b) == 0 && b->di_cfg.pulse_mode == true);
    config_default(b);

    b->mb_serial_cfg[0].mode = 2;
    pass &= check("serial mode 2 (removed transparent mode) rejected", config_validate(b) == -7);
    b->mb_serial_cfg[0].mode = MASTER_MODE;
    pass &= check("serial master mode accepted", config_validate(b) == 0);
    rt_free(b);

    option_default(&o);
    pass &= check("default option is valid", option_validate(&o) == 0);
    o.di_num = 33;
    pass &= check("33 DI rejected", option_validate(&o) == -2);
    option_default(&o);
    o.ai_num = 32;
    pass &= check("32 AI accepted", option_validate(&o) == 0);
    return pass;
}

static int blob_test(void)
{
    uint8_t b[4];
    uint32_t size = config_blob_size();
    int pass = 1;

    pass &= check("size matches struct", size == sizeof(config_blob_t));
    pass &= check("read last byte", config_blob_read(size - 1, b, 1) == 0);
    pass &= check("read past end rejected", config_blob_read(size - 1, b, 2) == -1);
    pass &= check("offset == size, len 0 ok", config_blob_read(size, b, 0) == 0);
    pass &= check("offset overflow rejected", config_blob_read(0xFFFFFFFFu, b, 2) == -1);
    pass &= check("write past end rejected", config_blob_write(size, b, 1) == -1);
    pass &= check("NULL buffer rejected", config_blob_read(0, NULL, 1) == -1);

    /* 写入再读回，然后放弃修改 */
    {
        uint8_t w[4] = {1, 2, 3, 4}, r[4] = {0};
        pass &= check("write then read back",
                      config_blob_write(8, w, 4) == 0 && config_blob_read(8, r, 4) == 0 &&
                      memcmp(w, r, 4) == 0);
    }
    config_blob_reload();
    return pass;
}

int cfg_test(int argc, char **argv)
{
    int pass = 1;

    rt_kprintf("store:\n");
    pass &= store_test();
    rt_kprintf("validate:\n");
    pass &= validate_test();
    rt_kprintf("blob:\n");
    pass &= blob_test();

    if(argc > 1 && strcmp(argv[1], "commit") == 0)
    {
        rt_kprintf("commit:\n");
        pass &= check("commit staging to cfg", config_blob_commit() == 0);
    }
    rt_kprintf("cfg_test: %s (blob=%u, option=%u bytes)\n", pass ? "ALL PASS" : "FAILED",
               (unsigned)sizeof(config_blob_t), (unsigned)sizeof(option_t));
    return pass ? 0 : -1;
}
MSH_CMD_EXPORT(cfg_test, config self-test: cfg_test [commit]);

/* main 里还没有调用 config_init，这里提供手动入口，并可模拟 cfg 分区故障 */
int cfg_init(int argc, char **argv)
{
    const struct fal_partition *part = fal_partition_find("cfg");
    int ret;

    if(argc > 1 && part != NULL)
    {
        if(strcmp(argv[1], "wipe") == 0)
        {
            fal_partition_erase(part, 0, 4096);
            rt_kprintf("cfg header erased\n");
        }
        else if(strcmp(argv[1], "corrupt") == 0)
        {
            /* 把负载第 0 字节（device_name[0]）清零，模拟 Flash 位错误 */
            uint8_t b = 0;
            fal_partition_read(part, sizeof(cfg_header_t), &b, 1);
            if(b == 0)
            {
                rt_kprintf("payload byte 0 is already 0, nothing corrupted\n");
            }
            b = 0;
            fal_partition_write(part, sizeof(cfg_header_t), &b, 1);
            rt_kprintf("cfg payload corrupted\n");
        }
    }

    ret = config_init();
    rt_kprintf("config_init = %d (0: loaded from flash, 1: defaults used, <0: save failed)\n", ret);
    rt_kprintf("option: di=%d do=%d ai=%d serial=%d\n",
               option.di_num, option.do_num, option.ai_num, option.serial_num);
    rt_kprintf("config: name=%s ip=%s baud=%u edge=%d shake=%d mqtt_cycle=%d\n",
               machine_cfg.device_name, network_cfg.ip_addr,
               (unsigned)serial_port_cfg[0].baud_rate, di_cfg.edge_trigger,
               di_cfg.anti_shake_time, mqtt_cfg.upload_cycle);
    return ret;
}
MSH_CMD_EXPORT(cfg_init, run config_init: cfg_init [wipe|corrupt]);

int cfg_opt(int argc, char **argv)
{
    option_t o = option;

    if(argc >= 4)
    {
        o.di_num = (uint8_t)atoi(argv[1]);
        o.do_num = (uint8_t)atoi(argv[2]);
        o.ai_num = (uint8_t)atoi(argv[3]);
        if(argc >= 5)
        {
            o.serial_num = (uint8_t)atoi(argv[4]);
        }
        if(option_validate(&o) != 0)
        {
            rt_kprintf("invalid option, di/do/ai must be <= 32, serial <= %d\n", MAX_SERIAL_PORT_NUM);
            return -1;
        }
        option = o;
        if(option_save() != 0)
        {
            rt_kprintf("save option failed\n");
            return -1;
        }
        rt_kprintf("option saved, takes effect after reboot\n");
    }
    rt_kprintf("option: di=%d do=%d ai=%d temp=%d serial=%d network=%d cellular=%d\n",
               option.di_num, option.do_num, option.ai_num, option.temp_num,
               option.serial_num, option.use_network, option.use_cellular);
    return 0;
}
MSH_CMD_EXPORT(cfg_opt, show or set option: cfg_opt [di do ai [serial]]);

#endif /* ENABLE_SELF_TEST */
