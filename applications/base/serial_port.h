#ifndef _SERIAL_PORT_H_
#define _SERIAL_PORT_H_

#include <stdint.h>

#include "common/common.h"

/*
 * 串口收发：缓冲、按字符间隔组帧、指示灯。硬件访问全部走 board_uart。
 * 端口编号：0 ~ MAX_SERIAL_PORT_NUM-1 是业务口，SERIAL_PORT_CONFIG 是上位机配置口。
 * 上位机配置口固定参数，不进 serial_port_cfg[]。
 */
#define SERIAL_PORT_CONFIG      MAX_SERIAL_PORT_NUM
#define SERIAL_PORT_TOTAL       (MAX_SERIAL_PORT_NUM + 1)

#define SERIAL_BIZ_RECV_SIZE    256     /* 业务口接收缓冲，暂定 */
#define SERIAL_BIZ_SEND_SIZE    256     /* 业务口发送缓冲，暂定 */
#define SERIAL_CFG_RECV_SIZE    1300    /* 上位机口接收缓冲，网口同值，不会 IP 分片 */

/*
 * 0：开机时 UART1 作上位机配置口（默认）。控制台和日志一起摘到 nullcon，
 *    这条线上只有配置帧，应答不会被日志打脏，上位机插上串口就能连。
 * 1：开机时 UART1 留给控制台，配置口不打开（以前调试期的默认值）。
 * 两个值都不影响运行时的按键切换：短按可以在配置口和控制台之间来回切（见 serial_port_bll）。
 */
#define CFG_PORT_SHARE_CONSOLE  0

typedef struct
{
    uint8_t *send_buf;      /* 上位机口没有发送缓冲，应答缓冲由调用者按需分配 */
    uint8_t *recv_buf;
    uint16_t send_len;
    uint16_t recv_len;
    uint16_t send_size;
    uint16_t recv_size;
    uint8_t ready;          /* 1：端口已打开可用 */
    uint32_t drop_cnt;      /* 接收缓冲放不下而丢弃的帧数 */
}serial_port_mng_t;
extern serial_port_mng_t serial_port_mng[];

/*
 * 接收一帧：读到数据间隔超过约 3.5 个字符时间视为一帧结束。
 * 返回：> 0 帧长，0 没有数据，< 0 出错（端口不可用，或帧超过缓冲被丢弃）
 */
int serial_port_recv(uint8_t id);

/* 发送：返回实际写出的字节数，< 0 出错 */
int serial_port_send(uint8_t id, const uint8_t *buf, uint16_t len);

/* 端口是否可用 */
int serial_port_is_ready(uint8_t id);

/* 按 option.serial_num 和配置打开各端口，找不到设备的端口标记为不可用。返回可用端口数 */
int init_serial_port(void);

/*
 * 运行中打开/关闭上位机配置口（UART1，固定 115200 8N1）。
 * 打开时假定 UART1 当前没有被控制台占用（调用者负责先摘掉控制台）。
 * serial_port_config_open 返回正数表示端口可用，<=0 表示失败但配置口缓冲已接好。
 */
int serial_port_config_open(void);
void serial_port_config_close(void);

#endif
