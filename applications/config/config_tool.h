
#ifndef _CONFIG_TOOL_H_
#define _CONFIG_TOOL_H_

#include <stdint.h>
#include "config.h"

#pragma pack(push, 4)

#define     TOOL_LISTEN_PORT     2025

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
    UPGRADE = 7
};
enum
{
	WILL_UPGRADE = 1,
	COPY_COMPLETED,
	CRC_ERROR
};
typedef struct
{
    machine_cfg_t machine_cfg;
    serial_port_cfg_t serial_port_cfg[MAX_SERIAL_PORT_NUM];
    network_cfg_t network_cfg;
    apn_cfg_t apn_cfg;
    di_cfg_t di_cfg;
    do_cfg_t do_cfg;
    ai_cfg_t ai_cfg;
}config_pack_1;

typedef struct 
{
    mb_tcp_cfg_t mb_tcp_cfg;
    mb_serial_cfg_t mb_serial_cfg;
}config_pack_2;

typedef struct 
{
    mqtt_cfg_t mqtt_cfg;
}config_pack_3;

typedef struct 
{
    condition_cfg_t condition_cfg;
    system_cfg_t system_cfg;
}config_pack_4;

typedef struct 
{
    char ip[20];
    char device_name[40];
}broadcast_reply_t;
typedef struct
{
    int version_code;
    char device_model[20];
}connect_reply_t;

typedef struct 
{
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
}calibration_time_data_t;
typedef struct 
{
	int cnt;
	int len;
	int isLastChunk;
	uint32_t crc;
	int file_length;
}upgrade_info_t;
typedef struct
{
	uint8_t flag;
	uint8_t sector_num;
}upgrade_file_info_t;

int handle_config_tool(uint8_t *buf, uint16_t len, uint8_t *out);

#pragma pack(pop)

#endif