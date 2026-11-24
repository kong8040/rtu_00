
#ifndef _DO_STORE_H_
#define _DO_STORE_H_

#include <stdint.h>
#include <fal.h>

/*
 * DO 输出状态的掉电保持，以 16 字节记录追加写进一个 FAL 分区。
 *
 * 记录：{ magic, seq, bits, crc }，bits 的第 n 位是第 n 路 DO。
 * 每次变化追加一条，写满一个 4KB 扇区（256 条）才擦下一个扇区，磨损摊平到整个分区。
 * 开机扫描：每个扇区的第一条记录选出序号最大的扇区，再在该扇区里找最后一条 CRC 有效的记录。
 * 写到一半断电留下的残缺记录 CRC 不对，会被跳过，不会读出垃圾。
 * 没有任何有效记录（空白分区）时 has_value 为 0，调用者应保持全部关断，不能把空白当成"全开"。
 */
#define DO_STORE_SECTOR_SIZE    4096
#define DO_STORE_SLOT_SIZE      16
#define DO_STORE_SLOTS          (DO_STORE_SECTOR_SIZE / DO_STORE_SLOT_SIZE)

typedef struct
{
    const struct fal_partition *part;
    int sectors;            /* 使用的扇区数 */
    int cur_sector;         /* 正在写的扇区 */
    int next_slot;          /* 下一条记录的位置，等于 DO_STORE_SLOTS 表示这个扇区已满 */
    uint32_t seq;           /* 最后一条有效记录的序号 */
    uint32_t bits;          /* 最后一条有效记录的值 */
    int has_value;
} do_store_t;

/*
 * 打开并扫描。max_sectors 为 0 表示用整个分区，测试时可以限制扇区数。
 * 返回：0 成功，负数失败（找不到分区、分区小于一个扇区、读 Flash 失败）
 */
int do_store_open(do_store_t *s, const char *part_name, int max_sectors);

/* 值没有变化时不写，返回 0。返回负数表示写入或擦除失败 */
int do_store_save(do_store_t *s, uint32_t bits);

#endif
