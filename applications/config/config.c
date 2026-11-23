
#include <string.h>

#include "data_pool/data.h"
#include "config_mem.h"
#include "config.h"

option_t option;
machine_cfg_t machine_cfg;
serial_port_cfg_t serial_port_cfg[MAX_SERIAL_PORT_NUM];
network_cfg_t network_cfg;
apn_cfg_t apn_cfg;
di_cfg_t di_cfg;
do_cfg_t do_cfg;
ai_cfg_t ai_cfg;
mb_tcp_cfg_t mb_tcp_cfg;
mb_serial_cfg_t mb_serial_cfg[MAX_SERIAL_PORT_NUM];
mqtt_cfg_t mqtt_cfg;
condition_cfg_t condition_cfg;
system_cfg_t system_cfg;

void default_config()
{
    for(int i = 0; i < MAX_SERIAL_PORT_NUM; i++)
    {
        serial_port_cfg[i].baud_rate = 115200;
        serial_port_cfg[i].data_bits = 8;
        serial_port_cfg[i].stop_bits = 1;
        serial_port_cfg[i].parity = NONE_VERIFY;
    }

    network_cfg.auto_ip = STATIC_IP;
    strcpy(network_cfg.ip_addr, "192.168.1.100");
    strcpy(network_cfg.subnet_mask, "255.255.255.0");
    strcpy(network_cfg.gateway, "192.168.1.1");
    strcpy(network_cfg.dns, "223.5.5.5");

    di_cfg.pulse_mode = false;
    di_cfg.anti_shake_time = 10;
    di_cfg.anti_shake_time = FALLING;
    do_cfg.out_mode = HOLD;
    ai_cfg.mode = CURRENT_TYPE;
	for(int i = 0; i < MAX_AI_NUM; i++)
	{
		ai_cfg.slope[i] = 1;
		ai_cfg.offset[i] = 0;
	}
    mb_tcp_cfg.port = 502;
    for(int i = 0; i < MAX_SERIAL_PORT_NUM; i++)
    {
        mb_serial_cfg[i].mode = SLAVE_MODE;
        mb_serial_cfg[i].slave.addr = 0x01;
        mb_serial_cfg[i].slave.response_delay = 0;
        mb_serial_cfg[i].master.polling_interval = 200;
        mb_serial_cfg[i].master.timeout = 100;
        for(int j = 0; j < MAX_REG_NUM; j++)
        {
			mb_serial_cfg[i].master.registers[j].enable = false;
            mb_serial_cfg[i].master.registers[j].device_id = 0x01;
            mb_serial_cfg[i].master.registers[j].addr = 0x00 + j;
            mb_serial_cfg[i].master.registers[j].reg_type = 0x03;
            mb_serial_cfg[i].master.registers[j].data_type = UINT16_TYPE;
            mb_serial_cfg[i].master.registers[j].ratio = 1;
            strcpy(mb_serial_cfg[i].master.registers[j].tag, "");
        }
    }

	memset(&mqtt_cfg, 0, sizeof(mqtt_cfg_t));
    mqtt_cfg.enable = false;
    strcpy(mqtt_cfg.server, "test.mosquitto.org");
    mqtt_cfg.port = 1883;
    mqtt_cfg.clean_session = true;
    mqtt_cfg.upload_mode = CYCLE_UPLOAD;
    mqtt_cfg.upload_cycle = 10;

	memset(&condition_cfg, 0, sizeof(condition_cfg_t));
    condition_cfg.greater_actions[0].enable = false;
    condition_cfg.greater_actions[0].input = 0;
    condition_cfg.greater_actions[0].output = 0;
    condition_cfg.greater_actions[0].action = HIGH;

    condition_cfg.less_actions[0].enable = false;
    condition_cfg.less_actions[0].input = 0;
    condition_cfg.less_actions[0].output = 0;
    condition_cfg.less_actions[0].action = HIGH;

    condition_cfg.follow_actions[0].enable = false;
    condition_cfg.follow_actions[0].input = 0;
    condition_cfg.follow_actions[0].output = 0;

    condition_cfg.inverse_actions[0].enable = false;
    condition_cfg.inverse_actions[0].input = 0;
    condition_cfg.inverse_actions[0].output = 0;

    condition_cfg.periodic_actions[0].enable = false;
    condition_cfg.periodic_actions[0].output = 0;
    condition_cfg.periodic_actions[0].action = HIGH;
    condition_cfg.periodic_actions[0].hour = 12;
    condition_cfg.periodic_actions[0].minute = 0;
    condition_cfg.periodic_actions[0].second = 0;

	system_cfg.netdev_default = AUTO_CELLULAR_FIRST;
    system_cfg.enable_restart = false;
    system_cfg.restart_hour = 0;
    system_cfg.restart_minute = 0;
    system_cfg.restart_second = 0;
}
void init_machine_info()
{
    get_option();
    if(option.first_run_flag != 202512)
    {
        strcpy(machine_cfg.device_name, "RTU");
        strcpy(machine_cfg.device_model, "RTU100");
        strcpy(machine_cfg.device_version, "V1.00");
        default_config();
        storage_config();
        
        option.first_run_flag = 202512;
        option.serial_num = 1;
        option.di_num = 8;
        option.do_num = 4;
        option.ai_num = 8;
        option.temp_num = 0;
        storage_option();
    }
	
	option.serial_num = 1;
	option.di_num = 8;
	option.do_num = 4;
	option.ai_num = 8;
	option.temp_num = 0;
}
