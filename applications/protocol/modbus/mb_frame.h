
#ifndef _MB_FRAME_H_
#define _MB_FRAME_H_

#include <stdint.h>

#include "mb_slave.h"

/*
 * Modbus RTU、TCP 的帧头帧尾处理，PDU 本身交给 mb_slave_pdu。
 * 返回值都是应答帧的长度，0 表示不应答。
 */

/* RTU 帧最长 256 字节（站号 1 + PDU 253 + CRC 2），应答缓冲不得小于它 */
#define MB_RTU_MAX_FRAME    256
/* TCP 帧最长 260 字节（MBAP 7 + PDU 253），应答缓冲不得小于它 */
#define MB_TCP_MAX_FRAME    260

/*
 * 处理一个完整的 RTU 请求帧（已按帧间隔切好）。
 * CRC 不对、站号不是 slave_addr 也不是广播地址 0 的帧不应答。
 * 广播地址的请求会执行，但不应答。
 */
int mb_rtu_handle(const mb_slave_ops_t *ops, uint8_t slave_addr,
                  const uint8_t *req, uint16_t req_len, uint8_t *rsp, uint16_t rsp_size);

/*
 * 在接收缓冲的开头找一个完整的 TCP 帧（按 MBAP 的长度字段分帧，处理粘包和拆包）。
 * 返回：大于 0 是这一帧的总长度；0 是数据还不够，继续收；
 *       负数是帧头非法（协议标识不是 0、长度字段超出范围），调用者应关闭这个连接。
 */
int mb_tcp_frame_len(const uint8_t *buf, uint16_t len);

/* 处理一个完整的 TCP 请求帧（长度由 mb_tcp_frame_len 给出）。单元标识不做限制，应答原样带回 */
int mb_tcp_handle(const mb_slave_ops_t *ops, const uint8_t *req, uint16_t req_len,
                  uint8_t *rsp, uint16_t rsp_size);

#endif
