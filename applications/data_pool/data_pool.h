
#ifndef _DATA_POOL_H_
#define _DATA_POOL_H_

#include <stdint.h>

#include "data.h"

/*
 * 数据池：协议线程把采集到的点位写进来，上传线程读出去。
 *
 * - 点位按需注册，每个点单独 malloc 一次，开机后不释放；没有注册就不占内存。
 * - 按 key 查找用惰性创建的 hashmap 索引（key 存在点位里，长期有效）。
 * - 协议线程注册后拿到点位句柄，之后读写直接用句柄，不再查找。
 * - 所有接口内部用 DATA_POOL_MUTEX 保护，锁内只做 memcpy，不做 IO 和日志。
 * - 入池时间用 sys_tick_ms，超过 POOL_EXPIRE_SEC 没有更新的点视为过期。
 */
#define POOL_EXPIRE_SEC     120
#define POOL_MAX_POINTS     512
#define POOL_KEY_SIZE       48
#define POOL_TAG_SIZE       16
#define POOL_ANY_CH         (-1)
#define POOL_ANY_DEV        0xFFFFFFFFFFFFFFFFULL

/* 返回码 */
#define POOL_OK             0
#define POOL_ERR_ARG        (-1)    /* 参数错误，或 key/tag 太长 */
#define POOL_ERR_NOMEM      (-2)
#define POOL_ERR_EXISTS     (-3)    /* key 已注册 */
#define POOL_ERR_FULL       (-4)    /* 点位数达到 POOL_MAX_POINTS */
#define POOL_ERR_STATE      (-5)    /* pool_init 没有成功 */
#define POOL_INVALID        (-6)    /* 从未写入，或最近一次采集失败（status <= 0） */
#define POOL_EXPIRED        (-7)    /* 超过 POOL_EXPIRE_SEC 没有更新 */

typedef struct pool_point pool_point_t;

/* 遍历时传给回调的快照，key 和 tag 指向点位内部，长期有效 */
typedef struct
{
    const char *key;
    const char *tag;
    uint8_t ch;
    uint64_t dev_id;
    int state;              /* POOL_OK / POOL_INVALID / POOL_EXPIRED */
    data_t value;
} pool_item_t;
typedef int (*pool_cb)(const pool_item_t *item, void *arg);

/* 创建互斥锁，可重复调用。返回 0 成功，负数失败 */
int pool_init(void);

/* 释放所有点位和索引，之前拿到的句柄全部失效。调试和测试用 */
void pool_deinit(void);

/*
 * 注册点位。type 取 data.h 的数据类型，ratio 为系数，ch 为通道，dev_id 为设备号。
 * 成功时 *out 为新点位。key 已存在时返回 POOL_ERR_EXISTS，*out 为已有点位。
 */
int pool_register(const char *key, const char *tag, uint8_t type, float ratio,
                  uint8_t ch, uint64_t dev_id, pool_point_t **out);

/* 按 key 查找，找不到返回 NULL */
pool_point_t *pool_find(const char *key);

/*
 * 写入一次采集结果。status > 0 表示成功，此时才拷贝 v；status <= 0 表示失败，保留旧值，
 * v 可以为 NULL。字符串按点位缓冲区长度截断。入池时刻由内部取 sys_tick_ms。
 */
int pool_set(pool_point_t *p, int status, const data_t *v);

/* 读出一个点。返回 POOL_OK / POOL_INVALID / POOL_EXPIRED，out 总是被填充 */
int pool_get(pool_point_t *p, data_t *out);

/* 同 pool_get，按指定时刻 now_ms 判断过期，测试用 */
int pool_get_at(pool_point_t *p, data_t *out, uint32_t now_ms);

/*
 * 按通道和设备遍历，ch 为 POOL_ANY_CH、dev_id 为 POOL_ANY_DEV 表示不过滤。
 * 每个点在锁内拷成快照，回调在锁外执行，所以回调里可以做 IO 和组包。
 * 回调返回非 0 时提前结束。返回 0 遍历完成，回调的非 0 值，或负数错误码。
 */
int pool_foreach(int ch, uint64_t dev_id, pool_cb cb, void *arg);

int pool_count(void);

#endif
