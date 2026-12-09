#include <stdint.h>
#include <string.h>

#include <fal.h>

#include "sys/log.h"
#include "sys/task.h"
#include "sys/delay_m.h"
#include "sys/sys_reset.h"
#include "config/config_tool.h"

#include "upgrade.h"

/*
 * App 侧升级接收。
 *
 * 分区擦除是「按需」做的：每块写之前看看这一块落在的 4KB 扇区擦过没有，
 * 没擦就擦一次。不能在第一块里把 512KB 全擦掉——上位机每块都等应答，
 * 整片擦除要好几秒，会直接超时。
 */

#define UP_PART_NAME        "download"
#define UP_SECTOR_SIZE      4096U
#define UP_DATA_BASE        0x1000U     /* 镜像从分区 0x1000 开始，前面 4KB 只放升级头 */
#define UP_PART_SIZE        (512U * 1024U)
#define UP_MAX_IMAGE        (UP_PART_SIZE - UP_DATA_BASE)
#define UP_CHUNK_HEAD       20U         /* cnt/len/is_last/crc/file_length */

static uint32_t up_erased_upto;         /* 已经擦到哪个偏移（不含），每轮从第一块重新算 */
static uint32_t up_crc;                 /* 边收边算的 CRC32，最后一块直接比对，不用回读整段 */

static uint32_t crc32_update(uint32_t crc, const uint8_t *buf, uint32_t len)
{
    uint32_t i, j;

    for(i = 0; i < len; i++)
    {
        crc ^= buf[i];
        for(j = 0; j < 8; j++)
        {
            crc = (crc & 1U) ? ((crc >> 1) ^ 0xEDB88320U) : (crc >> 1);
        }
    }
    return crc;
}

/* 应答发出去以后再重启，给上位机留时间收到成功应答 */
static void upgrade_reset_task(void *arg)
{
    (void)arg;
    delay_ms(800);
    LOG(INFO, "upgrade: image installed, rebooting into bootloader\n");
    sys_reset();
}

int upgrade_chunk_handle(const uint8_t *data, uint16_t dlen, uint16_t *err)
{
    const struct fal_partition *part;
    const upgrade_chunk_t *c = (const upgrade_chunk_t *)data;
    upgrade_header_t hdr;
    uint32_t off;

    if(dlen < UP_CHUNK_HEAD)
    {
        *err = CFG_TOOL_ERR_LENGTH;
        return -1;
    }
    if(c->len <= 0 || c->len > UPGRADE_CHUNK_SIZE || dlen < UP_CHUNK_HEAD + (uint16_t)c->len)
    {
        *err = CFG_TOOL_ERR_LENGTH;
        return -1;
    }
    if(c->cnt < 0 || c->file_length <= 0 || (uint32_t)c->file_length > UP_MAX_IMAGE)
    {
        *err = CFG_TOOL_ERR_RANGE;
        return -1;
    }
    off = UP_DATA_BASE + (uint32_t)c->cnt * UPGRADE_CHUNK_SIZE;
    if(off + (uint32_t)c->len > UP_PART_SIZE)
    {
        *err = CFG_TOOL_ERR_RANGE;
        return -1;
    }

    part = fal_partition_find(UP_PART_NAME);
    if(part == NULL)
    {
        LOG(ERR, "upgrade: partition %s not found\n", UP_PART_NAME);
        *err = CFG_TOOL_ERR_FLASH;
        return -1;
    }

    /* 第一块：清掉旧的升级头，重新开始记账 */
    if(c->cnt == 0)
    {
        if(fal_partition_erase(part, 0, UP_SECTOR_SIZE) < 0)
        {
            *err = CFG_TOOL_ERR_FLASH;
            return -1;
        }
        up_erased_upto = UP_DATA_BASE;
        up_crc = 0xFFFFFFFFU;
    }

    /* 按需擦除本块覆盖的扇区 */
    while(up_erased_upto < off + (uint32_t)c->len)
    {
        if(fal_partition_erase(part, up_erased_upto, UP_SECTOR_SIZE) < 0)
        {
            LOG(ERR, "upgrade: erase at %u failed\n", up_erased_upto);
            *err = CFG_TOOL_ERR_FLASH;
            return -1;
        }
        up_erased_upto += UP_SECTOR_SIZE;
    }

    if(fal_partition_write(part, off, c->data, (uint32_t)c->len) != (int)c->len)
    {
        LOG(ERR, "upgrade: write at %u failed\n", off);
        *err = CFG_TOOL_ERR_FLASH;
        return -1;
    }

    up_crc = crc32_update(up_crc, c->data, (uint32_t)c->len);

    if(!c->is_last)
    {
        return 0;
    }

    /*
     * 最后一块：用边收边算的 CRC 比对。
     * 不回读整段——377 KB 在外部 SPI Flash 上回读一遍要好几秒，上位机每块都等应答，
     * 会直接超时。boot 安装前还会再校验一次 CRC，所以这里错了也不会把板子搞砖。
     */
    if((~up_crc) != c->crc)
    {
        LOG(ERR, "upgrade: crc mismatch (got 0x%08x, expect 0x%08x)\n", ~up_crc, c->crc);
        *err = CFG_TOOL_ERR_VALIDATE;
        return -1;
    }

    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = UPGRADE_MAGIC;
    hdr.length = (uint32_t)c->file_length;
    hdr.crc32 = c->crc;
    if(fal_partition_write(part, 0, (const uint8_t *)&hdr, sizeof(hdr)) != (int)sizeof(hdr))
    {
        LOG(ERR, "upgrade: write header failed\n");
        *err = CFG_TOOL_ERR_FLASH;
        return -1;
    }

    LOG(INFO, "upgrade: %u bytes, crc 0x%08x ok\n", hdr.length, hdr.crc32);
    if(task_create_temp("upgrade_rst", upgrade_reset_task, NULL, 1024, 20) != 0)
    {
        /* 建任务失败也要重启，否则镜像一直不生效 */
        delay_ms(800);
        sys_reset();
    }
    return 0;
}

/*
 * app 启动时清掉 download 分区的升级头。
 *
 * boot 侧本来也要清，但实测 boot 里对这颗 SPI Flash 的擦除不生效（读没问题，
 * 擦除命令发下去头还在），结果每次开机都重装一遍。app 一定是在 boot 装完之后才跑的，
 * 这时候镜像已经在内部 Flash 里了，download 的头不再需要，在这里擦掉最稳妥。
 * 擦的是分区的第一个 4KB，镜像数据从 0x1000 开始，不会影响正在用的镜像。
 */
void upgrade_clear_pending(void)
{
    const struct fal_partition *part = fal_partition_find(UP_PART_NAME);

    if(part != NULL)
    {
        (void)fal_partition_erase(part, 0, UP_SECTOR_SIZE);
    }
}
