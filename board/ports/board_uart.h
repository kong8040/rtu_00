#ifndef _BOARD_UART_H_
#define _BOARD_UART_H_

#include <stdint.h>

/*
 * 板级串口：所有对串口设备的访问都收在这里，业务层不出现 RT-Thread。
 * 端口编号：0 = 业务口 0（uart2），1 = 业务口 1（预留，当前板子没有），
 *           2 = 上位机配置口（uart1，固定参数，不进配置数组）。
 * 编号 2 必须等于 MAX_SERIAL_PORT_NUM。
 */
#define BOARD_UART_COUNT        3

/* 校验位取值与 config.h 的 NONE_VERIFY/ODD/EVEN 一致 */
#define BOARD_UART_PARITY_NONE  0
#define BOARD_UART_PARITY_ODD   1
#define BOARD_UART_PARITY_EVEN  2

#define BOARD_UART_OK           0
#define BOARD_UART_ERR_ARG      (-1)    /* 参数错误 */
#define BOARD_UART_ERR_NO_PORT  (-2)    /* 板子上没有这个端口（预留） */
#define BOARD_UART_ERR_NO_DEV   (-3)    /* 找不到串口设备 */
#define BOARD_UART_ERR_OPEN     (-4)    /* 打开失败 */

/* 接收通知：收到数据时在中断或驱动上下文调用，只能做发事件之类的轻量操作 */
typedef void (*board_uart_rx_cb_t)(int id);

void board_uart_set_rx_cb(board_uart_rx_cb_t cb);

/* 打开并配置端口，重复打开直接返回 BOARD_UART_OK */
int board_uart_open(int id, uint32_t baud, uint8_t data_bits, uint8_t stop_bits,
                    uint8_t parity, uint16_t rx_bufsz);

/* 关闭端口：清接收通知、关闭设备、清记录。端口没打开过返回参数错误 */
int board_uart_close(int id);

/* 读：返回实际读到的字节数，没有数据返回 0，端口无效返回负数 */
int board_uart_read(int id, uint8_t *buf, uint16_t size);

/* 写（阻塞）：返回实际写出的字节数，端口无效返回负数 */
int board_uart_write(int id, const uint8_t *buf, uint16_t len);

#endif
