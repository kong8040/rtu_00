
#include <string.h>

#include "common/crc.h"
#include "mb.h"
#include "mb_frame.h"

#define GET_U16(p)  ((uint16_t)(((p)[0] << 8) | (p)[1]))

int mb_rtu_handle(const mb_slave_ops_t *ops, uint8_t slave_addr,
                  const uint8_t *req, uint16_t req_len, uint8_t *rsp, uint16_t rsp_size)
{
    uint16_t crc;
    int pdu_len;

    /* 最短的帧是站号、功能码和两字节 CRC */
    if(req == NULL || rsp == NULL || req_len < 4 || req_len > MB_RTU_MAX_FRAME ||
       rsp_size < MB_RTU_MAX_FRAME)
    {
        return 0;
    }
    if(req[0] != slave_addr && req[0] != 0)
    {
        return 0;
    }
    /* CRC 在帧尾，低字节在前 */
    crc = calculate_crc(req, req_len - 2);
    if(crc != (uint16_t)((req[req_len - 1] << 8) | req[req_len - 2]))
    {
        return 0;
    }

    pdu_len = mb_slave_pdu(ops, req + 1, req_len - 3, rsp + 1, rsp_size - 3);
    if(pdu_len <= 0 || req[0] == 0)
    {
        return 0;
    }
    rsp[0] = req[0];
    crc = calculate_crc(rsp, pdu_len + 1);
    rsp[pdu_len + 1] = (uint8_t)crc;
    rsp[pdu_len + 2] = (uint8_t)(crc >> 8);
    return pdu_len + 3;
}

int mb_tcp_frame_len(const uint8_t *buf, uint16_t len)
{
    uint16_t field;

    if(buf == NULL || len < 6)
    {
        return 0;
    }
    if(GET_U16(buf + 2) != 0)
    {
        return -1;
    }
    /* 长度字段是单元标识加 PDU：最短 2（单元标识 + 功能码），最长 254 */
    field = GET_U16(buf + 4);
    if(field < 2 || field > 254)
    {
        return -2;
    }
    if(len < 6 + field)
    {
        return 0;
    }
    return 6 + field;
}

int mb_tcp_handle(const mb_slave_ops_t *ops, const uint8_t *req, uint16_t req_len,
                  uint8_t *rsp, uint16_t rsp_size)
{
    int pdu_len;

    if(req == NULL || rsp == NULL || req_len < 8 || req_len > MB_TCP_MAX_FRAME ||
       rsp_size < MB_TCP_MAX_FRAME)
    {
        return 0;
    }
    pdu_len = mb_slave_pdu(ops, req + 7, req_len - 7, rsp + 7, rsp_size - 7);
    if(pdu_len <= 0)
    {
        return 0;
    }
    memcpy(rsp, req, 4);                    /* 事务标识、协议标识 */
    rsp[4] = (uint8_t)((pdu_len + 1) >> 8); /* 长度字段 = 单元标识 + PDU */
    rsp[5] = (uint8_t)(pdu_len + 1);
    rsp[6] = req[6];
    return pdu_len + 7;
}
