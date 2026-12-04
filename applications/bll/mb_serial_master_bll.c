#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "sys/mutex.h"
#include "sys/event.h"
#include "sys/sys_tick.h"
#include "common/common.h"
#include "config/config.h"
#include "data_pool/data_pool.h"
#include "base/soft_wdg.h"
#include "base/serial_port.h"
#include "protocol/modbus/mb.h"
#include "protocol/modbus/mb_frame.h"
#include "protocol/modbus/mb_master.h"
#include "iot_cloud/things_cloud.h"
#include "mb_serial_master_bll.h"

#define SMB_TASK_STACK          2048
#define SMB_TASK_PRIORITY       10
#define STEP_MS                 10      /* 空转的最小间隔，每一步都上报软件看门狗 */
#define WAIT_SLICE_MS           20      /* 等应答时每次最多等这么久，等的过程中也上报软件看门狗 */
#define MIN_POLL_MS             50      /* 配置里的轮询间隔、超时太小时的下限 */
#define MIN_TIMEOUT_MS          50
#define DRAIN_MAX               8       /* 发请求前最多清几次残留数据 */

/* 一个主站口的状态。缓冲都是静态的，除待写槽外只有主站任务使用 */
typedef struct
{
    int write_idx;          /* 待写槽：寄存器表下标 */
    double write_value;
    volatile int write_has;
    mb_poll_t plan[MB_MASTER_MAX_FRAMES];
    uint8_t failed[MB_MASTER_MAX_FRAMES];   /* 这一帧上次是失败的，只在状态变化时记日志 */
    pool_point_t *points[MAX_REG_NUM];
    int frame_cnt;
    int next_frame;
    uint32_t next_poll;     /* 下一次请求的时刻（sys_tick_ms） */
    uint8_t id;             /* 业务口编号 */
    uint8_t ch;             /* 数据池通道：1 + 业务口编号（TCP 主站是 0） */
} master_port_t;

static master_port_t ports[MAX_SERIAL_PORT_NUM];
static int port_cnt;
static int master_started;      /* 主站任务是否已启动 */
static uint8_t tx_buf[MB_MASTER_REQ_SIZE];
static uint8_t rx_buf[MB_RTU_MAX_FRAME];
/* 软件看门狗的 id，任务建好后才注册，注册前上报会被忽略 */
static volatile int wdg_id = -1;

static uint32_t poll_ms(const master_port_t *p)
{
    int v = mb_serial_cfg[p->id].master.polling_interval;

    return v < MIN_POLL_MS ? MIN_POLL_MS : (uint32_t)v;
}

static uint32_t timeout_ms(const master_port_t *p)
{
    int v = mb_serial_cfg[p->id].master.timeout;

    return v < MIN_TIMEOUT_MS ? MIN_TIMEOUT_MS : (uint32_t)v;
}

static register_cfg_t *regs_of(const master_port_t *p)
{
    return mb_serial_cfg[p->id].master.registers;
}

/* 把一帧的点位标为无效，保留旧值 */
static void mark_invalid(master_port_t *p, int fi)
{
    const mb_poll_t *f = &p->plan[fi];
    int i, idx;

    for(i = 0; i < f->points; i++)
    {
        idx = f->first + i;
        if(p->points[idx] != NULL)
        {
            pool_set(p->points[idx], -1, NULL);
        }
    }
}

static void frame_fail(master_port_t *p, int fi, const char *why)
{
    mark_invalid(p, fi);
    if(!p->failed[fi])
    {
        p->failed[fi] = 1;
        LOG(ERR, "serial master %d frame %d (unit %d func %d addr %d) failed: %s\n",
            p->id, fi, p->plan[fi].unit, p->plan[fi].func, p->plan[fi].addr, why);
    }
}

static void frame_ok(master_port_t *p, int fi)
{
    if(p->failed[fi])
    {
        p->failed[fi] = 0;
        LOG(INFO, "serial master %d frame %d recovered\n", p->id, fi);
    }
}

/*
 * 发一个请求并等应答。返回应答帧长度（已拷进 rx_buf）；0 超时；负数端口出错或收到的帧超过缓冲。
 * 发之前先把串口里残留的数据（上一次超时后迟到的应答）读走，免得当成这一次的。
 */
static int transact(master_port_t *p, const uint8_t *req, int n)
{
    uint32_t start, elapsed, tmo = timeout_ms(p);
    int i, len;

    for(i = 0; i < DRAIN_MAX && serial_port_recv(p->id) > 0; i++)
    {
    }
    if(serial_port_send(p->id, req, (uint16_t)n) < 0)
    {
        return -1;
    }
    start = sys_tick_ms();
    while((elapsed = (uint32_t)(sys_tick_ms() - start)) < tmo)
    {
        uint32_t slice = tmo - elapsed;

        soft_wdg_report(wdg_id);
        if(slice > WAIT_SLICE_MS)
        {
            slice = WAIT_SLICE_MS;
        }
        /* 系统节拍 1ms，超时参数的单位就是毫秒 */
        if(recv_event(SERIAL_RECV_EVENT_0 + p->id, (int)slice) < 0)
        {
            continue;
        }
        len = serial_port_recv(p->id);
        if(len > 0)
        {
            if(len > (int)sizeof(rx_buf))
            {
                return -2;
            }
            memcpy(rx_buf, serial_port_mng[p->id].recv_buf, (size_t)len);
            return len;
        }
        if(len < 0)
        {
            return len;
        }
    }
    return 0;
}

static void poll_frame(master_port_t *p, int fi)
{
    const mb_poll_t *f = &p->plan[fi];
    const uint8_t *data = NULL;
    uint16_t dlen = 0;
    int n, ret, i, idx;
    data_t v;

    n = mb_master_build_read_rtu(f, tx_buf, sizeof(tx_buf));
    if(n < 0)
    {
        frame_fail(p, fi, "build request");
        return;
    }
    n = transact(p, tx_buf, n);
    if(n == 0)
    {
        frame_fail(p, fi, "timeout");
        return;
    }
    if(n < 0)
    {
        frame_fail(p, fi, "port error or frame too long");
        return;
    }
    ret = mb_master_parse_read_rtu(f, rx_buf, (uint16_t)n, &data, &dlen);
    if(ret != 0)
    {
        frame_fail(p, fi, ret == -2 ? "slave exception" : (ret == -1 ? "bad length or crc" : "bad response"));
        return;
    }
    for(i = 0; i < f->points; i++)
    {
        idx = f->first + i;
        if(p->points[idx] == NULL)
        {
            continue;
        }
        if(mb_master_extract(&regs_of(p)[idx], f, data, dlen, &v) == 0)
        {
            pool_set(p->points[idx], 1, &v);
        }
        else
        {
            pool_set(p->points[idx], -1, NULL);
        }
    }
    frame_ok(p, fi);
}

/* 执行待写槽里的请求 */
static void do_write(master_port_t *p)
{
    const register_cfg_t *reg;
    int idx, n, ret;
    double value;

    if(!p->write_has)
    {
        return;
    }
    take_mutex(MB_SERIAL_DATA_MUTEX);
    idx = p->write_idx;
    value = p->write_value;
    p->write_has = 0;
    release_mutex(MB_SERIAL_DATA_MUTEX);

    reg = &regs_of(p)[idx];
    n = mb_master_build_write_rtu(reg, value, tx_buf, sizeof(tx_buf));
    if(n < 0)
    {
        LOG(ERR, "serial master %d write %.15s build failed (%d)\n", p->id, reg->tag, n);
        return;
    }
    n = transact(p, tx_buf, n);
    if(n <= 0)
    {
        LOG(ERR, "serial master %d write %.15s no response (%d)\n", p->id, reg->tag, n);
        return;
    }
    ret = mb_master_parse_write_rtu(tx_buf, rx_buf, (uint16_t)n);
    if(ret != 0)
    {
        LOG(ERR, "serial master %d write %.15s rejected (%d)\n", p->id, reg->tag, ret);
        return;
    }
    LOG(INFO, "serial master %d write %.15s ok\n", p->id, reg->tag);
}

/*
 * 云端下行里不是 DO 的键：按 tag 在所有串口主站口的点位里找，放进该口的待写槽，由主站任务发送。
 * 返回 0 表示已接受（排队），非 0 表示没有接受。
 */
static int on_cloud_write(const char *key, double value)
{
    uint8_t probe[MB_MASTER_WRITE_SIZE];
    const register_cfg_t *r;
    master_port_t *p = NULL;
    int pi, i, found = -1, ret;

    if(key == NULL || strlen(key) >= sizeof(r->tag))
    {
        return -1;
    }
    for(pi = 0; pi < port_cnt && found < 0; pi++)
    {
        for(i = 0; i < MAX_REG_NUM; i++)
        {
            r = &regs_of(&ports[pi])[i];
            if(!r->enable)
            {
                break;
            }
            if(strncmp(r->tag, key, sizeof(r->tag)) == 0)
            {
                p = &ports[pi];
                found = i;
                break;
            }
        }
    }
    if(found < 0)
    {
        return -1;
    }
    r = &regs_of(p)[found];
    /* 先在这里试组一次包，只读点位和越界的值当场拒绝 */
    ret = mb_master_build_write_rtu(r, value, probe, sizeof(probe));
    if(ret < 0)
    {
        LOG(ERR, "cloud write %s rejected (%d)\n", key, ret);
        return -1;
    }
    take_mutex(MB_SERIAL_DATA_MUTEX);
    if(p->write_has)
    {
        release_mutex(MB_SERIAL_DATA_MUTEX);
        LOG(ERR, "cloud write %s dropped: previous write still pending\n", key);
        return -1;
    }
    p->write_idx = found;
    p->write_value = value;
    p->write_has = 1;
    release_mutex(MB_SERIAL_DATA_MUTEX);
    return 0;
}

static void master_task(void *arg)
{
    master_port_t *p;
    uint32_t now;
    int pi;

    (void)arg;
    while(1)
    {
        soft_wdg_report(wdg_id);
        for(pi = 0; pi < port_cnt; pi++)
        {
            p = &ports[pi];
            now = sys_tick_ms();
            if((int32_t)(now - p->next_poll) < 0)
            {
                continue;
            }
            do_write(p);
            poll_frame(p, p->next_frame);
            if(++p->next_frame >= p->frame_cnt)
            {
                p->next_frame = 0;
            }
            p->next_poll = sys_tick_ms() + poll_ms(p);
        }
        delay_ms(STEP_MS);
    }
}

/* 把这个口寄存器表里支持的点位注册进数据池，key 为 <通道>.<设备号>.<地址>.<功能码>（十六进制），返回注册的点数 */
static int register_points(master_port_t *p)
{
    register_cfg_t *regs = regs_of(p);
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
        snprintf(key, sizeof(key), "%x.%x.%x.%x", (unsigned)p->ch, (unsigned)regs[i].device_id,
                 (unsigned)regs[i].addr, (unsigned)regs[i].reg_type);
        /* tag 在配置里是定长数组，先拷出来补结束符 */
        strncpy(tag, regs[i].tag, sizeof(tag) - 1);
        tag[sizeof(tag) - 1] = '\0';
        ret = pool_register(key, tag, mb_master_out_type(&regs[i]), regs[i].ratio, p->ch,
                            regs[i].device_id, &p->points[i]);
        if(ret != POOL_OK && ret != POOL_ERR_EXISTS)
        {
            LOG(ERR, "serial master %d point %d register failed (%d)\n", p->id, i, ret);
            p->points[i] = NULL;
            continue;
        }
        cnt++;
    }
    return cnt;
}

int init_mb_serial_master_bll(void)
{
    master_port_t *p;
    uint8_t id;
    int ret, n;

    for(id = 0; id < MAX_SERIAL_PORT_NUM; id++)
    {
        if(mb_serial_cfg[id].mode != MASTER_MODE)
        {
            continue;
        }
        if(!serial_port_is_ready(id))
        {
            LOG(ERR, "serial master %d: port is not available, skipped\n", id);
            continue;
        }
        if(pool_init() != 0)
        {
            return -1;
        }
        p = &ports[port_cnt];
        memset(p, 0, sizeof(*p));
        p->id = id;
        p->ch = (uint8_t)(1 + id);
        n = register_points(p);
        if(n == 0)
        {
            LOG(INFO, "serial master %d has no usable point, skipped\n", id);
            continue;
        }
        p->frame_cnt = mb_master_plan(regs_of(p), MAX_REG_NUM, p->plan, MB_MASTER_MAX_FRAMES);
        if(p->frame_cnt <= 0)
        {
            LOG(INFO, "serial master %d has no frame, skipped\n", id);
            continue;
        }
        /* 接收事件：从站口的事件由串口业务线程创建，主站口自己创建 */
        if(init_event(SERIAL_RECV_EVENT_0 + id) < 0)
        {
            LOG(ERR, "serial master %d: create event failed, skipped\n", id);
            continue;
        }
        port_cnt++;
    }
    if(port_cnt == 0)
    {
        return 0;
    }
    if(init_mutex(MB_SERIAL_DATA_MUTEX) != 0)
    {
        return -2;
    }
    if(things_set_ext_handler(on_cloud_write) != 0)
    {
        LOG(ERR, "serial master: cloud write handler table is full\n");
    }
    ret = task_create("mb_smaster", master_task, NULL, SMB_TASK_STACK, SMB_TASK_PRIORITY);
    if(ret == 0)
    {
        wdg_id = soft_wdg_register("mb_smaster");
        if(wdg_id < 0)
        {
            LOG(ERR, "mb_smaster task register soft wdg failed\n");
        }
        master_started = 1;
        LOG(INFO, "serial master started on %d port(s)\n", port_cnt);
    }
    return ret;
}

/* 串口主站任务是否已启动（设备状态页用） */
int mb_serial_master_bll_running(void)
{
    return master_started;
}
