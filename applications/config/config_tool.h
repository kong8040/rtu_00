
#ifndef _CONFIG_TOOL_H_
#define _CONFIG_TOOL_H_

#include <stdint.h>
#include "config.h"

/*
 * 上位机配置协议。传输层（UDP、串口）由调用者负责，这里只处理一帧请求并生成应答，
 * 不依赖网络层和 RT-Thread。
 *
 * 帧格式：'#' | CMD | ARG | STATUS | ERR_L | ERR_H | DATA... | CRC16(低字节在前) | '*'
 *   CRC16 覆盖从 '#' 到 DATA 末尾，Modbus 多项式。
 *   应答的 CMD、ARG 与请求相同。STATUS 为 0 表示成功，0xFF 表示失败，
 *   失败时 ERR_L/ERR_H 是 16 位错误码（见下）。
 *
 * 配置整块 config_blob_t 按偏移读写，每帧最多 CFG_TOOL_CHUNK 字节：
 *   READ   请求 DATA = rw_req_t；应答 DATA = rw_req_t + 数据
 *   WRITE  请求 DATA = rw_req_t + 数据，只写暂存区；应答 DATA = rw_req_t
 *   COMMIT 校验暂存区并写入 Flash，重启后生效
 */
#pragma pack(push, 4)

#define     TOOL_LISTEN_PORT     2025

#define CFG_TOOL_CHUNK          512     /* 每帧最多读写的字节数 */
#define CFG_TOOL_HEADER         6       /* '#' 到 DATA 之前 */
#define CFG_TOOL_OVERHEAD       9       /* 帧头 6 + CRC 2 + '*' 1 */
#define CFG_TOOL_MAX_REPLY      (CFG_TOOL_OVERHEAD + 4 + CFG_TOOL_CHUNK)   /* 4 为 rw_req_t 的大小 */
/* 升级命令一帧带一个 1 KB 的镜像块：cnt/len/isLast/crc/fileLength(20) + data(1024) */
#define CFG_TOOL_UPGRADE_DATA   1024
#define CFG_TOOL_MAX_UPGRADE    (CFG_TOOL_OVERHEAD + 20 + CFG_TOOL_UPGRADE_DATA)
/* 接收缓冲要按两者较大的来 */
#define CFG_TOOL_MAX_FRAME      CFG_TOOL_MAX_UPGRADE   /* 升级帧 1053 > 应答帧 525 */

enum
{
    CONFIG_TOOL_USE_UDP = 0,
    CONFIG_TOOL_USE_SERIAL_PORT = 1
};
enum cfg_pos
{
    CMD = 1,
    ARG = 2,
    STATUS = 3,
    ERRCODE = 4,
    DATA = 6,
};
enum cfg_cmd
{
    BROADCAST_CMD = 0,
    CONNECT_CMD = 1,
    READ_CMD = 2,
    WRITE_CMD = 3,
    RESTORE_DEFAULT = 4,
    RESTART = 5,
    CALIBRATION_TIME = 6,
    UPGRADE = 7,
    COMMIT_CMD = 8,
    STATUS_CMD = 9        /* 读设备状态，返回 tool_status_t */
};

/* 错误码，放在应答的 ERR_L/ERR_H */
#define CFG_TOOL_ERR_LENGTH         0x0001  /* 数据长度与命令要求不符 */
#define CFG_TOOL_ERR_RANGE          0x0002  /* offset、len 越界或为 0 */
#define CFG_TOOL_ERR_FLASH          0x0003  /* 写 Flash 失败 */
#define CFG_TOOL_ERR_UNSUPPORTED    0x0004  /* 命令不支持（升级暂未开放） */
#define CFG_TOOL_ERR_REPLY_SIZE     0x0005  /* 应答缓冲放不下 */
#define CFG_TOOL_ERR_TIME           0x0006  /* 时间非法或写入失败 */
#define CFG_TOOL_ERR_VALIDATE       0x0100  /* 提交校验失败，低 8 位是 config_validate 的段号 */

/* handle_config_tool 的负数返回值：这一帧不需要应答 */
#define CFG_TOOL_DROP_FRAME         (-1)    /* 不是一个完整的帧 */
#define CFG_TOOL_DROP_CRC           (-2)    /* CRC 校验失败 */
#define CFG_TOOL_DROP_BUFFER        (-3)    /* 应答缓冲小于最小帧 */

typedef struct
{
    uint16_t offset;
    uint16_t len;
}rw_req_t;

typedef struct
{
    char ip[20];
    char device_name[40];
}broadcast_reply_t;

typedef struct
{
    int version_code;
    char device_model[20];
    uint16_t cfg_ver;       /* config_blob_t 的版本，上位机必须一致 */
    uint16_t cfg_len;       /* config_blob_t 的大小 */
}connect_reply_t;

typedef struct
{
    uint16_t year;
    uint8_t month;          /* 1~12 */
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t reserved;
}calibration_time_data_t;

CFG_STATIC_ASSERT(rw_req_size, sizeof(rw_req_t) == 4);
CFG_STATIC_ASSERT(broadcast_size, sizeof(broadcast_reply_t) == 60);
CFG_STATIC_ASSERT(connect_size, sizeof(connect_reply_t) == 28);
CFG_STATIC_ASSERT(calibration_size, sizeof(calibration_time_data_t) == 8);

/* 设备状态应答的 DATA：定长结构，字段顺序和上位机的 ToolStatus 一致 */
#define CFG_TOOL_STATUS_SIZE    192
typedef struct
{
    uint32_t uptime_sec;
    uint16_t mqtt_port;
    uint8_t  flags;             /* 见下面 CFG_STATUS_* 位 */
    uint8_t  serial_master;     /* 串口 Modbus 主站在跑 */
    char     cell_ip[20];
    char     eth_ip[20];
    char     eth_mask[20];
    char     eth_gw[20];
    char     mqtt_server[50];
    char     version[18];
    uint16_t year;              /* 设备本地时间 */
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
    uint8_t  cell_csq;          /* 信号强度 0~31，99 表示未知 */
    uint8_t  cell_reg;          /* 注网状态：1 已注册，5 漫游，2 搜网，3 拒绝，0 未注册，0xFF 未知 */
    char     cell_model[20];    /* 模块型号，例如 EC801E */
    uint8_t  reserved0;
    uint16_t vin_mv;            /* VIN 供电电压，毫伏 */
    uint8_t  reserved[4];
}tool_status_t;
CFG_STATIC_ASSERT(tool_status_size, sizeof(tool_status_t) == CFG_TOOL_STATUS_SIZE);

#define CFG_STATUS_CELL_PRESENT     (1 << 0)    /* 4G 网卡存在 */
#define CFG_STATUS_CELL_LINK_UP     (1 << 1)    /* 4G 拿到地址 */
#define CFG_STATUS_ETH_LINK_UP      (1 << 2)    /* 以太网链路 up */
#define CFG_STATUS_MQTT_ENABLE      (1 << 3)    /* 配置里启用了 MQTT */
#define CFG_STATUS_MQTT_CONNECTED   (1 << 4)    /* MQTT 已连上 */
#define CFG_STATUS_TCP_SLAVE        (1 << 5)    /* Modbus TCP 从站在跑 */
#define CFG_STATUS_SERIAL_SLAVE     (1 << 6)    /* 串口 Modbus 从站在跑 */
#define CFG_STATUS_TCP_MASTER       (1 << 7)    /* Modbus TCP 主站已连上 */

/*
 * 状态采集回调，由业务层注册（config_tool 本身不依赖网络和 RT-Thread）。
 * 返回 0 成功，负数失败；失败时回 CFG_TOOL_ERR_UNSUPPORTED。
 */
void config_tool_set_status_hook(int (*fill)(uint8_t *out, uint16_t size));

/*
 * 处理一帧请求。
 *   out_size  应答缓冲大小，需要不小于 CFG_TOOL_OVERHEAD；读应答最大 CFG_TOOL_MAX_REPLY
 *   local_ip  本机 IP 字符串，只用于广播应答，串口通道传 NULL
 * 返回：> 0 应答长度，调用者把 out 发出去；< 0 不需要应答（见 CFG_TOOL_DROP_*）。
 * RESTART 命令只生成应答，真正的重启由调用者在发完应答后根据 buf[CMD] 执行。
 * 升级命令暂时一律回错误，等 Bootloader 批改走 download 分区。
 */
int handle_config_tool(const uint8_t *buf, uint16_t len, uint8_t *out, uint16_t out_size,
                       const char *local_ip);

#pragma pack(pop)

#endif
