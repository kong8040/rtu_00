#ifndef _UPGRADE_H_
#define _UPGRADE_H_

#include <stdint.h>

/*
 * App 侧的升级接收：把上位机发来的镜像分块写进外部 Flash 的 download 分区，
 * 收完校验 CRC32、写升级头，然后重启；boot 起来看到头就把镜像搬进 app 区。
 *
 * download 分区（外部 Flash 偏移 0x100000，大小 512 KB）布局：
 *   0x0000  upgrade_header_t（32 字节）
 *   0x0020  镜像数据
 *
 * 块格式和上位机的 UpgradeData 一致（C# 那边的 struct 按小端原样发过来）：
 *   int cnt         第几块，从 0 开始
 *   int len         本块有效字节数（1~1024）
 *   int isLastChunk 最后一块为 1
 *   uint32 crc      整个镜像的 CRC32（只在最后一块有意义）
 *   int fileLength  整个镜像的字节数
 *   uint8 data[1024]
 */

#define UPGRADE_MAGIC       0x55504752U     /* 'UPGR' */
#define UPGRADE_CHUNK_SIZE  1024
#define UPGRADE_HDR_SIZE    32

typedef struct
{
    uint32_t magic;
    uint32_t length;
    uint32_t crc32;
    uint32_t version;
    uint32_t reserved[4];
}upgrade_header_t;

typedef struct
{
    int32_t cnt;
    int32_t len;
    int32_t is_last;
    uint32_t crc;
    int32_t file_length;
    uint8_t data[UPGRADE_CHUNK_SIZE];
}upgrade_chunk_t;

/* 处理一个升级块。返回 0 成功；负数失败，*err 里是 CFG_TOOL_ERR_* 错误码 */
int upgrade_chunk_handle(const uint8_t *data, uint16_t dlen, uint16_t *err);

/* app 启动时调用：清掉 download 分区的升级头，避免 boot 每次开机重装 */
void upgrade_clear_pending(void);

#endif
