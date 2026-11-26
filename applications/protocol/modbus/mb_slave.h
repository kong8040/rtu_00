
#ifndef _MB_SLAVE_H_
#define _MB_SLAVE_H_

#include <stdint.h>

/*
 * Modbus 从站协议核心：只处理 PDU（功能码加数据），不关心 RTU、TCP 的帧头帧尾，
 * 也不持有数据，读写都通过下面的回调直接落到数据源上。
 *
 * 地址都是从 0 开始的寄存器地址，范围由 *_num 决定：有效地址是 0 ~ num-1。
 * 回调返回负数表示数据源故障，协议核心会回异常码 0x04。
 * 保持寄存器（0x03、0x06、0x10）暂时没有数据，一律回非法数据地址。
 */
typedef struct
{
    uint16_t coil_num;              /* 线圈数量（读的地址范围） */
    uint16_t coil_write_num;        /* 可写的线圈数量（硬件实际的 DO 路数），写超出的地址回非法数据地址 */
    uint16_t discrete_num;          /* 离散输入数量 */
    uint16_t input_reg_num;         /* 输入寄存器数量（16 位寄存器的个数） */

    /* 读一个线圈、离散输入：返回 0 或 1 */
    int (*read_coil)(uint16_t addr);
    int (*read_discrete)(uint16_t addr);
    /* 一次读 num 个输入寄存器写进 out。放在一个回调里，让同一个 32 位值的两个寄存器取自同一次采样 */
    int (*read_input_regs)(uint16_t addr, uint16_t num, uint16_t *out);
    /* 写一个线圈，on 为 0 或 1 */
    int (*write_coil)(uint16_t addr, int on);
} mb_slave_ops_t;

/*
 * 处理一个请求 PDU，应答 PDU 写入 rsp。rsp_size 不得小于 MB_MAX_PDU_SIZE。
 * 返回应答 PDU 的长度（异常应答也在其中）；返回 0 表示不应答（请求为空、参数不对）。
 * 请求长度、数量、地址范围的检查都在这里，按协议顺序：功能码、长度和数量、地址。
 */
int mb_slave_pdu(const mb_slave_ops_t *ops, const uint8_t *req, uint16_t req_len,
                 uint8_t *rsp, uint16_t rsp_size);

#endif
