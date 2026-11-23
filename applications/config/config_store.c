
#include <stddef.h>
#include <string.h>

#include <fal.h>

#include "common/crc.h"
#include "config_store.h"

#define FLASH_SECTOR_SIZE   4096    /* 外部 Flash 的擦除粒度 */
#define VERIFY_CHUNK        128     /* 写后读回校验时每次读取的字节数 */

/* 头部中参与 CRC 的长度：crc 字段之前的全部字节 */
#define HEADER_CRC_LEN      offsetof(cfg_header_t, crc)

static uint32_t crc_of_header(const cfg_header_t *h)
{
    uint32_t crc = crc32_init();
    crc = crc32_update(crc, (const uint8_t *)h, HEADER_CRC_LEN);
    return crc;
}

/* 从分区读取负载并继续累计 CRC，分块读取，不需要额外的大缓冲区 */
static int crc_of_payload(const struct fal_partition *part, uint32_t crc_in,
                          uint16_t len, uint32_t *crc_out)
{
    uint8_t chunk[VERIFY_CHUNK];
    uint32_t crc = crc_in;
    uint16_t done = 0;

    while(done < len)
    {
        uint16_t n = len - done;
        if(n > VERIFY_CHUNK)
        {
            n = VERIFY_CHUNK;
        }
        if(fal_partition_read(part, sizeof(cfg_header_t) + done, chunk, n) != (int)n)
        {
            return CFG_STORE_ERR_FLASH;
        }
        crc = crc32_update(crc, chunk, n);
        done += n;
    }
    *crc_out = crc32_final(crc);
    return CFG_STORE_OK;
}

int cfg_store_load(const char *part_name, uint32_t magic, uint16_t ver,
                   void *buf, uint16_t len, uint32_t *seq)
{
    const struct fal_partition *part;
    cfg_header_t h;
    uint32_t crc;
    int ret;

    if(part_name == NULL || buf == NULL || len == 0)
    {
        return CFG_STORE_ERR_ARG;
    }
    part = fal_partition_find(part_name);
    if(part == NULL)
    {
        return CFG_STORE_ERR_PART;
    }
    if(sizeof(cfg_header_t) + len > part->len)
    {
        return CFG_STORE_ERR_ARG;
    }

    if(fal_partition_read(part, 0, (uint8_t *)&h, sizeof(h)) != (int)sizeof(h))
    {
        return CFG_STORE_ERR_FLASH;
    }
    if(h.magic != magic)
    {
        return CFG_STORE_ERR_HEADER;
    }
    if(h.ver != ver)
    {
        return CFG_STORE_ERR_VER;
    }
    if(h.len != len)
    {
        return CFG_STORE_ERR_HEADER;
    }

    /* 先校验 CRC，通过后才把负载读进调用者的缓冲区 */
    ret = crc_of_payload(part, crc_of_header(&h), len, &crc);
    if(ret != CFG_STORE_OK)
    {
        return ret;
    }
    if(crc != h.crc)
    {
        return CFG_STORE_ERR_CRC;
    }
    if(fal_partition_read(part, sizeof(cfg_header_t), (uint8_t *)buf, len) != (int)len)
    {
        return CFG_STORE_ERR_FLASH;
    }
    if(seq != NULL)
    {
        *seq = h.seq;
    }
    return CFG_STORE_OK;
}

int cfg_store_save(const char *part_name, uint32_t magic, uint16_t ver,
                   const void *buf, uint16_t len, uint32_t seq)
{
    const struct fal_partition *part;
    cfg_header_t h;
    uint32_t total, erase_len, crc;
    int ret;

    if(part_name == NULL || buf == NULL || len == 0)
    {
        return CFG_STORE_ERR_ARG;
    }
    part = fal_partition_find(part_name);
    if(part == NULL)
    {
        return CFG_STORE_ERR_PART;
    }

    total = sizeof(cfg_header_t) + len;
    if(total > part->len)
    {
        return CFG_STORE_ERR_ARG;
    }
    /* 只擦除需要的扇区，向上取整到擦除粒度，且不超过分区大小 */
    erase_len = (total + FLASH_SECTOR_SIZE - 1) / FLASH_SECTOR_SIZE * FLASH_SECTOR_SIZE;
    if(erase_len > part->len)
    {
        erase_len = part->len;
    }

    memset(&h, 0, sizeof(h));
    h.magic = magic;
    h.ver = ver;
    h.len = len;
    h.seq = seq;
    {
        uint32_t c = crc_of_header(&h);
        c = crc32_update(c, (const uint8_t *)buf, len);
        h.crc = crc32_final(c);
    }

    if(fal_partition_erase(part, 0, erase_len) < 0)
    {
        return CFG_STORE_ERR_FLASH;
    }
    /* 先写负载，最后写头部，头部是提交标记 */
    if(fal_partition_write(part, sizeof(cfg_header_t), (const uint8_t *)buf, len) != (int)len)
    {
        return CFG_STORE_ERR_FLASH;
    }
    if(fal_partition_write(part, 0, (const uint8_t *)&h, sizeof(h)) != (int)sizeof(h))
    {
        return CFG_STORE_ERR_FLASH;
    }

    /* 读回校验：从 Flash 重新计算 CRC，与写入的头部比较 */
    ret = crc_of_payload(part, crc_of_header(&h), len, &crc);
    if(ret != CFG_STORE_OK)
    {
        return ret;
    }
    if(crc != h.crc)
    {
        return CFG_STORE_ERR_FLASH;
    }
    return CFG_STORE_OK;
}
