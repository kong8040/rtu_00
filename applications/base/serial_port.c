#include <stdint.h>
#include <string.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/event.h"
#include "common/common.h"
#include "config/config.h"
#include "base/indicator.h"
#include "board_uart.h"
#include "serial_port.h"

/* 板级端口数必须等于业务口数加一个上位机口 */
typedef char serial_port_count_check[(BOARD_UART_COUNT == SERIAL_PORT_TOTAL) ? 1 : -1];

#define SERIAL_BIZ_DRV_RXBUF    512     /* 驱动接收缓冲 */
#define SERIAL_CFG_DRV_RXBUF    1536
#define SERIAL_CFG_BAUD         115200  /* 上位机口固定参数 8N1 */

serial_port_mng_t serial_port_mng[SERIAL_PORT_TOTAL];

static uint8_t biz_recv_buf[MAX_SERIAL_PORT_NUM][SERIAL_BIZ_RECV_SIZE];
static uint8_t biz_send_buf[MAX_SERIAL_PORT_NUM][SERIAL_BIZ_SEND_SIZE];
static uint8_t cfg_recv_buf[SERIAL_CFG_RECV_SIZE];
static uint32_t port_baud[SERIAL_PORT_TOTAL];

/* 帧间隔：约 3.5 个字符时间（每字符按 11 位），向上取整，下限 2ms */
static uint32_t frame_gap_ms(uint32_t baud)
{
    uint32_t t;

    if(baud == 0) baud = 9600;
    t = (38500 + baud - 1) / baud;
    return t < 2 ? 2 : t;
}

/* 收到数据的通知，在驱动上下文调用，只发事件 */
static void rx_notify(int id)
{
    send_event(SERIAL_RECV_EVENT_0 + id);
}

int serial_port_is_ready(uint8_t id)
{
    return id < SERIAL_PORT_TOTAL && serial_port_mng[id].ready;
}

int serial_port_recv(uint8_t id)
{
    serial_port_mng_t *m;
    uint8_t scratch[16];
    uint32_t gap;
    uint16_t len = 0, space;
    int n, overflow = 0;

    if(!serial_port_is_ready(id)) return -1;
    m = &serial_port_mng[id];
    gap = frame_gap_ms(port_baud[id]);

    indicator_serial(1);
    for(;;)
    {
        space = (uint16_t)(m->recv_size - len);
        if(space > 0)
        {
            n = board_uart_read(id, m->recv_buf + len, space);
            if(n > 0) len = (uint16_t)(len + n);
        }
        else
        {
            /* 缓冲已满，把后面的数据读走丢掉，避免写穿 */
            n = board_uart_read(id, scratch, sizeof(scratch));
            if(n > 0) overflow = 1;
        }
        if(n <= 0) break;
        delay_ms(gap);
    }
    indicator_serial(0);

    if(overflow)
    {
        m->recv_len = 0;
        m->drop_cnt++;
        LOG(ERR, "serial:%d recv frame exceeds %d bytes, dropped\n", id, m->recv_size);
        return -2;
    }
    m->recv_len = len;
    return len;
}

int serial_port_send(uint8_t id, const uint8_t *buf, uint16_t len)
{
    if(buf == NULL)
    {
        LOG(ERR, "input parameter is null\n");
        return -1;
    }
    if(!serial_port_is_ready(id)) return -1;
    return board_uart_write(id, buf, len);
}

/* 打开上位机配置口（UART1）。开机时 CFG_PORT_SHARE_CONSOLE 为 1 不调用，由按键切换时调用 */
static int open_config_port(void)
{
    serial_port_mng_t *m = &serial_port_mng[SERIAL_PORT_CONFIG];
    int ret;

    m->recv_buf = cfg_recv_buf;
    m->recv_size = SERIAL_CFG_RECV_SIZE;
    port_baud[SERIAL_PORT_CONFIG] = SERIAL_CFG_BAUD;
    ret = board_uart_open(SERIAL_PORT_CONFIG, SERIAL_CFG_BAUD, 8, 1, BOARD_UART_PARITY_NONE,
                          SERIAL_CFG_DRV_RXBUF);
    if(ret == BOARD_UART_OK)
    {
        m->ready = 1;
        return 1;
    }
    LOG(ERR, "config port open failed:%d, skipped\n", ret);
    return 0;
}

int serial_port_config_open(void)
{
    if(serial_port_mng[SERIAL_PORT_CONFIG].ready)
    {
        return 1;
    }
    return open_config_port();
}

void serial_port_config_close(void)
{
    board_uart_close(SERIAL_PORT_CONFIG);
    serial_port_mng[SERIAL_PORT_CONFIG].ready = 0;
    serial_port_mng[SERIAL_PORT_CONFIG].recv_len = 0;
    serial_port_mng[SERIAL_PORT_CONFIG].drop_cnt = 0;
}

int init_serial_port(void)
{
    serial_port_mng_t *m;
    int i, ret, ready = 0;
    int biz_num = option.serial_num;

    board_uart_set_rx_cb(rx_notify);
    memset(serial_port_mng, 0, sizeof(serial_port_mng));
    if(biz_num > MAX_SERIAL_PORT_NUM) biz_num = MAX_SERIAL_PORT_NUM;

    for(i = 0; i < biz_num; i++)
    {
        m = &serial_port_mng[i];
        m->recv_buf = biz_recv_buf[i];
        m->send_buf = biz_send_buf[i];
        m->recv_size = SERIAL_BIZ_RECV_SIZE;
        m->send_size = SERIAL_BIZ_SEND_SIZE;
        port_baud[i] = serial_port_cfg[i].baud_rate;
        ret = board_uart_open(i, serial_port_cfg[i].baud_rate, serial_port_cfg[i].data_bits,
                              serial_port_cfg[i].stop_bits, serial_port_cfg[i].parity,
                              SERIAL_BIZ_DRV_RXBUF);
        if(ret == BOARD_UART_OK)
        {
            m->ready = 1;
            ready++;
        }
        else
        {
            LOG(ERR, "serial:%d open failed:%d, skipped\n", i, ret);
        }
    }

    /*
     * 配置口不在这里打开：控制台和配置口是同一个 uart1 设备，这里直接 open 会和控制台
     * 抢同一个驱动，日志会混进应答里。统一入口是 serial_port_bll 的 config_mode_on()：
     * 先把控制台摘到 nullcon，再按配置口参数重新打开。这里只把缓冲和波特率准备好。
     */
    m = &serial_port_mng[SERIAL_PORT_CONFIG];
    m->recv_buf = cfg_recv_buf;
    m->recv_size = SERIAL_CFG_RECV_SIZE;
    port_baud[SERIAL_PORT_CONFIG] = SERIAL_CFG_BAUD;
#if !CFG_PORT_SHARE_CONSOLE
    ready++;    /* 开机就由 bll 切到配置口，算一个可用端口 */
#endif
    return ready;
}
