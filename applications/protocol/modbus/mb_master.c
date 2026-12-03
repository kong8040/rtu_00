
#include <string.h>

#include "sys/log.h"
#include "common/crc.h"
#include "mb.h"
#include "mb_master.h"

/* ratio 为 0（配置没填）按 1 处理 */
static float ratio_of(const register_cfg_t *r)
{
    return (r->ratio == 0.0f) ? 1.0f : r->ratio;
}

int mb_master_reg_width(const register_cfg_t *r)
{
    if(r->device_id > 255 || r->addr > 65535)
    {
        return -1;
    }
    if(r->reg_type == MB_READ_COILS || r->reg_type == MB_READ_DISCRETE_INPUTS)
    {
        return (r->data_type == BOOL_TYPE) ? 1 : -1;
    }
    if(r->reg_type != MB_READ_HOLDING_REGISTERS && r->reg_type != MB_READ_INPUT_REGISTERS)
    {
        return -1;
    }
    switch(r->data_type)
    {
    case UINT16_TYPE:
    case INT16_TYPE:
        return 1;
    case UINT32_TYPE:
    case INT32_TYPE:
    case FLOAT_TYPE:
        return 2;
    case UINT64_TYPE:
    case INT64_TYPE:
    case DOUBLE_TYPE:
        return 4;
    default:
        return -1;
    }
}

uint8_t mb_master_out_type(const register_cfg_t *r)
{
    if(r->data_type == BOOL_TYPE || r->data_type == FLOAT_TYPE || r->data_type == DOUBLE_TYPE)
    {
        return r->data_type;
    }
    if(ratio_of(r) == 1.0f)
    {
        return r->data_type;
    }
    return DOUBLE_TYPE;
}

int mb_master_plan(const register_cfg_t *regs, int n, mb_poll_t *out, int max)
{
    int i, w, cnt = 0, limit;
    uint32_t next = 0;      /* 当前帧后面第一个连续地址 */
    mb_poll_t *cur = NULL;

    if(regs == NULL || out == NULL || n <= 0 || max <= 0)
    {
        return 0;
    }
    for(i = 0; i < n && i < 255; i++)
    {
        if(!regs[i].enable)
        {
            break;
        }
        w = mb_master_reg_width(&regs[i]);
        if(w < 0 || regs[i].addr + (uint32_t)w > 65536)
        {
            LOG(ERR, "master point %d (%.15s) unsupported (func %d, type %d), skipped\n",
                i, regs[i].tag, regs[i].reg_type, regs[i].data_type);
            cur = NULL;
            continue;
        }
        limit = (regs[i].reg_type <= MB_READ_DISCRETE_INPUTS) ? MB_MASTER_MAX_BITS : MB_MASTER_MAX_REGS;
        if(cur != NULL && cur->unit == (uint8_t)regs[i].device_id && cur->func == regs[i].reg_type &&
           (uint32_t)regs[i].addr == next && (int)cur->count + w <= limit)
        {
            cur->count = (uint16_t)(cur->count + w);
            cur->points++;
            next += (uint32_t)w;
            continue;
        }
        if(cnt >= max)
        {
            LOG(ERR, "master frames exceed %d, point %d and later dropped\n", max, i);
            break;
        }
        cur = &out[cnt++];
        cur->unit = (uint8_t)regs[i].device_id;
        cur->func = regs[i].reg_type;
        cur->addr = (uint16_t)regs[i].addr;
        cur->count = (uint16_t)w;
        cur->first = (uint8_t)i;
        cur->points = 1;
        next = (uint32_t)regs[i].addr + (uint32_t)w;
    }
    return cnt;
}

int mb_master_extract(const register_cfg_t *r, const mb_poll_t *f,
                      const uint8_t *data, uint16_t len, data_t *out)
{
    int w, i;
    uint32_t off;
    uint64_t raw = 0;
    float k;
    double dv = 0;
    uint32_t t32;

    if(r == NULL || f == NULL || data == NULL || out == NULL)
    {
        return -1;
    }
    memset(out, 0, sizeof(*out));
    w = mb_master_reg_width(r);
    if(w < 0 || r->addr < f->addr)
    {
        return -1;
    }
    off = (uint32_t)(r->addr - f->addr);
    if(off + (uint32_t)w > f->count)
    {
        return -1;
    }
    k = ratio_of(r);
    out->type = mb_master_out_type(r);
    out->ratio = r->ratio;
    out->status = 1;

    if(r->data_type == BOOL_TYPE)
    {
        if((off >> 3) >= len)
        {
            return -1;
        }
        out->n_data.bool_data = (data[off >> 3] >> (off & 7)) & 1;
        return 0;
    }
    if((off + (uint32_t)w) * 2 > len)
    {
        return -1;
    }
    for(i = 0; i < w * 2; i++)
    {
        raw = (raw << 8) | data[off * 2 + (uint32_t)i];
    }

    /* 浮点型保持原类型，直接乘 ratio；整型 ratio 为 1 时保持原值，否则换成 DOUBLE */
    switch(r->data_type)
    {
    case FLOAT_TYPE:
        t32 = (uint32_t)raw;
        memcpy(&out->n_data.float_data, &t32, 4);
        out->n_data.float_data *= k;
        return 0;
    case DOUBLE_TYPE:
        memcpy(&out->n_data.double_data, &raw, 8);
        out->n_data.double_data *= (double)k;
        return 0;
    case UINT16_TYPE: out->n_data.u16_data = (uint16_t)raw; dv = (uint16_t)raw; break;
    case INT16_TYPE:  out->n_data.i16_data = (int16_t)raw;  dv = (int16_t)raw;  break;
    case UINT32_TYPE: out->n_data.u32_data = (uint32_t)raw; dv = (uint32_t)raw; break;
    case INT32_TYPE:  out->n_data.i32_data = (int32_t)raw;  dv = (int32_t)raw;  break;
    case UINT64_TYPE: out->n_data.u64_data = raw;           dv = (double)raw;   break;
    case INT64_TYPE:  out->n_data.i64_data = (int64_t)raw;  dv = (double)(int64_t)raw; break;
    default:
        return -1;
    }
    if(out->type == DOUBLE_TYPE)
    {
        out->n_data.double_data = dv * (double)k;
    }
    return 0;
}

/* ---- TCP（MBAP）请求组包和应答解析 ---- */

static void put_mbap(uint8_t *buf, uint16_t tid, uint16_t mlen)
{
    buf[0] = (uint8_t)(tid >> 8);
    buf[1] = (uint8_t)tid;
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = (uint8_t)(mlen >> 8);
    buf[5] = (uint8_t)mlen;
}

int mb_master_build_read(const mb_poll_t *f, uint16_t tid, uint8_t *buf, int size)
{
    if(f == NULL || buf == NULL || size < 12)
    {
        return -1;
    }
    put_mbap(buf, tid, 6);
    buf[6] = f->unit;
    buf[7] = f->func;
    buf[8] = (uint8_t)(f->addr >> 8);
    buf[9] = (uint8_t)f->addr;
    buf[10] = (uint8_t)(f->count >> 8);
    buf[11] = (uint8_t)f->count;
    return 12;
}

int mb_master_parse_read(const mb_poll_t *f, uint16_t tid, const uint8_t *buf, uint16_t len,
                         const uint8_t **data, uint16_t *data_len)
{
    uint16_t mlen, expect;

    if(f == NULL || buf == NULL || data == NULL || data_len == NULL || len < 9)
    {
        return -1;
    }
    if(buf[2] != 0 || buf[3] != 0)
    {
        return -1;
    }
    mlen = (uint16_t)((buf[4] << 8) | buf[5]);
    if(mlen != (uint16_t)(len - 6))
    {
        return -1;
    }
    if((uint16_t)((buf[0] << 8) | buf[1]) != tid || buf[6] != f->unit)
    {
        return -3;
    }
    if(buf[7] == (uint8_t)(f->func | 0x80))
    {
        return -2;
    }
    if(buf[7] != f->func)
    {
        return -3;
    }
    expect = (f->func <= MB_READ_DISCRETE_INPUTS) ? (uint16_t)((f->count + 7) / 8) : (uint16_t)(f->count * 2);
    if(buf[8] != expect || len != (uint16_t)(9 + expect))
    {
        return -4;
    }
    *data = &buf[9];
    *data_len = expect;
    return 0;
}

/* 四舍五入到整数，调用者再按类型范围检查后强转 */
static double round_half(double v)
{
    return (v >= 0) ? (v + 0.5) : (v - 0.5);
}

/* 把整型值按点位类型编码成原始位，范围不对返回 -3 */
static int encode_value(const register_cfg_t *r, double scaled, uint64_t *raw)
{
    double v;
    float f;
    uint32_t t32;

    if(scaled != scaled)
    {
        return -3;
    }
    v = round_half(scaled);
    switch(r->data_type)
    {
    case UINT16_TYPE:
        if(v < 0 || v >= 65536.0) return -3;
        *raw = (uint16_t)v;
        return 0;
    case INT16_TYPE:
        if(v < -32768.0 || v >= 32768.0) return -3;
        *raw = (uint16_t)(int16_t)v;
        return 0;
    case UINT32_TYPE:
        if(v < 0 || v >= 4294967296.0) return -3;
        *raw = (uint32_t)v;
        return 0;
    case INT32_TYPE:
        if(v < -2147483648.0 || v >= 2147483648.0) return -3;
        *raw = (uint32_t)(int32_t)v;
        return 0;
    case UINT64_TYPE:
        if(v < 0 || v >= 18446744073709551616.0) return -3;
        *raw = (uint64_t)v;
        return 0;
    case INT64_TYPE:
        if(v < -9223372036854775808.0 || v >= 9223372036854775808.0) return -3;
        *raw = (uint64_t)(int64_t)v;
        return 0;
    case FLOAT_TYPE:
        f = (float)scaled;
        memcpy(&t32, &f, 4);
        *raw = t32;
        return 0;
    case DOUBLE_TYPE:
        memcpy(raw, &scaled, 8);
        return 0;
    default:
        return -1;
    }
}

int mb_master_build_write(const register_cfg_t *r, double value, uint16_t tid, uint8_t *buf, int size)
{
    int w, i, ret;
    uint64_t raw = 0;

    if(r == NULL || buf == NULL || size < MB_MASTER_WRITE_SIZE)
    {
        return -1;
    }
    w = mb_master_reg_width(r);
    if(w < 0)
    {
        return -1;
    }
    if(r->reg_type == MB_READ_DISCRETE_INPUTS || r->reg_type == MB_READ_INPUT_REGISTERS)
    {
        return -2;
    }
    buf[6] = (uint8_t)r->device_id;
    buf[8] = (uint8_t)(r->addr >> 8);
    buf[9] = (uint8_t)r->addr;

    if(r->reg_type == MB_READ_COILS)
    {
        if(value != value)
        {
            return -3;
        }
        put_mbap(buf, tid, 6);
        buf[7] = MB_WRITE_SINGLE_COIL;
        buf[10] = (value != 0) ? 0xFF : 0x00;
        buf[11] = 0x00;
        return 12;
    }

    ret = encode_value(r, value / (double)ratio_of(r), &raw);
    if(ret < 0)
    {
        return ret;
    }
    if(w == 1)
    {
        put_mbap(buf, tid, 6);
        buf[7] = MB_WRITE_SINGLE_REGISTER;
        buf[10] = (uint8_t)(raw >> 8);
        buf[11] = (uint8_t)raw;
        return 12;
    }
    put_mbap(buf, tid, (uint16_t)(7 + w * 2));
    buf[7] = MB_WRITE_MULTIPLE_REGISTERS;
    buf[10] = 0;
    buf[11] = (uint8_t)w;
    buf[12] = (uint8_t)(w * 2);
    for(i = 0; i < w * 2; i++)
    {
        buf[13 + i] = (uint8_t)(raw >> (8 * (w * 2 - 1 - i)));
    }
    return 13 + w * 2;
}

int mb_master_parse_write(const uint8_t *req, const uint8_t *rsp, uint16_t rsp_len)
{
    uint16_t mlen;

    if(req == NULL || rsp == NULL || rsp_len < 9)
    {
        return -1;
    }
    if(rsp[2] != 0 || rsp[3] != 0)
    {
        return -1;
    }
    mlen = (uint16_t)((rsp[4] << 8) | rsp[5]);
    if(mlen != (uint16_t)(rsp_len - 6))
    {
        return -1;
    }
    if(rsp[0] != req[0] || rsp[1] != req[1] || rsp[6] != req[6])
    {
        return -3;
    }
    if(rsp[7] == (uint8_t)(req[7] | 0x80))
    {
        return -2;
    }
    if(rsp_len != 12 || rsp[7] != req[7])
    {
        return -3;
    }
    /* 0x05、0x06 回显地址和值，0x10 回显地址和数量，位置都在 8~11 */
    if(memcmp(&rsp[8], &req[8], 4) != 0)
    {
        return -4;
    }
    return 0;
}

/* ---- RTU ---- */

/* 在 buf[0..len-3] 后面补两字节 CRC（低字节在前），返回总长度 len */
static void put_crc(uint8_t *buf, int len)
{
    uint16_t crc = calculate_crc(buf, (uint16_t)(len - 2));

    buf[len - 2] = (uint8_t)crc;
    buf[len - 1] = (uint8_t)(crc >> 8);
}

/* 检查帧尾 CRC，len 含 CRC */
static int crc_ok(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = calculate_crc(buf, (uint16_t)(len - 2));

    return buf[len - 2] == (uint8_t)crc && buf[len - 1] == (uint8_t)(crc >> 8);
}

int mb_master_build_read_rtu(const mb_poll_t *f, uint8_t *buf, int size)
{
    if(f == NULL || buf == NULL || size < 8)
    {
        return -1;
    }
    buf[0] = f->unit;
    buf[1] = f->func;
    buf[2] = (uint8_t)(f->addr >> 8);
    buf[3] = (uint8_t)f->addr;
    buf[4] = (uint8_t)(f->count >> 8);
    buf[5] = (uint8_t)f->count;
    put_crc(buf, 8);
    return 8;
}

int mb_master_parse_read_rtu(const mb_poll_t *f, const uint8_t *buf, uint16_t len,
                             const uint8_t **data, uint16_t *data_len)
{
    uint16_t expect;

    if(f == NULL || buf == NULL || data == NULL || data_len == NULL || len < 5)
    {
        return -1;
    }
    if(!crc_ok(buf, len))
    {
        return -1;
    }
    if(buf[0] != f->unit)
    {
        return -3;
    }
    if(buf[1] == (uint8_t)(f->func | 0x80))
    {
        return len == 5 ? -2 : -1;
    }
    if(buf[1] != f->func)
    {
        return -3;
    }
    expect = (f->func <= MB_READ_DISCRETE_INPUTS) ? (uint16_t)((f->count + 7) / 8) : (uint16_t)(f->count * 2);
    if(buf[2] != expect || len != (uint16_t)(5 + expect))
    {
        return -4;
    }
    *data = &buf[3];
    *data_len = expect;
    return 0;
}

int mb_master_build_write_rtu(const register_cfg_t *r, double value, uint8_t *buf, int size)
{
    uint8_t tcp[MB_MASTER_WRITE_SIZE];
    int n, pdu_len;

    if(buf == NULL || size < MB_MASTER_WRITE_SIZE)
    {
        return -1;
    }
    /* PDU 的编码和 TCP 完全一样：先按 TCP 组一次，取出站号和 PDU，换成 RTU 的帧头帧尾 */
    n = mb_master_build_write(r, value, 0, tcp, sizeof(tcp));
    if(n < 0)
    {
        return n;
    }
    pdu_len = n - 7;
    buf[0] = tcp[6];
    memcpy(&buf[1], &tcp[7], (size_t)pdu_len);
    put_crc(buf, pdu_len + 3);
    return pdu_len + 3;
}

int mb_master_parse_write_rtu(const uint8_t *req, const uint8_t *rsp, uint16_t rsp_len)
{
    if(req == NULL || rsp == NULL || rsp_len < 5)
    {
        return -1;
    }
    if(!crc_ok(rsp, rsp_len))
    {
        return -1;
    }
    if(rsp[0] != req[0])
    {
        return -3;
    }
    if(rsp[1] == (uint8_t)(req[1] | 0x80))
    {
        return rsp_len == 5 ? -2 : -1;
    }
    if(rsp_len != 8 || rsp[1] != req[1])
    {
        return -3;
    }
    /* 0x05、0x06 回显地址和值，0x10 回显地址和数量，位置都在 2~5 */
    if(memcmp(&rsp[2], &req[2], 4) != 0)
    {
        return -4;
    }
    return 0;
}
