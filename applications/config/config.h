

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

/* 硬件选项，存在 opt 分区，描述这台设备实际有多少路 IO 和串口 */
typedef struct
{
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

/* Modbus TCP 从站：本机监听的端口 */
typedef struct
{
    int port;
}tcp_slave_cfg_t;
extern tcp_slave_cfg_t tcp_slave_cfg;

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

/* Modbus TCP 主站：本机主动连接的从站地址，轮询间隔、超时和点位表与串口主站共用 master_cfg_t */
typedef struct
{
    bool enable;
    char ip[20];
    int port;
    master_cfg_t master;
}mb_tcp_cfg_t;
extern mb_tcp_cfg_t mb_tcp_cfg;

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

/*
 * 用户配置整块。存储（cfg 分区）和上位机读写都以这个结构体为单位，
 * 固件的存储层和通信层不认识里面的字段。
 * 修改任何字段都要同步修改 CFG_VER 和上位机的结构体，
 * 下面的编译期断言用来锁住大小，改了大小编译就会报错。
 */
typedef struct
{
    machine_cfg_t machine_cfg;
    serial_port_cfg_t serial_port_cfg[MAX_SERIAL_PORT_NUM];
    network_cfg_t network_cfg;
    apn_cfg_t apn_cfg;
    di_cfg_t di_cfg;
    do_cfg_t do_cfg;
    ai_cfg_t ai_cfg;
    tcp_slave_cfg_t tcp_slave_cfg;
    mb_serial_cfg_t mb_serial_cfg[MAX_SERIAL_PORT_NUM];
    mb_tcp_cfg_t mb_tcp_cfg;
    mqtt_cfg_t mqtt_cfg;
    condition_cfg_t condition_cfg;
    system_cfg_t system_cfg;
}config_blob_t;

#define CFG_VER     2       /* config_blob_t 的版本，开发期每次改结构都要递增 */
#define OPT_VER     1       /* option_t 的版本 */

/* 编译期断言：结构体大小变化时编译失败，提醒同步上位机并递增版本号 */
#define CFG_STATIC_ASSERT(name, cond)   typedef char cfg_assert_##name[(cond) ? 1 : -1]
CFG_STATIC_ASSERT(blob_size, sizeof(config_blob_t) == 6824);
CFG_STATIC_ASSERT(opt_size, sizeof(option_t) == 9);

/*
 * 开机加载 opt 和 cfg 分区并应用到全局配置。
 * 任一分区无效（空白、CRC 错误、版本不符）时，该部分恢复默认并写回。
 * 返回：0 全部从 Flash 加载；1 有部分使用了默认值；负数 写回 Flash 失败
 */
int config_init(void);

/* 把默认值写进 cfg 分区和暂存区，不修改运行中的配置，重启后生效 */
int config_restore_default(void);

/* 填充默认值，不涉及 Flash 和全局变量 */
void config_default(config_blob_t *blob);
void option_default(option_t *opt);

/* 校验并规整：字符串强制补结束符，bool 归一化，检查取值范围。返回 0 合法，负数不合法 */
int config_validate(config_blob_t *blob);
int option_validate(option_t *opt);

/* 全局变量与整块之间的拷贝 */
void config_apply(const config_blob_t *blob);
void config_collect(config_blob_t *blob);

/* opt 分区的保存，修改 option 后调用 */
int option_save(void);

/*
 * 上位机按偏移读写整块。读写的对象是暂存区，不是运行中的配置：
 * 暂存区在开机时等于运行配置，WRITE 只改暂存区，COMMIT 校验后写进 Flash，
 * 重启后才生效。
 */
uint32_t config_blob_size(void);
int config_blob_read(uint32_t offset, uint8_t *buf, uint32_t len);
int config_blob_write(uint32_t offset, const uint8_t *buf, uint32_t len);
/*
 * 校验暂存区并写入 Flash。返回 0 成功；
 * CFG_COMMIT_ERR_VALIDATE + (-段号) 表示校验失败，段号 1~10 对应 config_validate 的返回值；
 * 其它负数是 config_store.h 的存储错误码
 */
#define CFG_COMMIT_ERR_VALIDATE     (-200)
int config_blob_commit(void);
void config_blob_reload(void);      /* 放弃暂存区的修改，重新取运行配置 */

#pragma pack(pop)

#endif