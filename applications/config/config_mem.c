
#include <fal.h>

#include "sys/log.h"
#include "config.h"
#include "common/common.h"

#include "config_mem.h"

void get_config()
{
	const struct fal_partition *fal_cfg = fal_partition_find("cfg");
	fal_partition_read(fal_cfg, 0, (uint8_t*)&machine_cfg, sizeof(machine_cfg_t));
	fal_partition_read(fal_cfg, 1 * 512, (uint8_t*)&serial_port_cfg, MAX_SERIAL_PORT_NUM * sizeof(serial_port_cfg_t));
	fal_partition_read(fal_cfg, 2 * 512, (uint8_t*)&network_cfg, sizeof(network_cfg_t));
	fal_partition_read(fal_cfg, 3 * 512, (uint8_t*)&apn_cfg, sizeof(apn_cfg_t));
	fal_partition_read(fal_cfg, 4 * 512, (uint8_t*)&di_cfg, sizeof(di_cfg_t));
	fal_partition_read(fal_cfg, 5 * 512, (uint8_t*)&do_cfg, sizeof(do_cfg_t));
	fal_partition_read(fal_cfg, 6 * 512, (uint8_t*)&ai_cfg, sizeof(ai_cfg_t));
	fal_partition_read(fal_cfg, 7 * 512, (uint8_t*)&mb_tcp_cfg, sizeof(mb_tcp_cfg_t));
	fal_partition_read(fal_cfg, 8 * 512, (uint8_t*)&mqtt_cfg, sizeof(mqtt_cfg_t));
	fal_partition_read(fal_cfg, 9 * 512, (uint8_t*)&condition_cfg, sizeof(condition_cfg_t));
	fal_partition_read(fal_cfg, 10 * 512, (uint8_t*)&system_cfg, sizeof(system_cfg_t));
	fal_partition_read(fal_cfg, 11 * 512, (uint8_t*)&mb_serial_cfg, MAX_SERIAL_PORT_NUM * sizeof(mb_serial_cfg_t));
}
void storage_config()
{
	const struct fal_partition *fal_cfg = fal_partition_find("cfg");
	fal_partition_erase(fal_cfg, 0, 16 * 1024);
	fal_partition_write(fal_cfg, 0, (uint8_t*)&machine_cfg, sizeof(machine_cfg_t));
	fal_partition_write(fal_cfg, 1 * 512, (uint8_t*)&serial_port_cfg, MAX_SERIAL_PORT_NUM * sizeof(serial_port_cfg_t));
	fal_partition_write(fal_cfg, 2 * 512, (uint8_t*)&network_cfg, sizeof(network_cfg_t));
	fal_partition_write(fal_cfg, 3 * 512, (uint8_t*)&apn_cfg, sizeof(apn_cfg_t));
	fal_partition_write(fal_cfg, 4 * 512, (uint8_t*)&di_cfg, sizeof(di_cfg_t));
	fal_partition_write(fal_cfg, 5 * 512, (uint8_t*)&do_cfg, sizeof(do_cfg_t));
	fal_partition_write(fal_cfg, 6 * 512, (uint8_t*)&ai_cfg, sizeof(ai_cfg_t));
	fal_partition_write(fal_cfg, 7 * 512, (uint8_t*)&mb_tcp_cfg, sizeof(mb_tcp_cfg_t));
	fal_partition_write(fal_cfg, 8 * 512, (uint8_t*)&mqtt_cfg, sizeof(mqtt_cfg_t));
	fal_partition_write(fal_cfg, 9 * 512, (uint8_t*)&condition_cfg, sizeof(condition_cfg_t));
	fal_partition_write(fal_cfg, 10 * 512, (uint8_t*)&system_cfg, sizeof(system_cfg_t));
	fal_partition_write(fal_cfg, 11 * 512, (uint8_t*)&mb_serial_cfg, MAX_SERIAL_PORT_NUM * sizeof(mb_serial_cfg_t));
}
void get_option()
{
    const struct fal_partition *opt;
	opt = fal_partition_find("opt");
	fal_partition_read(opt, 0, (uint8_t*)&option, sizeof(option_t));
}
void storage_option()
{
	const struct fal_partition *opt;
	opt = fal_partition_find("opt");
	fal_partition_erase(opt, 0, 16 * 1024);
	fal_partition_write(opt, 0, (uint8_t*)&option, sizeof(option_t));
}