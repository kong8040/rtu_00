
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "sys/mutex.h"
#include "sys/sys_tick.h"
#include "config/config.h"
#include "data_pool/data_pool.h"
#include "base/soft_wdg.h"
#include "net/tcp/tcp_client.h"
#include "protocol/modbus/mb.h"
#include "protocol/modbus/mb_frame.h"
#include "protocol/modbus/mb_master.h"
#include "iot_cloud/things_cloud.h"
#include "mb_master_bll.h"

#define MBM_TASK_STACK          2048
#define MBM_TASK_PRIORITY       10
#define CONNECT_TIMEOUT_MS      3000
#define CONNECT_ALLOW_MS        30000   /* 建连前允许不上报的时间，要大于锁等待加连接超时 */
#define RETRY_MIN_MS            2000
#define RETRY_MAX_MS            30000
#define WAIT_STEP_MS            50      /* 等待的最小间隔，每一步都上报软件看门狗 */
#define TIMEOUT_RECONNECT       3       /* 连续超时这么多次就关掉连接重连 */

/* 缓冲和状态都是静态的，除待写槽外只有主站任务使用 */
static mb_poll_t plan[MB_MASTER_MAX_FRAMES];
static uint8_t frame_failed[MB_MASTER_MAX_FRAMES];  /* 这一帧上次是失败的，只在状态变化时记日志 */
static int frame_cnt;
static pool_point_t *points[MAX_REG_NUM];
static uint8_t tx_buf[MB_MASTER_REQ_SIZE];
static uint8_t rx_buf[MB_TCP_MAX_FRAME];
static uint16_t tid;
static int timeouts;

/* 云端下行的待写槽：mqtt 任务放入，主站任务取走执行，MB_DATA_MUTEX 保护。只有一个槽，满时拒绝 */
typedef struct
{
    int idx;            /* 寄存器表下标 */
    double value;
} write_req_t;
static write_req_t wreq;
static volatile int wreq_has;

/* 软件看门狗的 id，任务建好后才注册，注册前上报会被忽略 */
static volatile int wdg_id = -1;

/* 等 ms 毫秒，期间每一步都上报软件看门狗；已连接并且有待写请求时提前返回 */
static void wait_ms(uint32_t ms)
{
    uint32_t start = sys_tick_ms();

    while((uint32_t)(sys_tick_ms() - start) < ms)
    {
        soft_wdg_report(wdg_id);
        if(wreq_has && tcp_client_is_connected())
        {
            return;
        }
        delay_ms(WAIT_STEP_MS);
    }
}

/* 把一帧的点位标为无效，保留旧值 */
static void mark_invalid(int fi)
{
    const mb_poll_t *f = &plan[fi];
    int i, idx;

    for(i = 0; i < f->points; i++)
    {
        idx = f->first + i;
        if(points[idx] != NULL)
        {
            pool_set(points[idx], -1, NULL);
        }
    }
}

static void frame_fail(int fi, const char *why)
{
    mark_invalid(fi);
    if(!frame_failed[fi])
    {
        frame_failed[fi] = 1;
        LOG(ERR, "master frame %d (unit %d func %d addr %d) failed: %s\n",
            fi, plan[fi].unit, plan[fi].func, plan[fi].addr, why);
    }
}

static void frame_ok(int fi)
{
    if(frame_failed[fi])
    {
        frame_failed[fi] = 0;
        LOG(INFO, "master frame %d recovered\n", fi);
    }
}

static void poll_frame(int fi)
{
    const mb_poll_t *f = &plan[fi];
    const uint8_t *data = NULL;
    uint16_t dlen = 0, cur;
    int n, ret, i, idx;
    data_t v;

    cur = ++tid;
    n = mb_master_build_read(f, cur, tx_buf, sizeof(tx_buf));
    if(n < 0)
    {
        frame_fail(fi, "build request");
        return;
    }
    /* 丢掉上一次超时后迟到的应答，免得当成这一次的 */
    tcp_client_flush();
    if(tcp_client_send(tx_buf, (uint16_t)n) != 0)
    {
        frame_fail(fi, "send");
        return;
    }
    n = tcp_client_recv_frame(rx_buf, sizeof(rx_buf), (uint32_t)mb_tcp_cfg.master.timeout, mb_tcp_frame_len);
    if(n == 0)
    {
        if(++timeouts >= TIMEOUT_RECONNECT)
        {
            LOG(ERR, "master %d timeouts in a row, reconnect\n", timeouts);
            tcp_client_close();
        }
        frame_fail(fi, "timeout");
        return;
    }
    if(n < 0)
    {
        frame_fail(fi, "connection lost");
        return;
    }
    timeouts = 0;
    ret = mb_master_parse_read(f, cur, rx_buf, (uint16_t)n, &data, &dlen);
    if(ret != 0)
    {
        frame_fail(fi, ret == -2 ? "slave exception" : "bad response");
        return;
    }
    for(i = 0; i < f->points; i++)
    {
        idx = f->first + i;
        if(points[idx] == NULL)
        {
            continue;
        }
        if(mb_master_extract(&mb_tcp_cfg.master.registers[idx], f, data, dlen, &v) == 0)
        {
            pool_set(points[idx], 1, &v);
        }
        else
        {
            pool_set(points[idx], -1, NULL);
        }
    }
    frame_ok(fi);
}

/* 执行待写槽里的请求 */
static void do_write(void)
{
    write_req_t r;
    const register_cfg_t *reg;
    uint16_t cur;
    int n, ret;

    if(!wreq_has)
    {
        return;
    }
    take_mutex(MB_DATA_MUTEX);
    r = wreq;
    wreq_has = 0;
    release_mutex(MB_DATA_MUTEX);

    reg = &mb_tcp_cfg.master.registers[r.idx];
    if(!tcp_client_is_connected())
    {
        LOG(ERR, "master write %.15s dropped: not connected\n", reg->tag);
        return;
    }
    cur = ++tid;
    n = mb_master_build_write(reg, r.value, cur, tx_buf, sizeof(tx_buf));
    if(n < 0)
    {
        LOG(ERR, "master write %.15s build failed (%d)\n", reg->tag, n);
        return;
    }
    tcp_client_flush();
    if(tcp_client_send(tx_buf, (uint16_t)n) != 0)
    {
        LOG(ERR, "master write %.15s send failed\n", reg->tag);
        return;
    }
    n = tcp_client_recv_frame(rx_buf, sizeof(rx_buf), (uint32_t)mb_tcp_cfg.master.timeout, mb_tcp_frame_len);
    if(n <= 0)
    {
        LOG(ERR, "master write %.15s no response (%d)\n", reg->tag, n);
        return;
    }
    ret = mb_master_parse_write(tx_buf, rx_buf, (uint16_t)n);
    if(ret != 0)
    {
        LOG(ERR, "master write %.15s rejected (%d)\n", reg->tag, ret);
        return;
    }
    LOG(INFO, "master write %.15s ok\n", reg->tag);
}

/*
 * 云端下行里不是 DO 的键：按 tag 找主站点位，放进待写槽，由主站任务发送。
 * 返回 0 表示已接受（排队），非 0 表示没有接受。
 */
static int on_cloud_write(const char *key, double value)
{
    const register_cfg_t *r;
    uint8_t probe[MB_MASTER_WRITE_SIZE];
    int i, found = -1, ret;

    if(key == NULL || strlen(key) >= sizeof(r->tag))
    {
        return -1;
    }
    for(i = 0; i < MAX_REG_NUM; i++)
    {
        r = &mb_tcp_cfg.master.registers[i];
        if(!r->enable)
        {
            break;
        }
        if(strncmp(r->tag, key, sizeof(r->tag)) == 0)
        {
            found = i;
            break;
        }
    }
    if(found < 0)
    {
        LOG(INFO, "cloud key %s is not a master point, ignored\n", key);
        return -1;
    }
    r = &mb_tcp_cfg.master.registers[found];
    /* 先在这里试组一次包，只读点位和越界的值当场拒绝 */
    ret = mb_master_build_write(r, value, 0, probe, sizeof(probe));
    if(ret < 0)
    {
        LOG(ERR, "cloud write %s rejected (%d)\n", key, ret);
        return -1;
    }
    if(!tcp_client_is_connected())
    {
        LOG(ERR, "cloud write %s dropped: master not connected\n", key);
        return -1;
    }
    take_mutex(MB_DATA_MUTEX);
    if(wreq_has)
    {
        release_mutex(MB_DATA_MUTEX);
        LOG(ERR, "cloud write %s dropped: previous write still pending\n", key);
        return -1;
    }
    wreq.idx = found;
    wreq.value = value;
    wreq_has = 1;
    release_mutex(MB_DATA_MUTEX);
    return 0;
}

/* 已连接时的主循环，连接断开时返回 */
static void run_connected(void)
{
    int fi;

    timeouts = 0;
    while(tcp_client_is_connected())
    {
        for(fi = 0; fi < frame_cnt && tcp_client_is_connected(); fi++)
        {
            soft_wdg_report(wdg_id);
            do_write();
            poll_frame(fi);
            wait_ms((uint32_t)mb_tcp_cfg.master.polling_interval);
        }
    }
}

static void master_task(void *arg)
{
    uint32_t retry_ms = RETRY_MIN_MS;
    int fi;

    (void)arg;
    while(1)
    {
        soft_wdg_report(wdg_id);
        /* socket 创建要等 net_egress 的锁，MQTT 经 4G 解析域名时可能占用几秒 */
        soft_wdg_allow(wdg_id, CONNECT_ALLOW_MS);
        if(tcp_client_connect(mb_tcp_cfg.ip, (uint16_t)mb_tcp_cfg.port, CONNECT_TIMEOUT_MS) == 0)
        {
            LOG(INFO, "master connected to %s:%d\n", mb_tcp_cfg.ip, mb_tcp_cfg.port);
            retry_ms = RETRY_MIN_MS;
            run_connected();
            LOG(INFO, "master disconnected, reconnect\n");
            tcp_client_close();
            /* 断线后所有点位标为无效，待写请求作废 */
            for(fi = 0; fi < frame_cnt; fi++)
            {
                mark_invalid(fi);
            }
            take_mutex(MB_DATA_MUTEX);
            wreq_has = 0;
            release_mutex(MB_DATA_MUTEX);
        }
        else
        {
            LOG(ERR, "master connect %s:%d failed, retry in %d ms\n", mb_tcp_cfg.ip, mb_tcp_cfg.port, (int)retry_ms);
        }
        wait_ms(retry_ms);
        retry_ms *= 2;
        if(retry_ms > RETRY_MAX_MS)
        {
            retry_ms = RETRY_MAX_MS;
        }
    }
}

/* 把寄存器表里支持的点位注册进数据池，key 为 0.<设备号>.<地址>.<功能码>（十六进制），返回注册的点数 */
static int register_points(void)
{
    register_cfg_t *regs = mb_tcp_cfg.master.registers;
    char key[POOL_KEY_SIZE];
    char tag[POOL_TAG_SIZE];
    int i, ret, cnt = 0;

    for(i = 0; i < MAX_REG_NUM; i++)
    {
        if(!regs[i].enable)
        {
            break;
        }
        if(mb_master_reg_width(&regs[i]) < 0)
        {
            continue;
        }
        snprintf(key, sizeof(key), "0.%x.%x.%x", (unsigned)regs[i].device_id, (unsigned)regs[i].addr,
                 (unsigned)regs[i].reg_type);
        /* tag 在配置里是定长数组，先拷出来补结束符 */
        strncpy(tag, regs[i].tag, sizeof(tag) - 1);
        tag[sizeof(tag) - 1] = '\0';
        ret = pool_register(key, tag, mb_master_out_type(&regs[i]), regs[i].ratio, 0, regs[i].device_id, &points[i]);
        if(ret != POOL_OK && ret != POOL_ERR_EXISTS)
        {
            LOG(ERR, "master point %d register failed (%d)\n", i, ret);
            points[i] = NULL;
            continue;
        }
        cnt++;
    }
    return cnt;
}

int init_mb_master_bll(void)
{
    int ret, n;

    if(!mb_tcp_cfg.enable)
    {
        return 0;
    }
    if(mb_tcp_cfg.ip[0] == '\0' || mb_tcp_cfg.port < 1 || mb_tcp_cfg.port > 65535)
    {
        LOG(ERR, "modbus tcp master ip or port illegal, not started\n");
        return -1;
    }
    if(pool_init() != 0)
    {
        return -2;
    }
    if(init_mutex(MB_DATA_MUTEX) != 0)
    {
        return -3;
    }
    n = register_points();
    if(n == 0)
    {
        LOG(INFO, "modbus tcp master has no usable point, not started\n");
        return 0;
    }
    frame_cnt = mb_master_plan(mb_tcp_cfg.master.registers, MAX_REG_NUM, plan, MB_MASTER_MAX_FRAMES);
    if(frame_cnt <= 0)
    {
        LOG(INFO, "modbus tcp master has no frame, not started\n");
        return 0;
    }
    things_set_ext_handler(on_cloud_write);
    ret = task_create("mb_master", master_task, NULL, MBM_TASK_STACK, MBM_TASK_PRIORITY);
    if(ret == 0)
    {
        wdg_id = soft_wdg_register("mb_master");
        if(wdg_id < 0)
        {
            LOG(ERR, "mb_master task register soft wdg failed\n");
        }
    }
    return ret;
}

/* 主站当前是否已连上从站（设备状态页用） */
int mb_master_bll_connected(void)
{
    return tcp_client_is_connected();
}
