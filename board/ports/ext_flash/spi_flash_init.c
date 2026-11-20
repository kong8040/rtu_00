/*
 * External SPI NOR flash (W25Q32 / W25Q64) on SPI2.
 *
 * SPI2: SCK=PB10, MISO=PB14, MOSI=PB15, CS=PE15
 *
 * Order matters, so everything is done in one function:
 *   1. CS pin high (flash not selected)
 *   2. attach the SPI device "spi20" to bus "spi2"
 *   3. probe the chip with SFUD (JEDEC ID / SFDP)
 *   4. fal_init() to build the partition table
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <drv_spi.h>
#include <drv_gpio.h>
#include <fal.h>
#include "dev_spi_flash.h"
#include "dev_spi_flash_sfud.h"

#define EXT_FLASH_SPI_BUS      "spi2"
#define EXT_FLASH_SPI_DEV      "spi20"
#define EXT_FLASH_CS_PIN       GET_PIN(E, 15)

#ifndef FAL_USING_NOR_FLASH_DEV_NAME
#define FAL_USING_NOR_FLASH_DEV_NAME   "norflash0"
#endif

static int ext_flash_init(void)
{
    rt_pin_mode(EXT_FLASH_CS_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(EXT_FLASH_CS_PIN, PIN_HIGH);

    if (rt_hw_spi_device_attach(EXT_FLASH_SPI_BUS, EXT_FLASH_SPI_DEV, EXT_FLASH_CS_PIN) != RT_EOK)
    {
        rt_kprintf("ext flash: attach %s to %s failed\n", EXT_FLASH_SPI_DEV, EXT_FLASH_SPI_BUS);
        return -RT_ERROR;
    }

    if (rt_sfud_flash_probe(FAL_USING_NOR_FLASH_DEV_NAME, EXT_FLASH_SPI_DEV) == RT_NULL)
    {
        rt_kprintf("ext flash: sfud probe failed\n");
        return -RT_ERROR;
    }

    if (fal_init() <= 0)
    {
        rt_kprintf("ext flash: fal init failed\n");
        return -RT_ERROR;
    }

    return RT_EOK;
}
INIT_COMPONENT_EXPORT(ext_flash_init);

static void ext_flash_info(void)
{
    sfud_flash_t flash = rt_sfud_flash_find_by_dev_name(FAL_USING_NOR_FLASH_DEV_NAME);

    if (flash == RT_NULL || !flash->init_ok)
    {
        rt_kprintf("ext flash: not ready\n");
        return;
    }

    rt_kprintf("chip      : %s\n", flash->chip.name ? flash->chip.name : "unknown");
    rt_kprintf("jedec id  : %02X %02X %02X\n", flash->chip.mf_id, flash->chip.type_id, flash->chip.capacity_id);
    rt_kprintf("capacity  : %u KB\n", (unsigned int)(flash->chip.capacity / 1024));
    rt_kprintf("erase size: %u B\n", (unsigned int)flash->chip.erase_gran);

    fal_show_part_table();
}
MSH_CMD_EXPORT(ext_flash_info, show external flash chip and FAL partitions);
