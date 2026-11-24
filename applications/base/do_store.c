
#include <stddef.h>
#include <string.h>

#include "common/crc.h"
#include "do_store.h"

#define DO_MAGIC    0x444F5354u     /* "DOST" */

typedef struct
{
    uint32_t magic;
    uint32_t seq;
    uint32_t bits;
    uint32_t crc;
} do_record_t;

static uint32_t record_crc(const do_record_t *r)
{
    uint32_t crc = crc32_init();

    crc = crc32_update(crc, (const uint8_t *)r, offsetof(do_record_t, crc));
    return crc32_final(crc);
}

static uint32_t slot_offset(int sector, int slot)
{
    return (uint32_t)sector * DO_STORE_SECTOR_SIZE + (uint32_t)slot * DO_STORE_SLOT_SIZE;
}

/* 读一个位置。返回：0 有效记录，1 空白，2 非空白但无效（残缺或损坏），负数读 Flash 失败 */
static int read_slot(const do_store_t *s, int sector, int slot, do_record_t *r)
{
    const uint8_t *b = (const uint8_t *)r;
    int i, blank = 1;

    if(fal_partition_read(s->part, slot_offset(sector, slot), (uint8_t *)r, sizeof(do_record_t)) != (int)sizeof(do_record_t))
    {
        return -1;
    }
    for(i = 0; i < (int)sizeof(do_record_t); i++)
    {
        if(b[i] != 0xFF)
        {
            blank = 0;
            break;
        }
    }
    if(blank)
    {
        return 1;
    }
    if(r->magic != DO_MAGIC || r->crc != record_crc(r))
    {
        return 2;
    }
    return 0;
}

int do_store_open(do_store_t *s, const char *part_name, int max_sectors)
{
    do_record_t r;
    int sec, slot, ret, best = -1, first_used = -1;
    uint32_t best_seq = 0;

    if(s == NULL || part_name == NULL)
    {
        return -1;
    }
    memset(s, 0, sizeof(do_store_t));
    s->part = fal_partition_find(part_name);
    if(s->part == NULL)
    {
        return -2;
    }
    s->sectors = (int)(s->part->len / DO_STORE_SECTOR_SIZE);
    if(max_sectors > 0 && max_sectors < s->sectors)
    {
        s->sectors = max_sectors;
    }
    if(s->sectors < 1)
    {
        return -3;
    }

    /* 每个扇区只看第一条记录：序号最大的就是最新的扇区 */
    for(sec = 0; sec < s->sectors; sec++)
    {
        ret = read_slot(s, sec, 0, &r);
        if(ret < 0)
        {
            return -4;
        }
        if(ret == 0 && (best < 0 || (int32_t)(r.seq - best_seq) > 0))
        {
            best = sec;
            best_seq = r.seq;
        }
        if(ret != 1 && first_used < 0)
        {
            first_used = sec;
        }
    }
    /* 没有任何有效的第一条记录：如果有扇区的第一条是残缺的，必须从那个扇区继续，
     * 残缺的位置已经不能再写，否则从 0 号扇区开始 */
    s->cur_sector = best >= 0 ? best : (first_used >= 0 ? first_used : 0);

    /* 在这个扇区里找最后一条有效记录和第一个可写的位置 */
    for(slot = 0; slot < DO_STORE_SLOTS; slot++)
    {
        ret = read_slot(s, s->cur_sector, slot, &r);
        if(ret < 0)
        {
            return -4;
        }
        if(ret == 1)
        {
            break;
        }
        s->next_slot = slot + 1;
        if(ret == 0)
        {
            s->seq = r.seq;
            s->bits = r.bits;
            s->has_value = 1;
        }
    }
    return 0;
}

int do_store_save(do_store_t *s, uint32_t bits)
{
    do_record_t r, back;

    if(s == NULL || s->part == NULL)
    {
        return -1;
    }
    if(s->has_value && s->bits == bits)
    {
        return 0;
    }
    if(s->next_slot >= DO_STORE_SLOTS)
    {
        int next = (s->cur_sector + 1) % s->sectors;

        if(fal_partition_erase(s->part, (uint32_t)next * DO_STORE_SECTOR_SIZE, DO_STORE_SECTOR_SIZE) < 0)
        {
            return -2;
        }
        s->cur_sector = next;
        s->next_slot = 0;
    }

    memset(&r, 0, sizeof(r));
    r.magic = DO_MAGIC;
    r.seq = s->seq + 1;
    r.bits = bits;
    r.crc = record_crc(&r);

    if(fal_partition_write(s->part, slot_offset(s->cur_sector, s->next_slot), (const uint8_t *)&r, sizeof(r)) != (int)sizeof(r))
    {
        s->next_slot++;     /* 这个位置可能已经被写过，不能再用 */
        return -3;
    }
    /* 读回比较，写失败时位置也不再使用，下一次写入换下一个位置 */
    if(fal_partition_read(s->part, slot_offset(s->cur_sector, s->next_slot), (uint8_t *)&back, sizeof(back)) != (int)sizeof(back) ||
       memcmp(&back, &r, sizeof(r)) != 0)
    {
        s->next_slot++;
        return -4;
    }
    s->next_slot++;
    s->seq = r.seq;
    s->bits = bits;
    s->has_value = 1;
    return 0;
}
