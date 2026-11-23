
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "sys/log.h"
#include "base/eth.h"
#include "base/ds1302.h"
#include "base/spi_flash.h"
#include "common/crc.h"
#include "config_tool.h"
#include "config_mem.h"

//#define DEBUG_CONFIG_TOOL

#define SPI_FLASH_UPGRADE_DATA_START_SECTOR 0
#define SPI_FLASH_UPGRADE_FILE_INFO_SECTOR	100
#define ON_FLASH_PROGRAM_ADDR (128 * 1024)

static uint16_t pack_broadcast(uint8_t *buf)
{
    uint16_t len = 0;
    char ip[24];

    get_local_ip(ip);
    broadcast_reply_t broadcast_reply;
    strcpy(broadcast_reply.ip, ip);
    strcpy(broadcast_reply.device_name, machine_cfg.device_name);
    
    memcpy(&buf[DATA], &broadcast_reply, sizeof(broadcast_reply_t));
    len = 6 + sizeof(broadcast_reply_t);
    uint16_t crc = calculate_crc(buf, len);
    buf[len] = (uint8_t)crc;
    buf[len + 1] = (uint8_t)(crc >> 8);
    buf[len + 2] = '*';

    return len + 3;
}
static uint16_t pack_connect(uint8_t *buf)
{
    uint16_t len = 0;

    connect_reply_t connect_reply;
    connect_reply.version_code = version_code;
    strcpy(connect_reply.device_model, machine_cfg.device_model); 
    
    memcpy(&buf[DATA], &connect_reply, sizeof(connect_reply_t));
    len = 6 + sizeof(connect_reply_t);
    uint16_t crc = calculate_crc(buf, len);
    buf[len] = (uint8_t)crc;
    buf[len + 1] = (uint8_t)(crc >> 8);
    buf[len + 2] = '*';

    return len + 3;
}
static uint16_t read_pack_1(uint8_t *buf)
{
    uint16_t len = 0;

    config_pack_1 *config_pack = (config_pack_1*)malloc(sizeof(config_pack_1));
	strcpy(machine_cfg.device_version, version);
    memcpy(&config_pack->machine_cfg, &machine_cfg, sizeof(machine_cfg_t));
    memcpy(&config_pack->serial_port_cfg, &serial_port_cfg, MAX_SERIAL_PORT_NUM * sizeof(serial_port_cfg_t));
    memcpy(&config_pack->network_cfg, &network_cfg, sizeof(network_cfg_t));
    memcpy(&config_pack->apn_cfg, &apn_cfg, sizeof(apn_cfg_t));
    memcpy(&config_pack->di_cfg, &di_cfg, sizeof(di_cfg_t));
    memcpy(&config_pack->do_cfg, &do_cfg, sizeof(do_cfg_t));
    memcpy(&config_pack->ai_cfg, &ai_cfg, sizeof(ai_cfg_t));

    memcpy(&buf[DATA], config_pack, sizeof(config_pack_1));
    len = 6 + sizeof(config_pack_1);
    uint16_t crc = calculate_crc(buf, len);
    buf[len] = (uint8_t)crc;
    buf[len + 1] = (uint8_t)(crc >> 8);
    buf[len + 2] = '*';

    free(config_pack);
    return len + 3;
}
static uint16_t read_pack_2(uint8_t *buf)
{
    uint16_t len = 0;

	config_pack_2 *config_pack = (config_pack_2*)malloc(sizeof(config_pack_2));
    memcpy(&config_pack->mb_tcp_cfg, &mb_tcp_cfg, sizeof(mb_tcp_cfg_t));
    memcpy(&config_pack->mb_serial_cfg, &mb_serial_cfg[0], sizeof(mb_serial_cfg_t));

    memcpy(&buf[DATA], config_pack, sizeof(config_pack_2));
    len = 6 + sizeof(config_pack_2);
    uint16_t crc = calculate_crc(buf, len);
    buf[len] = (uint8_t)crc;
    buf[len + 1] = (uint8_t)(crc >> 8);
    buf[len + 2] = '*';
    
	free(config_pack);
    return len + 3;
}
static uint16_t read_pack_3(uint8_t *buf)
{
    uint16_t len = 0;

	config_pack_3 *config_pack = (config_pack_3*)malloc(sizeof(config_pack_3));
    memcpy(&config_pack->mqtt_cfg, &mqtt_cfg, sizeof(mqtt_cfg_t));

    memcpy(&buf[DATA], config_pack, sizeof(config_pack_3));
    len = 6 + sizeof(config_pack_3);
    uint16_t crc = calculate_crc(buf, len);
    buf[len] = (uint8_t)crc;
    buf[len + 1] = (uint8_t)(crc >> 8);
    buf[len + 2] = '*';

	free(config_pack);
    return len + 3;
}
static uint16_t read_pack_4(uint8_t *buf)
{
    uint16_t len = 0;
    struct tm t = ds1302_get_time();
	system_cfg.calibration_hour = t.tm_hour;
	system_cfg.calibration_minute = t.tm_min;
	system_cfg.calibration_second = t.tm_sec;
    config_pack_4 *config_pack = (config_pack_4*)malloc(sizeof(config_pack_4));
    memcpy(&config_pack->condition_cfg, &condition_cfg, sizeof(condition_cfg_t));
    memcpy(&config_pack->system_cfg, &system_cfg, sizeof(system_cfg_t));

    memcpy(&buf[DATA], config_pack, sizeof(config_pack_4));
    len = 6 + sizeof(config_pack_4);
    uint16_t crc = calculate_crc(buf, len);
    buf[len] = (uint8_t)crc;
    buf[len + 1] = (uint8_t)(crc >> 8);
    buf[len + 2] = '*';

	free(config_pack);
    return len + 3;
}

static uint16_t pack_reply(uint8_t *buf)
{
    uint16_t len = 6;
    uint16_t crc = calculate_crc(buf, len);
    buf[len] = (uint8_t)crc;
    buf[len + 1] = (uint8_t)(crc >> 8);
    buf[len + 2] = '*';

    return len + 3;
}
static uint16_t pack_error_reply(uint8_t *buf)
{
    buf[STATUS] = 0xFF;
    uint16_t len = 6;
    uint16_t crc = calculate_crc(buf, len);
    buf[len] = (uint8_t)crc;
    buf[len + 1] = (uint8_t)(crc >> 8);
    buf[len + 2] = '*';

    return len + 3;
}
static void parse_pack_1(uint8_t *buf, uint16_t len)
{
    if(len < sizeof(config_pack_1)) return;
    
    config_pack_1 *config_pack = (config_pack_1*)malloc(sizeof(config_pack_1));
    memcpy(config_pack, &buf[DATA], sizeof(config_pack_1));
    memcpy(&machine_cfg, &config_pack->machine_cfg, sizeof(machine_cfg_t));
    memcpy(&serial_port_cfg, &config_pack->serial_port_cfg, MAX_SERIAL_PORT_NUM * sizeof(serial_port_cfg_t));
    memcpy(&network_cfg, &config_pack->network_cfg, sizeof(network_cfg_t));
    memcpy(&apn_cfg, &config_pack->apn_cfg, sizeof(apn_cfg_t));
    memcpy(&di_cfg, &config_pack->di_cfg, sizeof(di_cfg_t));
    memcpy(&do_cfg, &config_pack->do_cfg, sizeof(do_cfg_t));
    memcpy(&ai_cfg, &config_pack->ai_cfg, sizeof(ai_cfg_t));
	free(config_pack);
}
static void parse_pack_2(uint8_t *buf, uint16_t len)
{
    if(len < sizeof(config_pack_2)) return;
    
    config_pack_2 *config_pack = (config_pack_2*)malloc(sizeof(config_pack_2));
    memcpy(config_pack, &buf[DATA], sizeof(config_pack_2));
    memcpy(&mb_tcp_cfg, &config_pack->mb_tcp_cfg,  sizeof(mb_tcp_cfg_t));
    memcpy(&mb_serial_cfg[0], &config_pack->mb_serial_cfg, sizeof(mb_serial_cfg_t));
	free(config_pack);
}
static void parse_pack_3(uint8_t *buf, uint16_t len)
{
    if(len < sizeof(config_pack_3)) return;
    
    config_pack_3 *config_pack = (config_pack_3*)malloc(sizeof(config_pack_3));
    memcpy(config_pack, &buf[DATA], sizeof(config_pack_3));
    memcpy(&mqtt_cfg, &config_pack->mqtt_cfg,  sizeof(mqtt_cfg_t));
	free(config_pack);
}
static void parse_pack_4(uint8_t *buf, uint16_t len)
{
    if(len < sizeof(config_pack_4)) return;
    
    config_pack_4 *config_pack = (config_pack_4*)malloc(sizeof(config_pack_4));
    memcpy(config_pack, &buf[DATA], sizeof(config_pack_4));
    memcpy(&condition_cfg, &config_pack->condition_cfg, sizeof(condition_cfg_t));
    memcpy(&system_cfg, &config_pack->system_cfg, sizeof(system_cfg_t));
	free(config_pack);
}
static int parse_upgrade_data(uint8_t *buf, uint16_t len)
{
    if(len < sizeof(upgrade_info_t)) return -1;

	static uint32_t crc = 0;
	static int upgrade_cnt;
    upgrade_info_t upgrade_info;
    memcpy(&upgrade_info, &buf[DATA], sizeof(upgrade_info_t));
    if(upgrade_info.cnt == 0) 
    {
        upgrade_cnt = 0;
		crc = crc32_init();
		LOG(INFO, "upgrade start\n");
    }
    
	if(upgrade_info.cnt != upgrade_cnt++)
    {
		LOG(ERR, "upgrade cnt error : %d, %d\n", upgrade_info.cnt, upgrade_cnt);
        return -1;
    }

	if(upgrade_info.len != 0 && upgrade_info.len <= 2048)
	{
		if(upgrade_info.cnt % 2 == 0)
		{
			erase_spi_flash(2048 * upgrade_info.cnt, 4096);
		}
		uint8_t *data = malloc(2048);
		memcpy(data, &buf[DATA + sizeof(upgrade_info_t)], upgrade_info.len);
		write_spi_flash(upgrade_info.cnt * 2048, upgrade_info.len, data);
		crc = crc32_update(crc, data, upgrade_info.len);
		free(data);
	}
	else
		return -1;
	    
    if(upgrade_info.isLastChunk == 0)
    {
        return 0;
    }
    else 
    {
		crc = crc32_final(crc);
		LOG(INFO, "upgrade chunk num : %d, file length : %d, crc : %d, cal crc : %d\n", 
			upgrade_cnt, upgrade_info.file_length, upgrade_info.crc, crc);

		if(crc != upgrade_info.crc)
		{
			LOG(INFO, "check crc failed, no upgrade\n");
			return -1;
		}
		else
		{
			LOG(INFO, "upgrade ok\n");
		}
		
		//update file info
		erase_spi_flash(SPI_FLASH_UPGRADE_FILE_INFO_SECTOR * 4096, 4096);	
		upgrade_file_info_t file_info;
		memset(&file_info, 0, sizeof(upgrade_file_info_t));
		file_info.flag = WILL_UPGRADE;
		if((upgrade_info.cnt + 1) % 2 == 0)
			file_info.sector_num = (upgrade_info.cnt + 1) / 2;
		else 
			file_info.sector_num = (upgrade_info.cnt + 1) / 2 + 1;
		write_spi_flash(SPI_FLASH_UPGRADE_FILE_INFO_SECTOR * 4096,
			sizeof(upgrade_file_info_t), (uint8_t*)&file_info);
		
        return 1;
    }
}

int handle_config_tool(uint8_t *buf, uint16_t len, uint8_t *out)
{
    if(buf[0] != '#' || buf[len - 1] != '*') 
	{
		return -1;
	}
    uint16_t crc = calculate_crc(buf, len - 3);
    if(crc != (0x100 * buf[len - 2] + buf[len - 3])) 
	{
		return -2;
	}

#ifdef DEBUG_CONFIG_TOOL
	LOG(INFO, "config_tool cmd : %d, arg : %d\n", buf[CMD], buf[ARG]);
#endif
	
    uint16_t out_len = 0;
    memcpy(out, buf, 6);
    if(buf[CMD] == BROADCAST_CMD)
    {
        out_len = pack_broadcast(out);
    }
    else if(buf[CMD] == CONNECT_CMD)
    {
        out_len = pack_connect(out);
    }
    else if(buf[CMD] == RESTORE_DEFAULT)
    {
        default_config();
        storage_config();
		LOG(INFO, "restore default config\n");
        memcpy(out,  buf, len);
        out_len = len;
    }
    else if(buf[CMD] == RESTART)
    {
        memcpy(out,  buf, len);
        out_len = len;
    }
    else if(buf[CMD] == CALIBRATION_TIME)
    {
		calibration_time_data_t c;
		memcpy(&c, &buf[DATA], sizeof(calibration_time_data_t));
		ds1302_set_time(c.hour, c.minute, c.second);
        memcpy(out,  buf, len);
        out_len = len;
   }
    else if(buf[CMD] == READ_CMD)
    {
        switch (buf[ARG])
        {
        case 1:
            out_len = read_pack_1(out);
            break;
        case 2:
            out_len = read_pack_2(out);
            break;
        case 3:
            out_len = read_pack_3(out);
            break;
        case 4:
            out_len = read_pack_4(out);
            break;
        default:
            break;
        }
    } 
    else if(buf[CMD] == WRITE_CMD)
    {
        switch (buf[ARG])
        {
        case 1:
            parse_pack_1(buf, len);
            break;
        case 2:
            parse_pack_2(buf, len);
            break;
        case 3:
            parse_pack_3(buf, len);
            break;
        case 4:
            parse_pack_4(buf, len);

            storage_config();
            break;
        default:
            break;
        }
        out_len = pack_reply(out);
    }
    else if(buf[CMD] == UPGRADE)
    {
        int ret = parse_upgrade_data(buf, len);
        if(ret == 0) 
        {
            return 0;
        }
        else if(ret < 0)
        {
            out_len = pack_error_reply(out);
        }
        else 
        {
            out_len = pack_reply(out);
        }
    }
    return out_len;
}
