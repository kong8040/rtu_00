
#include <string.h>
#include <time.h>

#include "sys/sys_time.h"
#include "common/crc.h"
#include "config_tool.h"
#include "upgrade.h"

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

/* 生成应答头：CMD、ARG 与请求一致，STATUS 和错误码清零 */
static void reply_begin(uint8_t *out, const uint8_t *req)
{
    memset(out, 0, CFG_TOOL_HEADER);
    out[0] = '#';
    out[CMD] = req[CMD];
    out[ARG] = req[ARG];
}

/* 补 CRC 和结束符，data_len 是 DATA 部分的长度，返回整帧长度 */
static uint16_t reply_end(uint8_t *out, uint16_t data_len)
{
    uint16_t n = CFG_TOOL_HEADER + data_len;
    uint16_t crc = calculate_crc(out, n);

    out[n] = (uint8_t)crc;
    out[n + 1] = (uint8_t)(crc >> 8);
    out[n + 2] = '*';
    return n + 3;
}

static uint16_t reply_ok(uint8_t *out, const uint8_t *req, uint16_t data_len)
{
    reply_begin(out, req);
    return reply_end(out, data_len);
}

/* 失败应答：STATUS = 0xFF，错误码放在原来恒为 0 的第 4、5 字节，没有 DATA */
static uint16_t reply_error(uint8_t *out, const uint8_t *req, uint16_t code)
{
    reply_begin(out, req);
    out[STATUS] = 0xFF;
    out[ERRCODE] = (uint8_t)code;
    out[ERRCODE + 1] = (uint8_t)(code >> 8);
    return reply_end(out, 0);
}

/* 设备状态采集回调，由业务层在 main 里注册 */
static int (*status_fill)(uint8_t *out, uint16_t size);

void config_tool_set_status_hook(int (*fill)(uint8_t *out, uint16_t size))
{
    status_fill = fill;
}

/* 设备状态：DATA 是定长的 tool_status_t，内容由业务层填 */
static uint16_t do_status(const uint8_t *req, uint8_t *out, uint16_t out_size)
{
    tool_status_t st;   /* DATA 在帧里偏移 6 字节，不是 4 的倍数，
                         * 直接按结构体访问会触发非对齐异常，先填对齐的本地变量再拷贝 */

    if(out_size < CFG_TOOL_OVERHEAD + sizeof(st))
        return reply_error(out, req, CFG_TOOL_ERR_REPLY_SIZE);
    if(status_fill == NULL)
        return reply_error(out, req, CFG_TOOL_ERR_UNSUPPORTED);
    memset(&st, 0, sizeof(st));
    if(status_fill((uint8_t *)&st, sizeof(st)) != 0)
        return reply_error(out, req, CFG_TOOL_ERR_UNSUPPORTED);
    memcpy(out + DATA, &st, sizeof(st));
    return reply_ok(out, req, sizeof(st));
}

/* 在调用者的缓冲里先写好 DATA，再调用 reply_ok，所以 DATA 的起点固定是 out + DATA */
static uint16_t do_broadcast(const uint8_t *req, uint8_t *out, const char *local_ip)
{
    broadcast_reply_t r;

    memset(&r, 0, sizeof(r));
    if(local_ip != NULL)
    {
        strncpy(r.ip, local_ip, sizeof(r.ip) - 1);
    }
    strncpy(r.device_name, machine_cfg.device_name, sizeof(r.device_name) - 1);
    memcpy(&out[DATA], &r, sizeof(r));
    return reply_ok(out, req, sizeof(r));
}

static uint16_t do_connect(const uint8_t *req, uint8_t *out)
{
    connect_reply_t r;

    memset(&r, 0, sizeof(r));
    r.version_code = version_code;
    strncpy(r.device_model, machine_cfg.device_model, sizeof(r.device_model) - 1);
    r.cfg_ver = CFG_VER;
    r.cfg_len = (uint16_t)config_blob_size();
    memcpy(&out[DATA], &r, sizeof(r));
    return reply_ok(out, req, sizeof(r));
}

/* 解析并检查读写请求头，成功返回 0，失败返回应答错误码 */
static int parse_rw(const uint8_t *data, uint16_t dlen, uint16_t extra, rw_req_t *rw)
{
    if(dlen < sizeof(rw_req_t))
    {
        return CFG_TOOL_ERR_LENGTH;
    }
    rw->offset = rd16(data);
    rw->len = rd16(data + 2);
    if(rw->len == 0 || rw->len > CFG_TOOL_CHUNK)
    {
        return CFG_TOOL_ERR_RANGE;
    }
    /* WRITE 的数据区长度必须正好等于声明的 len，READ 不带数据 */
    if(dlen != sizeof(rw_req_t) + extra * rw->len)
    {
        return CFG_TOOL_ERR_LENGTH;
    }
    return 0;
}

static uint16_t do_read(const uint8_t *req, const uint8_t *data, uint16_t dlen,
                        uint8_t *out, uint16_t out_size)
{
    rw_req_t rw;
    int err = parse_rw(data, dlen, 0, &rw);

    if(err != 0)
    {
        return reply_error(out, req, (uint16_t)err);
    }
    if(CFG_TOOL_OVERHEAD + sizeof(rw_req_t) + rw.len > out_size)
    {
        return reply_error(out, req, CFG_TOOL_ERR_REPLY_SIZE);
    }
    if(config_blob_read(rw.offset, &out[DATA + sizeof(rw_req_t)], rw.len) != 0)
    {
        return reply_error(out, req, CFG_TOOL_ERR_RANGE);
    }
    memcpy(&out[DATA], &rw, sizeof(rw_req_t));
    return reply_ok(out, req, (uint16_t)(sizeof(rw_req_t) + rw.len));
}

static uint16_t do_write(const uint8_t *req, const uint8_t *data, uint16_t dlen, uint8_t *out)
{
    rw_req_t rw;
    int err = parse_rw(data, dlen, 1, &rw);

    if(err != 0)
    {
        return reply_error(out, req, (uint16_t)err);
    }
    if(config_blob_write(rw.offset, data + sizeof(rw_req_t), rw.len) != 0)
    {
        return reply_error(out, req, CFG_TOOL_ERR_RANGE);
    }
    memcpy(&out[DATA], &rw, sizeof(rw_req_t));
    return reply_ok(out, req, sizeof(rw_req_t));
}

/* 把写 Flash 的返回值转成应答：校验失败带上段号，其它按 Flash 错误处理 */
static uint16_t reply_save_result(const uint8_t *req, uint8_t *out, int ret)
{
    if(ret == 0)
    {
        return reply_ok(out, req, 0);
    }
    if(ret < CFG_COMMIT_ERR_VALIDATE && ret >= CFG_COMMIT_ERR_VALIDATE - 0xFF)
    {
        return reply_error(out, req, (uint16_t)(CFG_TOOL_ERR_VALIDATE | (CFG_COMMIT_ERR_VALIDATE - ret)));
    }
    return reply_error(out, req, CFG_TOOL_ERR_FLASH);
}

static uint16_t do_calibration(const uint8_t *req, const uint8_t *data, uint16_t dlen, uint8_t *out)
{
    calibration_time_data_t c;
    struct tm t;
    int ret;

    if(dlen != sizeof(calibration_time_data_t))
    {
        return reply_error(out, req, CFG_TOOL_ERR_LENGTH);
    }
    memcpy(&c, data, sizeof(c));
    memset(&t, 0, sizeof(t));
    t.tm_year = (int)c.year - 1900;
    t.tm_mon = (int)c.month - 1;
    t.tm_mday = c.day;
    t.tm_hour = c.hour;
    t.tm_min = c.minute;
    t.tm_sec = c.second;
    ret = sys_time_set(&t);
    if(ret != SYS_TIME_OK)
    {
        return reply_error(out, req, CFG_TOOL_ERR_TIME);
    }
    return reply_ok(out, req, 0);
}

int handle_config_tool(const uint8_t *buf, uint16_t len, uint8_t *out, uint16_t out_size,
                       const char *local_ip)
{
    const uint8_t *data;
    uint16_t dlen, crc;

    if(buf == NULL || out == NULL || out_size < CFG_TOOL_OVERHEAD)
    {
        return CFG_TOOL_DROP_BUFFER;
    }
    /* 先检查整帧，len 小于最小帧时下面的 len - 3 会下溢 */
    if(len < CFG_TOOL_OVERHEAD || buf[0] != '#' || buf[len - 1] != '*')
    {
        return CFG_TOOL_DROP_FRAME;
    }
    crc = calculate_crc(buf, len - 3);
    if(crc != (uint16_t)(buf[len - 3] | (buf[len - 2] << 8)))
    {
        return CFG_TOOL_DROP_CRC;
    }
    data = &buf[DATA];
    dlen = len - CFG_TOOL_OVERHEAD;

    switch(buf[CMD])
    {
    case BROADCAST_CMD:
        if(out_size < CFG_TOOL_OVERHEAD + sizeof(broadcast_reply_t))
            return reply_error(out, buf, CFG_TOOL_ERR_REPLY_SIZE);
        return do_broadcast(buf, out, local_ip);
    case CONNECT_CMD:
        if(out_size < CFG_TOOL_OVERHEAD + sizeof(connect_reply_t))
            return reply_error(out, buf, CFG_TOOL_ERR_REPLY_SIZE);
        return do_connect(buf, out);
    case READ_CMD:
        return do_read(buf, data, dlen, out, out_size);
    case WRITE_CMD:
        if(out_size < CFG_TOOL_OVERHEAD + sizeof(rw_req_t))
            return reply_error(out, buf, CFG_TOOL_ERR_REPLY_SIZE);
        return do_write(buf, data, dlen, out);
    case COMMIT_CMD:
        return reply_save_result(buf, out, config_blob_commit());
    case RESTORE_DEFAULT:
        /* 默认值写进暂存区和 Flash，和提交一样重启后生效 */
        return reply_save_result(buf, out, config_restore_default());
    case RESTART:
        return reply_ok(out, buf, 0);
    case CALIBRATION_TIME:
        return do_calibration(buf, data, dlen, out);
    case STATUS_CMD:
        return do_status(buf, out, out_size);
    case UPGRADE:
    {
        uint16_t uerr = CFG_TOOL_ERR_UNSUPPORTED;

        if(upgrade_chunk_handle(data, dlen, &uerr) != 0)
        {
            return reply_error(out, buf, uerr);
        }
        return reply_ok(out, buf, 0);
    }
    default:
        return reply_error(out, buf, CFG_TOOL_ERR_UNSUPPORTED);
    }
}
