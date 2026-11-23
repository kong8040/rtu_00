
#ifndef _CONFIG_STORE_H_
#define _CONFIG_STORE_H_

#include <stdint.h>

/*
 * 带头部和 CRC 的整块存储，建在 FAL 分区之上，不关心负载内容。
 *
 * 分区布局：[ cfg_header_t | 负载 ]，头部在最前面。
 * 写入顺序：擦除 -> 写负载 -> 最后写头部。头部是提交标记，
 * 写到一半断电时头部无效，下次开机读取会失败并回退到默认值，不会读到垃圾。
 * 目前是单份存储，将来要做 A/B 双份时只需要改这个文件，seq 已预留。
 */
typedef struct
{
    uint32_t magic;     /* 固定魔数，区分不同分区的用途 */
    uint16_t ver;       /* 配置版本，负载结构体变化时递增 */
    uint16_t len;       /* 负载长度 */
    uint32_t seq;       /* 递增序号，预留给 A/B 双份 */
    uint32_t crc;       /* 覆盖头部（不含 crc 字段）和负载 */
} cfg_header_t;

/* 返回码 */
#define CFG_STORE_OK            0
#define CFG_STORE_ERR_ARG       (-1)    /* 参数错误或超出分区大小 */
#define CFG_STORE_ERR_PART      (-2)    /* 找不到分区 */
#define CFG_STORE_ERR_FLASH     (-3)    /* Flash 读写擦除失败或写后校验失败 */
#define CFG_STORE_ERR_HEADER    (-4)    /* 头部无效：魔数或长度不符（含未写入过的空白分区） */
#define CFG_STORE_ERR_CRC       (-5)    /* CRC 校验失败 */
#define CFG_STORE_ERR_VER       (-6)    /* 版本不一致 */

/* 读取并校验。成功时负载写入 buf（长度必须等于保存时的 len），*seq 返回序号，seq 可为 NULL */
int cfg_store_load(const char *part_name, uint32_t magic, uint16_t ver,
                   void *buf, uint16_t len, uint32_t *seq);

/* 擦除并写入，写完后读回校验 CRC */
int cfg_store_save(const char *part_name, uint32_t magic, uint16_t ver,
                   const void *buf, uint16_t len, uint32_t seq);

#endif
