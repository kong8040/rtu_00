
#ifndef _THINGS_CLOUD_H_
#define _THINGS_CLOUD_H_

#include <stdint.h>

/*
 * 云端数据的组包和下行解析，纯逻辑，不碰网络和系统。
 * 键名统一大写：DI0、DO0、AI0。DI、DO 是布尔，AI 是字符串（%.3f）。
 * 下行认 DO 键，布尔和数字都接受（非 0 为高）；其他键交给扩展回调（Modbus 主站点位）。
 * 数据池里的主站点位（状态有效的）按点位的 tag 作键名一起上传：布尔、数值直接放 JSON，字符串放字符串。
 */
#define THINGS_MAX_CH               32
#define THINGS_AI_CHANGE_THRESHOLD  0.1f    /* AI 变化达到这个值才算变化，单位 mA 或 V，之后做成配置 */

typedef struct
{
    uint8_t di_cnt;
    uint8_t do_cnt;
    uint8_t ai_cnt;
    uint32_t di;            /* 每一位一路 */
    uint32_t dout;          /* DO 的当前输出，每一位一路 */
    uint32_t ai_valid;      /* 这一路最近一次采样有效 */
    float ai[THINGS_MAX_CH];
    uint32_t pool_sig;      /* 数据池里有效点位的摘要（tag、类型、值），用来判断变化；数据池没有初始化时为 0 */
} things_state_t;

/* 读一次当前的 DI、DO、AI 和数据池摘要，通道数取硬件实际通道数 */
void things_state_read(things_state_t *s);

/* 两次状态是否不同：通道数、DI、DO 任何一位不同，或 AI 有效性不同，或 AI 变化达到阈值，或数据池摘要不同。返回 1 不同 */
int things_state_differs(const things_state_t *a, const things_state_t *b);

/* 把状态组成一包 JSON 写进 buf。返回长度（>0）；没有任何通道返回 -1；太长放不下返回 -2；内存不足返回 -3 */
int things_pack_state(const things_state_t *s, char *buf, int size);

/* 其他键（不是 DO）的处理回调：返回 0 表示已执行，非 0 表示没有执行 */
typedef int (*things_ext_handler_t)(const char *key, double value);
/* 最多挂 THINGS_MAX_EXT_HANDLER 个（TCP 主站、串口主站各一个），下发时依次尝试，第一个返回 0 的算处理。重复挂同一个函数只算一次。返回 0 成功，-1 挂满了 */
#define THINGS_MAX_EXT_HANDLER  3
int things_set_ext_handler(things_ext_handler_t h);

/* 处理云端下发的一包 JSON，payload 不要求以 0 结尾。返回成功执行的项数；解析失败或太长返回负数 */
int things_handle_push(const char *payload, int len);

#endif
