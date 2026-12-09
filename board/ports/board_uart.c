#include <rtthread.h>
#include <rtdevice.h>

#include "board_uart.h"

/*
 * 测试开关：1 时业务口 0 映射到控制台串口 uart1，用来在 UART2 的 RS485 不通时测业务口逻辑。
 * 这时 shell 收不到输入、日志和 Modbus 帧混在同一根线上，只用于测试，提交的版本必须是 0。
 */
#define BOARD_TEST_BIZ_ON_CONSOLE   0

/*
 * 临时测试开关：1 时把上位机配置口映射到 uart2（USB 转 485 接在 COM6 上），
 * 业务口 0 同时停用。用来在没有 UART1 转串口的情况下测串口升级。提交前必须是 0。
 */
#define BOARD_TEST_CFG_ON_UART2     0

/* 下标就是端口编号；NULL 表示预留的端口，板子上没有 */
#if BOARD_TEST_CFG_ON_UART2
static const char *uart_name[BOARD_UART_COUNT] = { RT_NULL, RT_NULL, "uart2" };
#elif BOARD_TEST_BIZ_ON_CONSOLE
static const char *uart_name[BOARD_UART_COUNT] = { "uart1", RT_NULL, "uart1" };
#else
static const char *uart_name[BOARD_UART_COUNT] = { "uart2", RT_NULL, "uart1" };
#endif
static rt_device_t uart_dev[BOARD_UART_COUNT];
static board_uart_rx_cb_t rx_cb;

static rt_err_t rx_indicate(rt_device_t dev, rt_size_t size)
{
    int i;

    (void)size;
    for(i = 0; i < BOARD_UART_COUNT; i++)
    {
        if(dev == uart_dev[i])
        {
            if(rx_cb != RT_NULL)
                rx_cb(i);
            return RT_EOK;
        }
    }
    return -RT_ERROR;
}

void board_uart_set_rx_cb(board_uart_rx_cb_t cb)
{
    rx_cb = cb;
}

int board_uart_open(int id, uint32_t baud, uint8_t data_bits, uint8_t stop_bits,
                    uint8_t parity, uint16_t rx_bufsz)
{
    rt_device_t dev;
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;

    if(id < 0 || id >= BOARD_UART_COUNT || rx_bufsz == 0)
        return BOARD_UART_ERR_ARG;
    if(uart_name[id] == RT_NULL)
        return BOARD_UART_ERR_NO_PORT;
    if(uart_dev[id] != RT_NULL)
        return BOARD_UART_OK;

    dev = rt_device_find(uart_name[id]);
    if(dev == RT_NULL)
        return BOARD_UART_ERR_NO_DEV;

    config.baud_rate = baud;
    config.data_bits = data_bits;
    config.stop_bits = (stop_bits == 2) ? STOP_BITS_2 : STOP_BITS_1;
    if(parity == BOARD_UART_PARITY_ODD)
        config.parity = PARITY_ODD;
    else if(parity == BOARD_UART_PARITY_EVEN)
        config.parity = PARITY_EVEN;
    else
        config.parity = PARITY_NONE;
    config.rx_bufsz = rx_bufsz;
    /*
     * 发送缓冲要能装下整个最长应答。原来 64 字节，超过部分由驱动分多批搬进环形缓冲，
     * 批与批之间让出 CPU，实测 255 字节的应答在 115200 下分成 2 块、块间空档 17~23ms，
     * 9600 下分成 8 块、空档 42ms。Modbus RTU 规定帧内字符间隔不能超过 3.5 个字符时间
     * （115200 是 0.3ms、9600 是 3.65ms），空档超标后第三方主站会把一个应答当成多个坏帧丢弃。
     * 最长应答 = Modbus RTU 满帧 256 字节 + 安全余量，取 320（见 fix-log 第 44 节）
     */
    config.tx_bufsz = 320;

    rt_device_control(dev, RT_DEVICE_CTRL_CONFIG, &config);
    if(rt_device_open(dev, RT_DEVICE_FLAG_RX_NON_BLOCKING | RT_DEVICE_FLAG_TX_BLOCKING) != RT_EOK)
        return BOARD_UART_ERR_OPEN;

    uart_dev[id] = dev;
    rt_device_set_rx_indicate(dev, rx_indicate);
    return BOARD_UART_OK;
}

int board_uart_close(int id)
{
    if(id < 0 || id >= BOARD_UART_COUNT || uart_dev[id] == RT_NULL)
        return BOARD_UART_ERR_ARG;

    /* 先清接收通知再关：串口驱动关闭时会释放接收缓冲，回调里不能再碰它 */
    rt_device_set_rx_indicate(uart_dev[id], RT_NULL);
    rt_device_close(uart_dev[id]);
    uart_dev[id] = RT_NULL;
    return BOARD_UART_OK;
}

int board_uart_read(int id, uint8_t *buf, uint16_t size)
{
    if(id < 0 || id >= BOARD_UART_COUNT || buf == RT_NULL || uart_dev[id] == RT_NULL)
        return BOARD_UART_ERR_ARG;
    return (int)rt_device_read(uart_dev[id], 0, buf, size);
}

int board_uart_write(int id, const uint8_t *buf, uint16_t len)
{
    if(id < 0 || id >= BOARD_UART_COUNT || buf == RT_NULL || uart_dev[id] == RT_NULL)
        return BOARD_UART_ERR_ARG;
    return (int)rt_device_write(uart_dev[id], 0, buf, len);
}

