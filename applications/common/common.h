
#ifndef _COMMON_H_
#define _COMMON_H_

#define _32_TYPE_LD 
//#define SUPPORT_PROTO_STR_TYPE
//#define SUPPORT_PROTO_WORD_BIT

#define MAX_SERIAL_PORT_NUM 2
/* DI/DO/AI 的实际路数由 opt 分区决定，上限都是 32 路 */
#define MAX_DI_NUM  32
#define MAX_DO_NUM  32
#define MAX_AI_NUM  32

#define MAX_CH_NUM  1
#define MAX_DEV_NUM 1
#define MAX_REG_NUM 40
#define MAX_ACTION_NUM  4

#endif