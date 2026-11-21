/*
 * External SPI NOR flash (W25Q32 / W25Q64) partition table for FAL.
 *
 * The flash device is registered by fal_flash_sfud_port.c under the name
 * FAL_USING_NOR_FLASH_DEV_NAME ("norflash0"). Its capacity and erase size are
 * read from the chip at init time, so W25Q32 (4MB) and W25Q64 (8MB) share the
 * same code. All partitions below stay inside the first 4MB.
 */

#ifndef _FAL_CFG_H_
#define _FAL_CFG_H_

#include <rtconfig.h>
#include <board.h>

/* drv_flash_f4.c builds the on-chip FAL devices when RT_USING_FAL is on and needs these.
 * The on-chip devices are not in FAL_FLASH_DEV_TABLE, so they are not used as partitions. */
#define FLASH_SIZE_GRANULARITY_16K     (4 * 16 * 1024)
#define FLASH_SIZE_GRANULARITY_64K     (64 * 1024)
#define FLASH_SIZE_GRANULARITY_128K    (3 * 128 * 1024)
#define STM32_FLASH_START_ADRESS_16K   (STM32_FLASH_START_ADRESS)
#define STM32_FLASH_START_ADRESS_64K   (STM32_FLASH_START_ADRESS + 0x10000)
#define STM32_FLASH_START_ADRESS_128K  (STM32_FLASH_START_ADRESS + 0x20000)

#define NOR_FLASH_DEV_NAME             "norflash0"

/* ===================== Flash device Configuration ========================= */
extern struct fal_flash_dev nor_flash0;

/* flash device table */
#define FAL_FLASH_DEV_TABLE                                          \
{                                                                    \
    &nor_flash0,                                                     \
}

/* ====================== Partition Configuration ========================== */
#ifdef FAL_PART_HAS_TABLE_CFG
/* partition table */
#define FAL_PART_TABLE                                                                    \
{                                                                                         \
    {FAL_PART_MAGIC_WORD,       "opt", NOR_FLASH_DEV_NAME,  0x000000,    8 * 1024, 0},   \
    {FAL_PART_MAGIC_WORD,       "cfg", NOR_FLASH_DEV_NAME,  0x002000,   16 * 1024, 0},   \
    {FAL_PART_MAGIC_WORD,     "state", NOR_FLASH_DEV_NAME,  0x010000,   64 * 1024, 0},   \
    {FAL_PART_MAGIC_WORD,       "log", NOR_FLASH_DEV_NAME,  0x020000,  128 * 1024, 0},   \
    {FAL_PART_MAGIC_WORD,  "download", NOR_FLASH_DEV_NAME,  0x100000,  512 * 1024, 0},   \
    {FAL_PART_MAGIC_WORD,    "backup", NOR_FLASH_DEV_NAME,  0x180000,  512 * 1024, 0},   \
    {FAL_PART_MAGIC_WORD,     "other", NOR_FLASH_DEV_NAME,  0x200000, 1024 * 1024, 0},   \
}
#endif /* FAL_PART_HAS_TABLE_CFG */

#endif /* _FAL_CFG_H_ */
