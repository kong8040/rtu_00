
#include <string.h>

#include "sys/log.h"
#include "data_pool/data.h"
#include "config_store.h"
#include "config.h"

#define CFG_MAGIC       0x52545543  /* "RTUC"，cfg 分区 */
#define OPT_MAGIC       0x5254554F  /* "RTUO"，opt 分区 */
#define CFG_PART_NAME   "cfg"
#define OPT_PART_NAME   "opt"

#define IO_LIMIT        32          /* DI/DO/AI 路数的统一上限 */
#define LOAD_INVALID    (-100)      /* 分区读取成功但内容未通过校验 */

option_t option;
machine_cfg_t machine_cfg;
serial_port_cfg_t serial_port_cfg[MAX_SERIAL_PORT_NUM];
network_cfg_t network_cfg;
apn_cfg_t apn_cfg;
di_cfg_t di_cfg;
do_cfg_t do_cfg;
ai_cfg_t ai_cfg;
tcp_slave_cfg_t tcp_slave_cfg;
mb_serial_cfg_t mb_serial_cfg[MAX_SERIAL_PORT_NUM];
mb_tcp_cfg_t mb_tcp_cfg;
mqtt_cfg_t mqtt_cfg;
condition_cfg_t condition_cfg;
system_cfg_t system_cfg;

/* 暂存区：开机时等于运行配置，上位机的读写都在这里 */
static config_blob_t staging;
static uint32_t cfg_seq;
static uint32_t opt_seq;

/* ---------------------------------------------------------------- 默认值 */

void option_default(option_t *opt)
{
    memset(opt, 0, sizeof(option_t));
    opt->serial_num = 1;
    opt->di_num = 8;
    opt->do_num = 4;
    opt->ai_num = 8;
    opt->temp_num = 0;
}

void config_default(config_blob_t *b)
{
    int i, j;

    memset(b, 0, sizeof(config_blob_t));

    strcpy(b->machine_cfg.device_name, "RTU");
    strcpy(b->machine_cfg.device_model, "RTU100");
    strcpy(b->machine_cfg.device_version, "V1.00");

    for(i = 0; i < MAX_SERIAL_PORT_NUM; i++)
    {
        b->serial_port_cfg[i].baud_rate = 115200;
        b->serial_port_cfg[i].data_bits = 8;
        b->serial_port_cfg[i].stop_bits = 1;
        b->serial_port_cfg[i].parity = NONE_VERIFY;
    }

    b->network_cfg.auto_ip = STATIC_IP;
    strcpy(b->network_cfg.ip_addr, "192.168.1.100");
    strcpy(b->network_cfg.subnet_mask, "255.255.255.0");
    strcpy(b->network_cfg.gateway, "192.168.1.1");
    strcpy(b->network_cfg.dns, "223.5.5.5");

    b->di_cfg.pulse_mode = false;
    b->di_cfg.anti_shake_time = 10;
    b->di_cfg.edge_trigger = FALLING;
    b->do_cfg.out_mode = HOLD;

    b->ai_cfg.mode = CURRENT_TYPE;
    for(i = 0; i < MAX_AI_NUM; i++)
    {
        b->ai_cfg.slope[i] = 1;
        b->ai_cfg.offset[i] = 0;
    }

    b->tcp_slave_cfg.port = 502;
    /* TCP 主站默认关闭；其它字段在 memset 清零之后只补非零的默认值 */
    b->mb_tcp_cfg.enable = false;
    b->mb_tcp_cfg.port = 502;
    b->mb_tcp_cfg.master.polling_interval = 1000;
    b->mb_tcp_cfg.master.timeout = 1000;
    for(i = 0; i < MAX_SERIAL_PORT_NUM; i++)
    {
        b->mb_serial_cfg[i].mode = SLAVE_MODE;
        b->mb_serial_cfg[i].slave.addr = 0x01;
        b->mb_serial_cfg[i].slave.response_delay = 0;
        b->mb_serial_cfg[i].master.polling_interval = 200;
        b->mb_serial_cfg[i].master.timeout = 100;
        for(j = 0; j < MAX_REG_NUM; j++)
        {
            register_cfg_t *r = &b->mb_serial_cfg[i].master.registers[j];
            r->enable = false;
            r->device_id = 0x01;
            r->addr = 0x00 + j;
            r->reg_type = 0x03;
            r->data_type = UINT16_TYPE;
            r->ratio = 1;
        }
    }

    b->mqtt_cfg.enable = false;
    strcpy(b->mqtt_cfg.server, "test.mosquitto.org");
    b->mqtt_cfg.port = 1883;
    b->mqtt_cfg.clean_session = true;
    b->mqtt_cfg.upload_mode = CYCLE_UPLOAD;
    b->mqtt_cfg.upload_cycle = 10;

    for(i = 0; i < MAX_ACTION_NUM; i++)
    {
        b->condition_cfg.greater_actions[i].action = HIGH;
        b->condition_cfg.less_actions[i].action = HIGH;
        b->condition_cfg.periodic_actions[i].action = HIGH;
        b->condition_cfg.periodic_actions[i].hour = 12;
    }

    b->system_cfg.netdev_default = AUTO_CELLULAR_FIRST;
    b->system_cfg.enable_restart = false;
}

/* ---------------------------------------------------------------- 校验 */

static void fix_bool(bool *b)
{
    uint8_t v;

    memcpy(&v, b, 1);
    *b = (v != 0);
}

static void fix_str(char *s, size_t size)
{
    s[size - 1] = '\0';
}

static bool is_nan(float f)
{
    return f != f;
}

int option_validate(option_t *o)
{
    fix_bool(&o->use_network);
    fix_bool(&o->use_cellular);

    if(o->serial_num > MAX_SERIAL_PORT_NUM) return -1;
    if(o->di_num > IO_LIMIT || o->do_num > IO_LIMIT ||
       o->ai_num > IO_LIMIT || o->temp_num > IO_LIMIT) return -2;
    return 0;
}

int config_validate(config_blob_t *b)
{
    int i, j;

    fix_str(b->machine_cfg.device_name, sizeof(b->machine_cfg.device_name));
    fix_str(b->machine_cfg.device_model, sizeof(b->machine_cfg.device_model));
    fix_str(b->machine_cfg.device_version, sizeof(b->machine_cfg.device_version));

    for(i = 0; i < MAX_SERIAL_PORT_NUM; i++)
    {
        serial_port_cfg_t *s = &b->serial_port_cfg[i];
        if(s->baud_rate < 1200 || s->baud_rate > 921600) return -1;
        if(s->data_bits < 5 || s->data_bits > 8) return -1;
        if(s->stop_bits < 1 || s->stop_bits > 2) return -1;
        if(s->parity > MARK) return -1;
    }

    fix_bool(&b->network_cfg.auto_ip);
    fix_str(b->network_cfg.ip_addr, sizeof(b->network_cfg.ip_addr));
    fix_str(b->network_cfg.subnet_mask, sizeof(b->network_cfg.subnet_mask));
    fix_str(b->network_cfg.gateway, sizeof(b->network_cfg.gateway));
    fix_str(b->network_cfg.dns, sizeof(b->network_cfg.dns));

    fix_str(b->apn_cfg.apn, sizeof(b->apn_cfg.apn));
    fix_str(b->apn_cfg.user, sizeof(b->apn_cfg.user));
    fix_str(b->apn_cfg.password, sizeof(b->apn_cfg.password));

    fix_bool(&b->di_cfg.pulse_mode);
    if(b->di_cfg.anti_shake_time < 0 || b->di_cfg.anti_shake_time > 10000) return -3;
    if(b->di_cfg.edge_trigger > FALLING) return -3;

    if(b->do_cfg.out_mode > RESTART_HOLD) return -4;

    /* 本版硬件 JW02_1V1 没有分压网络，只支持电流型。枚举和字段保留，电压型不接受 */
    if(b->ai_cfg.mode != CURRENT_TYPE) return -5;
    for(i = 0; i < MAX_AI_NUM; i++)
    {
        if(is_nan(b->ai_cfg.slope[i]) || is_nan(b->ai_cfg.offset[i])) return -5;
    }

    if(b->tcp_slave_cfg.port < 1 || b->tcp_slave_cfg.port > 65535) return -6;

    /* TCP 主站：不启用时不检查地址和时间，启用才要求合法 */
    fix_bool(&b->mb_tcp_cfg.enable);
    fix_str(b->mb_tcp_cfg.ip, sizeof(b->mb_tcp_cfg.ip));
    if(b->mb_tcp_cfg.enable)
    {
        if(b->mb_tcp_cfg.ip[0] == '\0') return -7;
        if(b->mb_tcp_cfg.port < 1 || b->mb_tcp_cfg.port > 65535) return -7;
        if(b->mb_tcp_cfg.master.polling_interval < 200) return -7;
        if(b->mb_tcp_cfg.master.timeout < 100) return -7;
    }

    for(i = 0; i < MAX_SERIAL_PORT_NUM; i++)
    {
        mb_serial_cfg_t *m = &b->mb_serial_cfg[i];
        if(m->mode > MASTER_MODE) return -7;
        if(m->slave.addr < 1 || m->slave.addr > 247) return -7;
        if(m->slave.response_delay < 0 || m->slave.response_delay > 10000) return -7;
        if(m->master.polling_interval < 1 || m->master.polling_interval > 3600000) return -7;
        if(m->master.timeout < 1 || m->master.timeout > 60000) return -7;
        for(j = 0; j < MAX_REG_NUM; j++)
        {
            register_cfg_t *r = &m->master.registers[j];
            fix_bool(&r->enable);
            fix_str(r->tag, sizeof(r->tag));
            if(r->data_type > WORD_BIT_TYPE) return -7;
            if(r->bit_pos > 31) return -7;
            if(is_nan(r->ratio)) return -7;
        }
    }

    fix_bool(&b->mqtt_cfg.enable);
    fix_bool(&b->mqtt_cfg.clean_session);
    fix_str(b->mqtt_cfg.server, sizeof(b->mqtt_cfg.server));
    fix_str(b->mqtt_cfg.client_id, sizeof(b->mqtt_cfg.client_id));
    fix_str(b->mqtt_cfg.user, sizeof(b->mqtt_cfg.user));
    fix_str(b->mqtt_cfg.password, sizeof(b->mqtt_cfg.password));
    fix_str(b->mqtt_cfg.subscribe_topic, sizeof(b->mqtt_cfg.subscribe_topic));
    fix_str(b->mqtt_cfg.publish_topic, sizeof(b->mqtt_cfg.publish_topic));
    if(b->mqtt_cfg.port < 1 || b->mqtt_cfg.port > 65535) return -8;
    if(b->mqtt_cfg.upload_mode > CHANGE_UPLOAD) return -8;
    if(b->mqtt_cfg.upload_cycle < 1 || b->mqtt_cfg.upload_cycle > 86400) return -8;

    for(i = 0; i < MAX_ACTION_NUM; i++)
    {
        compare_action_cfg_t *g = &b->condition_cfg.greater_actions[i];
        compare_action_cfg_t *l = &b->condition_cfg.less_actions[i];
        follow_action_cfg_t *f = &b->condition_cfg.follow_actions[i];
        follow_action_cfg_t *v = &b->condition_cfg.inverse_actions[i];
        periodic_action_cfg_t *p = &b->condition_cfg.periodic_actions[i];

        fix_bool(&g->enable);
        fix_bool(&l->enable);
        fix_bool(&f->enable);
        fix_bool(&v->enable);
        fix_bool(&p->enable);
        if(is_nan(g->threshold) || is_nan(l->threshold)) return -9;
        if(g->input >= IO_LIMIT || g->output >= IO_LIMIT || g->action > FLIP) return -9;
        if(l->input >= IO_LIMIT || l->output >= IO_LIMIT || l->action > FLIP) return -9;
        if(f->input >= IO_LIMIT || f->output >= IO_LIMIT) return -9;
        if(v->input >= IO_LIMIT || v->output >= IO_LIMIT) return -9;
        if(p->output >= IO_LIMIT || p->action > FLIP) return -9;
        if(p->hour > 23 || p->minute > 59 || p->second > 59) return -9;
    }

    fix_bool(&b->system_cfg.enable_restart);
    if(b->system_cfg.netdev_default > AUTO_ETH_FIRST) return -10;
    if(b->system_cfg.calibration_hour > 23 || b->system_cfg.calibration_minute > 59 ||
       b->system_cfg.calibration_second > 59) return -10;
    if(b->system_cfg.restart_hour > 23 || b->system_cfg.restart_minute > 59 ||
       b->system_cfg.restart_second > 59) return -10;

    return 0;
}

/* ---------------------------------------------------------------- 全局变量与整块互转 */

void config_apply(const config_blob_t *b)
{
    machine_cfg = b->machine_cfg;
    memcpy(serial_port_cfg, b->serial_port_cfg, sizeof(serial_port_cfg));
    network_cfg = b->network_cfg;
    apn_cfg = b->apn_cfg;
    di_cfg = b->di_cfg;
    do_cfg = b->do_cfg;
    ai_cfg = b->ai_cfg;
    tcp_slave_cfg = b->tcp_slave_cfg;
    memcpy(mb_serial_cfg, b->mb_serial_cfg, sizeof(mb_serial_cfg));
    mb_tcp_cfg = b->mb_tcp_cfg;
    mqtt_cfg = b->mqtt_cfg;
    condition_cfg = b->condition_cfg;
    system_cfg = b->system_cfg;
}

void config_collect(config_blob_t *b)
{
    /* 先清零，保证结构体内的填充字节固定，CRC 才可复现 */
    memset(b, 0, sizeof(config_blob_t));
    b->machine_cfg = machine_cfg;
    memcpy(b->serial_port_cfg, serial_port_cfg, sizeof(serial_port_cfg));
    b->network_cfg = network_cfg;
    b->apn_cfg = apn_cfg;
    b->di_cfg = di_cfg;
    b->do_cfg = do_cfg;
    b->ai_cfg = ai_cfg;
    b->tcp_slave_cfg = tcp_slave_cfg;
    memcpy(b->mb_serial_cfg, mb_serial_cfg, sizeof(mb_serial_cfg));
    b->mb_tcp_cfg = mb_tcp_cfg;
    b->mqtt_cfg = mqtt_cfg;
    b->condition_cfg = condition_cfg;
    b->system_cfg = system_cfg;
}

/* ---------------------------------------------------------------- 开机加载 */

int option_save(void)
{
    return cfg_store_save(OPT_PART_NAME, OPT_MAGIC, OPT_VER,
                          &option, sizeof(option_t), ++opt_seq);
}

static int config_save_staging(void)
{
    int ret = cfg_store_save(CFG_PART_NAME, CFG_MAGIC, CFG_VER,
                             &staging, sizeof(config_blob_t), cfg_seq + 1);
    if(ret == CFG_STORE_OK)
    {
        cfg_seq++;
    }
    return ret;
}

int config_init(void)
{
    option_t opt;
    int ret, defaulted = 0, err = 0;

    /* opt 分区 */
    ret = cfg_store_load(OPT_PART_NAME, OPT_MAGIC, OPT_VER, &opt, sizeof(opt), &opt_seq);
    if(ret == CFG_STORE_OK && option_validate(&opt) != 0)
    {
        ret = LOAD_INVALID;
    }
    if(ret != CFG_STORE_OK)
    {
        LOG(ERR, "opt load failed (%d), use default\n", ret);
        option_default(&opt);
        option = opt;
        defaulted = 1;
        ret = option_save();
        if(ret != CFG_STORE_OK)
        {
            LOG(ERR, "opt save failed (%d)\n", ret);
            err = ret;
        }
    }
    else
    {
        option = opt;
    }

    /* cfg 分区，直接读进暂存区 */
    ret = cfg_store_load(CFG_PART_NAME, CFG_MAGIC, CFG_VER,
                         &staging, sizeof(config_blob_t), &cfg_seq);
    if(ret == CFG_STORE_OK && config_validate(&staging) != 0)
    {
        ret = LOAD_INVALID;
    }
    if(ret != CFG_STORE_OK)
    {
        LOG(ERR, "cfg load failed (%d), use default\n", ret);
        config_default(&staging);
        config_validate(&staging);
        defaulted = 1;
        ret = config_save_staging();
        if(ret != CFG_STORE_OK)
        {
            LOG(ERR, "cfg save failed (%d)\n", ret);
            err = ret;
        }
    }
    config_apply(&staging);

    if(err < 0)
    {
        return err;
    }
    return defaulted;
}

int config_restore_default(void)
{
    config_default(&staging);
    config_validate(&staging);
    return config_save_staging();
}

/* ---------------------------------------------------------------- 暂存区读写 */

uint32_t config_blob_size(void)
{
    return sizeof(config_blob_t);
}

int config_blob_read(uint32_t offset, uint8_t *buf, uint32_t len)
{
    if(buf == NULL || offset > sizeof(config_blob_t) ||
       len > sizeof(config_blob_t) - offset)
    {
        return -1;
    }
    memcpy(buf, (const uint8_t *)&staging + offset, len);
    return 0;
}

int config_blob_write(uint32_t offset, const uint8_t *buf, uint32_t len)
{
    if(buf == NULL || offset > sizeof(config_blob_t) ||
       len > sizeof(config_blob_t) - offset)
    {
        return -1;
    }
    memcpy((uint8_t *)&staging + offset, buf, len);
    return 0;
}

int config_blob_commit(void)
{
    int ret = config_validate(&staging);

    if(ret != 0)
    {
        LOG(ERR, "commit rejected, validate failed (%d)\n", ret);
        /* 校验错误码和存储错误码的数值范围重叠，加偏移后调用者才能区分 */
        return CFG_COMMIT_ERR_VALIDATE + ret;
    }
    return config_save_staging();
}

void config_blob_reload(void)
{
    config_collect(&staging);
}
