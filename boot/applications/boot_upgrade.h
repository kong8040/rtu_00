#ifndef _BOOT_UPGRADE_H_
#define _BOOT_UPGRADE_H_

#include <stdint.h>

/*
 * 升级镜像在外部 SPI Flash（norflash0）的 download 分区，偏移 0x100000，大小 512 KB。
 * 布局：
 *   0x0000  upgrade_header_t（32 字节）
 *   0x0020  镜像数据（就是 bin 文件的原始内容）
 *
 * app 侧收完镜像后写这个头（magic/length/crc32 都有值），然后重启；
 * boot 起来检查头，合法就搬到内部 Flash 的 app 区，搬完把 magic 清掉再跳转。
 */

#define UPGRADE_MAGIC       0x55504752U     /* 'UPGR' */

#define UPGRADE_PART_OFFSET 0x00100000U     /* download 分区在外部 Flash 里的偏移 */
#define UPGRADE_PART_SIZE   0x00080000U     /* 512 KB */
#define UPGRADE_HEADER_SIZE 0x00000020U     /* 32 字节 */
/* 镜像从分区的 0x1000 开始：头和镜像隔开一个扇区，
 * boot 读完头就能把整个头扇区擦掉，清标志只依赖擦除，不依赖 page program */
#define UPGRADE_DATA_BASE   0x00001000U
#define UPGRADE_DATA_OFFSET (UPGRADE_PART_OFFSET + UPGRADE_DATA_BASE)

typedef struct
{
    uint32_t magic;         /* UPGRADE_MAGIC */
    uint32_t length;        /* 镜像字节数 */
    uint32_t crc32;         /* 镜像的 CRC32（多项式 0xEDB88320，反射，初值 0xFFFFFFFF，结果取反） */
    uint32_t version;       /* 预留 */
    uint32_t reserved[4];
}upgrade_header_t;

/* 检查 download 分区里有没有待安装的镜像。返回 1 有、0 没有、负数出错 */
int upgrade_pending(upgrade_header_t *hdr);

/* 把镜像从外部 Flash 搬到内部 Flash 的 app 区，搬完校验并清掉头。返回 0 成功，负数失败 */
int upgrade_apply(const upgrade_header_t *hdr);

/* CRC32，app 侧写头的时候也用同一份算法 */
uint32_t upgrade_crc32(const uint8_t *buf, uint32_t len);

#endif
