
#ifndef _MB_MASTER_H_
#define _MB_MASTER_H_

#include <stdint.h>

#include "config/config.h"
#include "data_pool/data.h"

/*
 * Modbus 主站的帧划分、取值换算、请求组包和应答解析，纯逻辑，不碰网络和系统。
 * TCP（MBAP）和 RTU（站号 + PDU + CRC）两种帧都有组包和解析，PDU 部分共用。
 *
 * 支持的点位：
 *   功能码 1、2（线圈、离散输入）：BOOL_TYPE，一位一个点
 *   功能码 3、4（保持、输入寄存器）：UINT16/INT16（1 个寄存器）、UINT32/INT32/FLOAT（2 个）、
 *                                    UINT64/INT64/DOUBLE（4 个），字节序固定大端（ABCD）
 * 字符串、WORD_BIT、8 位整型暂不支持，划分时跳过并记日志。
 */
#define MB_MASTER_MAX_REGS      125     /* 一帧最多读多少个寄存器 */
#define MB_MASTER_MAX_BITS      2000    /* 一帧最多读多少位 */
#define MB_MASTER_MAX_FRAMES    MAX_REG_NUM
#define MB_MASTER_DATA_SIZE     250     /* 一帧读应答的数据部分最大字节数 */
#define MB_MASTER_REQ_SIZE      270     /* 请求缓冲，够放最长的写多寄存器请求 */

/* 一个轮询帧：同一设备、同一功能码、地址连续的若干个点 */
typedef struct
{
    uint8_t unit;           /* 单元标识（设备号） */
    uint8_t func;           /* 读功能码 1~4 */
    uint16_t addr;          /* 起始地址 */
    uint16_t count;         /* 位数或寄存器数 */
    uint8_t first;          /* 第一个点在寄存器表里的下标，这一帧的点下标连续 */
    uint8_t points;         /* 这一帧包含的点数 */
} mb_poll_t;

/* 一个点占几个寄存器（位点返回 1）；不支持返回负数 */
int mb_master_reg_width(const register_cfg_t *r);

/* 入池时这个点的数据类型：ratio 不是 0 或 1 时，整型点位按 DOUBLE_TYPE 保存 */
uint8_t mb_master_out_type(const register_cfg_t *r);

/*
 * 按寄存器表划分轮询帧，遇到第一个未启用的点结束（与旧代码一致）。
 * 返回帧数，最多 max 个；放不下的点记日志后丢弃。不支持的点位跳过并记日志。
 */
int mb_master_plan(const register_cfg_t *regs, int n, mb_poll_t *out, int max);

/*
 * 从一帧读应答的数据部分取出一个点的值，乘以 ratio，填好 type、ratio、status。
 * 返回 0 成功，负数表示数据不够或点位不属于这一帧。
 */
int mb_master_extract(const register_cfg_t *r, const mb_poll_t *f,
                      const uint8_t *data, uint16_t len, data_t *out);

/* ---- TCP（MBAP）请求组包和应答解析。tid 是事务号，每次请求递增，应答必须带回同一个 ---- */

/* 组读请求，固定 12 字节。返回长度，参数错误返回 -1 */
int mb_master_build_read(const mb_poll_t *f, uint16_t tid, uint8_t *buf, int size);

/*
 * 解析读应答（buf 是 mb_tcp_frame_len 切好的完整一帧）。成功时 *data 指向数据部分、*data_len 是字节数。
 * 返回：0 成功；-1 帧头或长度不对；-2 从站返回异常（异常码在 buf[8]）；
 *       -3 事务号、单元标识或功能码对不上；-4 字节数和请求的数量对不上
 */
int mb_master_parse_read(const mb_poll_t *f, uint16_t tid, const uint8_t *buf, uint16_t len,
                         const uint8_t **data, uint16_t *data_len);

/*
 * 组写请求：value 除以 ratio 后按点位类型编码。线圈用 0x05，1 个寄存器用 0x06，多个寄存器用 0x10。
 * size 不得小于 MB_MASTER_WRITE_SIZE。返回请求长度；
 * -1 参数错误或点位不支持；-2 功能码 2、4 是只读的；-3 值超出类型范围或不是数
 */
#define MB_MASTER_WRITE_SIZE    21
int mb_master_build_write(const register_cfg_t *r, double value, uint16_t tid, uint8_t *buf, int size);

/*
 * 核对写应答：req 是 mb_master_build_write 组出的请求。返回：0 成功；-1 帧头或长度不对；
 * -2 从站返回异常；-3 事务号、单元标识或功能码对不上；-4 地址或数量（回显值）对不上
 */
int mb_master_parse_write(const uint8_t *req, const uint8_t *rsp, uint16_t rsp_len);

/* ---- RTU：站号 + PDU + CRC（低字节在前），没有事务号，靠站号和功能码对应 ---- */

/* 组读请求，固定 8 字节。返回长度，参数错误返回 -1 */
int mb_master_build_read_rtu(const mb_poll_t *f, uint8_t *buf, int size);

/*
 * 解析读应答（buf 是按帧间隔收下来的完整一帧）。成功时 *data 指向数据部分、*data_len 是字节数。
 * 返回：0 成功；-1 长度不够或 CRC 错；-2 从站返回异常（异常码在 buf[2]）；
 *       -3 站号或功能码对不上；-4 字节数和请求的数量对不上
 */
int mb_master_parse_read_rtu(const mb_poll_t *f, const uint8_t *buf, uint16_t len,
                             const uint8_t **data, uint16_t *data_len);

/* 组写请求（编码规则同 mb_master_build_write）。size 不得小于 MB_MASTER_WRITE_SIZE。返回值同 mb_master_build_write */
int mb_master_build_write_rtu(const register_cfg_t *r, double value, uint8_t *buf, int size);

/*
 * 核对写应答：req 是 mb_master_build_write_rtu 组出的请求。返回：0 成功；-1 长度不对或 CRC 错；
 * -2 从站返回异常；-3 站号或功能码对不上；-4 地址或数量（回显值）对不上
 */
int mb_master_parse_write_rtu(const uint8_t *req, const uint8_t *rsp, uint16_t rsp_len);

#endif
