
#include <string.h>

#include "mb.h"
#include "mb_slave.h"

#define GET_U16(p)  ((uint16_t)(((p)[0] << 8) | (p)[1]))

static int exception(uint8_t func, uint8_t code, uint8_t *rsp)
{
    rsp[0] = func | 0x80;
    rsp[1] = code;
    return 2;
}

/* 0x01 读线圈、0x02 读离散输入 */
static int read_bits(const mb_slave_ops_t *ops, uint8_t func, const uint8_t *req,
                     uint16_t len, uint8_t *rsp)
{
    int (*reader)(uint16_t) = (func == MB_READ_COILS) ? ops->read_coil : ops->read_discrete;
    uint16_t num = (func == MB_READ_COILS) ? ops->coil_num : ops->discrete_num;
    uint16_t addr, qty, bytes, i;
    int v;

    if(len != 5) return exception(func, MB_ILLEGAL_DATA_VALUE, rsp);
    addr = GET_U16(req + 1);
    qty = GET_U16(req + 3);
    if(qty == 0 || qty > MB_MAX_READ_BITS) return exception(func, MB_ILLEGAL_DATA_VALUE, rsp);
    if(reader == NULL || (uint32_t)addr + qty > num) return exception(func, MB_ILLEGAL_DATA_ADDRESS, rsp);

    bytes = (qty + 7) / 8;
    rsp[0] = func;
    rsp[1] = (uint8_t)bytes;
    memset(rsp + 2, 0, bytes);
    for(i = 0; i < qty; i++)
    {
        v = reader(addr + i);
        if(v < 0) return exception(func, MB_SLAVE_DEVICE_FAILURE, rsp);
        if(v) rsp[2 + i / 8] |= (uint8_t)(1 << (i % 8));
    }
    return 2 + bytes;
}

/* 0x03 读保持寄存器、0x04 读输入寄存器。保持寄存器没有数据，数量合法也回非法数据地址 */
static int read_regs(const mb_slave_ops_t *ops, uint8_t func, const uint8_t *req,
                     uint16_t len, uint8_t *rsp)
{
    uint16_t words[MB_MAX_READ_REGS];
    uint16_t addr, qty, i;

    if(len != 5) return exception(func, MB_ILLEGAL_DATA_VALUE, rsp);
    addr = GET_U16(req + 1);
    qty = GET_U16(req + 3);
    if(qty == 0 || qty > MB_MAX_READ_REGS) return exception(func, MB_ILLEGAL_DATA_VALUE, rsp);
    if(func != MB_READ_INPUT_REGISTERS || ops->read_input_regs == NULL ||
       (uint32_t)addr + qty > ops->input_reg_num)
    {
        return exception(func, MB_ILLEGAL_DATA_ADDRESS, rsp);
    }
    if(ops->read_input_regs(addr, qty, words) < 0)
    {
        return exception(func, MB_SLAVE_DEVICE_FAILURE, rsp);
    }
    rsp[0] = func;
    rsp[1] = (uint8_t)(qty * 2);
    for(i = 0; i < qty; i++)
    {
        rsp[2 + i * 2] = (uint8_t)(words[i] >> 8);
        rsp[3 + i * 2] = (uint8_t)words[i];
    }
    return 2 + qty * 2;
}

/* 0x05 写单个线圈，应答是请求的原样回显 */
static int write_single_coil(const mb_slave_ops_t *ops, const uint8_t *req,
                             uint16_t len, uint8_t *rsp)
{
    uint16_t addr, value;

    if(len != 5) return exception(MB_WRITE_SINGLE_COIL, MB_ILLEGAL_DATA_VALUE, rsp);
    addr = GET_U16(req + 1);
    value = GET_U16(req + 3);
    if(value != 0x0000 && value != 0xFF00)
    {
        return exception(MB_WRITE_SINGLE_COIL, MB_ILLEGAL_DATA_VALUE, rsp);
    }
    if(ops->write_coil == NULL || addr >= ops->coil_write_num)
    {
        return exception(MB_WRITE_SINGLE_COIL, MB_ILLEGAL_DATA_ADDRESS, rsp);
    }
    if(ops->write_coil(addr, value == 0xFF00) < 0)
    {
        return exception(MB_WRITE_SINGLE_COIL, MB_SLAVE_DEVICE_FAILURE, rsp);
    }
    memcpy(rsp, req, 5);
    return 5;
}

/* 0x0F 写多个线圈。先检查完所有条件再写，不会写一半 */
static int write_multiple_coils(const mb_slave_ops_t *ops, const uint8_t *req,
                                uint16_t len, uint8_t *rsp)
{
    uint16_t addr, qty, i;

    if(len < 6) return exception(MB_WRITE_MULTIPLE_COILS, MB_ILLEGAL_DATA_VALUE, rsp);
    addr = GET_U16(req + 1);
    qty = GET_U16(req + 3);
    if(qty == 0 || qty > MB_MAX_WRITE_BITS || req[5] != (qty + 7) / 8 || len != 6 + req[5])
    {
        return exception(MB_WRITE_MULTIPLE_COILS, MB_ILLEGAL_DATA_VALUE, rsp);
    }
    if(ops->write_coil == NULL || (uint32_t)addr + qty > ops->coil_write_num)
    {
        return exception(MB_WRITE_MULTIPLE_COILS, MB_ILLEGAL_DATA_ADDRESS, rsp);
    }
    for(i = 0; i < qty; i++)
    {
        if(ops->write_coil(addr + i, (req[6 + i / 8] >> (i % 8)) & 1) < 0)
        {
            return exception(MB_WRITE_MULTIPLE_COILS, MB_SLAVE_DEVICE_FAILURE, rsp);
        }
    }
    memcpy(rsp, req, 5);
    return 5;
}

/* 0x06、0x10 写保持寄存器：没有数据，长度和数量合法也回非法数据地址 */
static int write_regs(uint8_t func, const uint8_t *req, uint16_t len, uint8_t *rsp)
{
    uint16_t qty;

    if(func == MB_WRITE_SINGLE_REGISTER)
    {
        if(len != 5) return exception(func, MB_ILLEGAL_DATA_VALUE, rsp);
    }
    else
    {
        if(len < 6) return exception(func, MB_ILLEGAL_DATA_VALUE, rsp);
        qty = GET_U16(req + 3);
        if(qty == 0 || qty > MB_MAX_WRITE_REGS || req[5] != qty * 2 || len != 6 + req[5])
        {
            return exception(func, MB_ILLEGAL_DATA_VALUE, rsp);
        }
    }
    return exception(func, MB_ILLEGAL_DATA_ADDRESS, rsp);
}

int mb_slave_pdu(const mb_slave_ops_t *ops, const uint8_t *req, uint16_t req_len,
                 uint8_t *rsp, uint16_t rsp_size)
{
    uint8_t func;

    if(ops == NULL || req == NULL || rsp == NULL || req_len < 1 || rsp_size < MB_MAX_PDU_SIZE)
    {
        return 0;
    }
    func = req[0];
    switch(func)
    {
    case MB_READ_COILS:
    case MB_READ_DISCRETE_INPUTS:
        return read_bits(ops, func, req, req_len, rsp);
    case MB_READ_HOLDING_REGISTERS:
    case MB_READ_INPUT_REGISTERS:
        return read_regs(ops, func, req, req_len, rsp);
    case MB_WRITE_SINGLE_COIL:
        return write_single_coil(ops, req, req_len, rsp);
    case MB_WRITE_SINGLE_REGISTER:
    case MB_WRITE_MULTIPLE_REGISTERS:
        return write_regs(func, req, req_len, rsp);
    case MB_WRITE_MULTIPLE_COILS:
        return write_multiple_coils(ops, req, req_len, rsp);
    default:
        return exception(func, MB_ILLEGAL_FUNCTION, rsp);
    }
}
