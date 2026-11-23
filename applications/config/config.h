

#ifndef _CONFIG_H_
#define _CONFIG_H_

#include <stdbool.h>
#include <stdint.h>

#include "common/common.h"

#pragma pack(push, 4)

enum
{
    NONE_VERIFY = 0,
    ODD,
    EVEN,
    SPACE,
    MARK
};
enum
{
    STATIC_IP = 0,
    AUTO_IP,
};
enum
{
	CELLULAR_CH = 0,
	ETH_CH,
	AUTO_CELLULAR_FIRST,
	AUTO_ETH_FIRST
};
enum
{
    RISING = 0,
    FALLING = 1
};
enum
{
    HOLD = 0,
    NONE_HOLD = 1,
    RESTART_HOLD,
};
enum
{
    CURRENT_TYPE = 0,
    VOLTAGE_TYPE,
};
enum
{
    SLAVE_MODE = 0,
    MASTER_MODE,
    TRANSPARENT_MODE
};
enum
{
    TRANSPARENT = 0,
    MBRTU_TO_TCP
};
enum
{
    CYCLE_UPLOAD = 0,
    CHANGE_UPLOAD,
};
enum
{
    LOW = 0,
    HIGH,
    FLIP
};

extern char version[];
extern int version_code;

typedef struct
{
    int first_run_flag;
    uint8_t serial_num;
    uint8_t serial_type[MAX_SERIAL_PORT_NUM];
    bool use_network;
    bool use_cellular;
    uint8_t di_num;
    uint8_t do_num;
    uint8_t ai_num;
    uint8_t temp_num;
}option_t;
extern option_t option;

typedef struct
{
    char device_name[40];
    char device_model[20];
    char device_version[10];
}machine_cfg_t;
extern machine_cfg_t machine_cfg;

typedef struct
{
    uint8_t interface;
    uint32_t baud_rate;
    uint8_t data_bits;
    uint8_t stop_bits;
    uint8_t parity;
}serial_port_cfg_t;
extern serial_port_cfg_t serial_port_cfg[];

typedef struct
{
    bool auto_ip;
    char ip_addr[20];
    char subnet_mask[20];
    char gateway[20];
    char dns[20];
    uint8_t mac[6];
}network_cfg_t;
extern network_cfg_t network_cfg;

typedef struct apn
{
    char apn[20];
    char user[20];
    char password[20];
}apn_cfg_t;
extern apn_cfg_t apn_cfg;

typedef struct
{
    bool pulse_mode;
    int anti_shake_time;
    uint8_t edge_trigger;
}di_cfg_t;
extern di_cfg_t di_cfg;

typedef struct
{
    uint8_t out_mode;
}do_cfg_t;
extern do_cfg_t do_cfg;

typedef struct
{
    uint8_t mode;
    float slope[MAX_AI_NUM];
    float offset[MAX_AI_NUM];
}ai_cfg_t;
extern ai_cfg_t ai_cfg;

typedef struct 
{
    int port;
}mb_tcp_cfg_t;
extern mb_tcp_cfg_t mb_tcp_cfg;

typedef struct 
{
    int addr;
    int response_delay;
}slave_cfg_t;

typedef struct
{
    bool enable;
    uint64_t device_id;
    uint64_t addr;
    uint8_t reg_type;
    uint8_t data_type;
    float ratio;
    uint8_t bit_pos;
    uint8_t str_size;
    char tag[16];
}register_cfg_t;

typedef struct
{
    int polling_interval;
    int timeout;
    register_cfg_t registers[MAX_REG_NUM];
}master_cfg_t;

typedef struct
{
    uint8_t mode; 
    slave_cfg_t slave;
    master_cfg_t master;
}mb_serial_cfg_t;
extern mb_serial_cfg_t mb_serial_cfg[];

typedef struct
{    
    bool enable;
    char server[50];
    int port;
    char client_id[50];
    bool clean_session;
    char user[50];
    char password[50];
    char subscribe_topic[50];
    char publish_topic[50];
    uint8_t upload_mode;
    int upload_cycle;
}mqtt_cfg_t;
extern mqtt_cfg_t mqtt_cfg;

typedef struct 
{
    bool enable;
    float threshold;
    uint8_t input;
    uint8_t output;
    uint8_t action;
}compare_action_cfg_t;
typedef struct
{
    bool enable;
    uint8_t input;
    uint8_t output;
}follow_action_cfg_t;
typedef struct
{
    bool enable;
    uint8_t output;
    uint8_t action;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
}periodic_action_cfg_t;
typedef struct 
{
    compare_action_cfg_t greater_actions[MAX_ACTION_NUM];
    compare_action_cfg_t less_actions[MAX_ACTION_NUM];
    follow_action_cfg_t follow_actions[MAX_ACTION_NUM];
    follow_action_cfg_t inverse_actions[MAX_ACTION_NUM];
    periodic_action_cfg_t periodic_actions[MAX_ACTION_NUM];
}condition_cfg_t;
extern condition_cfg_t condition_cfg;

typedef struct
{
	uint8_t netdev_default;
    uint8_t calibration_hour;
    uint8_t calibration_minute;
    uint8_t calibration_second;
    bool enable_restart;
    uint8_t restart_hour;
    uint8_t restart_minute;
    uint8_t restart_second;
}system_cfg_t;
extern system_cfg_t system_cfg;

typedef struct
{
    bool enable;
    uint8_t channel;
    uint8_t dev_id;
    char name[50];
    char arg[64];
}device_cfg_t;
typedef struct
{
    bool enable;
    uint8_t channel;
    char protocol[50];
}channel_cfg_t;

void default_config();
void init_machine_info();

#pragma pack(pop)

#endif