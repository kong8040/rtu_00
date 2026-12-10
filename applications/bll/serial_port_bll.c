
#include <stdint.h>

#include <rtthread.h>

#include "sys/log.h"
#include "sys/event.h"
#include "sys/task.h"
#include "sys/sys_reset.h"
#include "sys/delay_m.h"
#include "common/common.h"
#include "config/config.h"
#include "config/config_tool.h"
#include "base/serial_port.h"
#include "base/soft_wdg.h"
#include "board_console.h"
#include "protocol/modbus/mb_frame.h"
#include "mb_slave_bll.h"
#include "serial_port_bll.h"

#define SERIAL_TASK_STACK       2048
#define SERIAL_TASK_PRIORITY    10
#define SERIAL_WAIT_TIME        2       /* 等每个端口事件的时间，系统节拍数 */
#define RESET_DELAY_MS          200     /* 应答发出去需要的时间，复位前等一下 */
#define MB_ADDR_MIN             1
#define REPLY_DELAY_STEP_MS     100     /* 应答延时的分段长度，每段上报一次软件看门狗 */
#define MB_ADDR_MAX             247

/* 切换配置口时拉住串口任务用。只有这一个任务用，初始化后不再释放 */
static rt_mutex_t mux;

/* 串口任务每圈的上报周期，切换配置口前要让软狗放宽这么久，覆盖住等互斥和切换本身 */
#define MUX_WDG_MARGIN_MS       1000

static int config_mode;         /* 1：UART1 当前是上位机配置口；0：是调试控制台 */

/* 缓冲是静态的，只有这一个任务使用 */
static uint8_t cfg_tx_buf[CFG_TOOL_MAX_REPLY + 16];
static uint8_t mb_tx_buf[MB_RTU_MAX_FRAME];
static uint8_t port_active[SERIAL_PORT_TOTAL];
static const mb_slave_ops_t *slave_ops;
/* 软件看门狗的 id，任务建好后才注册，注册前上报会被忽略 */
static volatile int wdg_id = -1;

/*
 * 处理配置口的一帧。
 * '#' 开头、'*' 结尾的走配置协议；**其它帧按 Modbus RTU 从站处理**——
 * 和旧版固件一样，同一个串口既能读配置也能读 Modbus 状态，上位机不用切换端口。
 * 返回 1 表示需要在发完应答后复位。
 */
static int handle_config_frame(serial_port_mng_t *m)
{
    int reply;
    uint8_t cmd;
    int n;
    uint8_t addr;

    if(m->recv_len >= CFG_TOOL_OVERHEAD && m->recv_buf[0] == '#' &&
       m->recv_buf[m->recv_len - 1] == '*')
    {
        cmd = m->recv_buf[CMD];
        reply = handle_config_tool(m->recv_buf, m->recv_len, cfg_tx_buf, sizeof(cfg_tx_buf), NULL);
        if(reply <= 0)
        {
            /* 负数是这一帧不需要应答（不完整、CRC 错） */
            return 0;
        }
        serial_port_send(SERIAL_PORT_CONFIG, cfg_tx_buf, (uint16_t)reply);

        /* 只有命令执行成功才复位，失败的应答 STATUS 为 0xFF */
        return (cmd == RESTART || cmd == RESTORE_DEFAULT) && cfg_tx_buf[STATUS] == 0;
    }

    /* 不是配置帧：按 Modbus RTU 从站处理，站号取业务口 0 的配置（上位机默认用 1） */
    addr = mb_serial_cfg[0].slave.addr;
    if(addr < MB_ADDR_MIN || addr > MB_ADDR_MAX)
    {
        addr = MB_ADDR_MIN;
    }
    n = mb_rtu_handle(slave_ops, addr, m->recv_buf, m->recv_len, mb_tx_buf, sizeof(mb_tx_buf));
    if(n > 0)
    {
        serial_port_send(SERIAL_PORT_CONFIG, mb_tx_buf, (uint16_t)n);
    }
    return 0;
}

/* 处理业务口的一帧 Modbus RTU 请求 */
/* 应答前延时 ms 毫秒，每 100ms 上报一次软件看门狗（配置允许到 10 秒，不能让看门狗判成卡死） */
static void reply_delay(int ms)
{
    int step;

    while(ms > 0)
    {
        soft_wdg_report(wdg_id);
        step = ms > REPLY_DELAY_STEP_MS ? REPLY_DELAY_STEP_MS : ms;
        delay_ms((uint32_t)step);
        ms -= step;
    }
}

static void handle_biz_frame(uint8_t id, serial_port_mng_t *m)
{
    int n;

    n = mb_rtu_handle(slave_ops, (uint8_t)mb_serial_cfg[id].slave.addr,
                      m->recv_buf, m->recv_len, mb_tx_buf, sizeof(mb_tx_buf));
    if(n > 0)
    {
        /* 有应答才延时，广播请求不应答也就不延时；延时期间这个任务上的其他端口也被推迟 */
        reply_delay(mb_serial_cfg[id].slave.response_delay);
        serial_port_send(id, mb_tx_buf, (uint16_t)n);
    }
}

static void serial_task(void *arg)
{
    serial_port_mng_t *m;
    uint8_t id;
    int len;

    (void)arg;
    while(1)
    {
        soft_wdg_report(wdg_id);
        for(id = 0; id < SERIAL_PORT_TOTAL; id++)
        {
            /* 本任务不释放这个互斥量：运行中的配置口开关由别的任务等它 */
            rt_mutex_take(mux, RT_WAITING_FOREVER);
            if(!port_active[id])
            {
                rt_mutex_release(mux);
                continue;
            }
            if(recv_event(SERIAL_RECV_EVENT_0 + id, SERIAL_WAIT_TIME) < 0)
            {
                rt_mutex_release(mux);
                continue;
            }
            len = serial_port_recv(id);
            if(len > 0)
            {
                m = &serial_port_mng[id];
                if(id == SERIAL_PORT_CONFIG)
                {
                    if(handle_config_frame(m))
                    {
                        delay_ms(RESET_DELAY_MS);
                        sys_reset();
                    }
                }
                else
                {
                    handle_biz_frame(id, m);
                }
            }
            rt_mutex_release(mux);
        }
    }
}

/* 本次上电有没有创建串口任务：没创建时按键切换没有意义，直接拒绝 */
static int task_started;

int init_serial_port_bll(void)
{
    uint8_t id;
    int active = 0;
    int ret;

    mux = rt_mutex_create("ser_mux", RT_IPC_FLAG_PRIO);
    if(mux == RT_NULL)
    {
        LOG(ERR, "serial mutex create failed\n");
        return -1;
    }
    if(init_serial_port() <= 0)
    {
        LOG(INFO, "no serial port available\n");
        return 0;
    }
    slave_ops = mb_slave_bll_ops();

    for(id = 0; id < SERIAL_PORT_TOTAL; id++)
    {
        if(!serial_port_is_ready(id))
        {
            continue;
        }
        if(id != SERIAL_PORT_CONFIG)
        {
            if(mb_serial_cfg[id].mode != SLAVE_MODE)
            {
                LOG(INFO, "serial:%d mode %d is not a slave, left to the master module (or unsupported)\n", id, mb_serial_cfg[id].mode);
                continue;
            }
            if(mb_serial_cfg[id].slave.addr < MB_ADDR_MIN || mb_serial_cfg[id].slave.addr > MB_ADDR_MAX)
            {
                LOG(ERR, "serial:%d slave addr %d illegal, skipped\n", id, mb_serial_cfg[id].slave.addr);
                continue;
            }
        }
        if(init_event(SERIAL_RECV_EVENT_0 + id) < 0)
        {
            LOG(ERR, "serial:%d create event failed, skipped\n", id);
            continue;
        }
        port_active[id] = 1;
        active++;
    }
    if(active == 0)
    {
        return 0;
    }
    ret = task_create("serial", serial_task, NULL, SERIAL_TASK_STACK, SERIAL_TASK_PRIORITY);
    if(ret == 0)
    {
        task_started = 1;
        wdg_id = soft_wdg_register("serial");
        if(wdg_id < 0)
        {
            LOG(ERR, "serial task register soft wdg failed\n");
        }
#if !CFG_PORT_SHARE_CONSOLE
        /*
         * 开机默认就把 UART1 切到配置口：上位机串口连上即可用，不需要按按键。
         * 控制台和日志会一起摘到 nullcon，uart1 上只有配置帧，应答不会被日志打脏。
         * 需要看控制台时短按一下按键切回去。
         */
        if(serial_port_bll_config_mode(1) != 0)
        {
            LOG(ERR, "default config mode failed, console kept\n");
        }
#endif
    }
    return ret;
}

int serial_port_bll_config_mode_get(void)
{
    return config_mode;
}

/* 切换时板子的状态：控制台有没有被摘掉、串口口是不是开成了配置口。
 * 切换失败（比如配置口打不开）时要按这两个标志回退，不能只看 config_mode。 */
static int console_off;
static int port_on;

static int config_mode_on(void)
{
    if(port_on)
    {
        return 0;
    }
    /*
     * 顺序不能反：先摘控制台，uart1 上控制台和 shell 的两次引用都释放、
     * 驱动缓冲被释放之后，才能按配置口的参数（115200 8N1、1536 字节缓冲）重新打开。
     * 先打开再摘控制台会把刚打开的端口又关掉：引用归零，接收回调被清空、RX 中断关闭，
     * 表现是数据到了芯片（IDLE 置位）但串口任务收不到事件。
     */
    board_console_detach();
    console_off = 1;
    if(init_event(SERIAL_RECV_EVENT_0 + SERIAL_PORT_CONFIG) < 0)
    {
        LOG(ERR, "config mode: create event failed, switch aborted\n");
        goto __rollback;
    }
    if(!serial_port_config_open())
    {
        goto __rollback;
    }
    port_on = 1;
    port_active[SERIAL_PORT_CONFIG] = 1;
    config_mode = 1;
    LOG(INFO, "console detached, uart1 switched to config port\n");
    return 0;

__rollback:
    if(port_on)
    {
        port_active[SERIAL_PORT_CONFIG] = 0;
        serial_port_config_close();
        port_on = 0;
    }
    if(console_off)
    {
        board_console_attach();
        console_off = 0;
    }
    config_mode = 0;
    LOG(ERR, "config mode: switch aborted, console kept\n");
    return -1;
}

static void config_mode_off(void)
{
    if(config_mode)
    {
        /* 先清标志再关端口：串口任务在互斥量上等，清完标志就不会再读这个端口 */
        port_active[SERIAL_PORT_CONFIG] = 0;
        serial_port_config_close();
        port_on = 0;
        config_mode = 0;
    }
    if(console_off)
    {
        board_console_attach();
        console_off = 0;
    }
    LOG(INFO, "uart1 switched back to console\n");
}

int serial_port_bll_config_mode(int on)
{
    int ret;

    if(!task_started)
    {
        LOG(ERR, "switch config mode: serial task not running\n");
        return -1;
    }
    /* 等锁期间串口任务不该被软狗判成卡死 */
    soft_wdg_allow(wdg_id, MUX_WDG_MARGIN_MS);
    rt_mutex_take(mux, RT_WAITING_FOREVER);
    if(on)
    {
        ret = config_mode ? 0 : config_mode_on();
    }
    else
    {
        config_mode_off();
        ret = 0;
    }
    rt_mutex_release(mux);
    return ret;
}

/* 串口业务任务是否已创建（设备状态页用） */
int serial_port_bll_running(void)
{
    return task_started;
}
