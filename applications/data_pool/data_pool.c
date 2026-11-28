
#include <stdlib.h>
#include <string.h>

#include "third/hashmap.h"
#include "sys/mutex.h"
#include "sys/sys_tick.h"
#include "data_pool.h"

struct pool_point
{
    char key[POOL_KEY_SIZE];
    char tag[POOL_TAG_SIZE];
    uint8_t ch;
    uint64_t dev_id;
    data_t value;
    uint32_t tick;              /* 最近一次写入的 sys_tick_ms */
    uint8_t written;            /* 是否写入过 */
    struct pool_point *next;    /* 按注册顺序串成链表，只增不减 */
};

static map_t index_map;         /* 惰性创建，没有点位时不占内存 */
static pool_point_t *head;
static pool_point_t *tail;
static int count;
static int inited;

int pool_init(void)
{
    if(inited)
    {
        return 0;
    }
    if(init_mutex(DATA_POOL_MUTEX) != 0)
    {
        return -1;
    }
    inited = 1;
    return 0;
}

void pool_deinit(void)
{
    pool_point_t *p, *next;

    if(!inited)
    {
        return;
    }
    take_mutex(DATA_POOL_MUTEX);
    for(p = head; p != NULL; p = next)
    {
        next = p->next;
        free(p);
    }
    head = NULL;
    tail = NULL;
    count = 0;
    if(index_map != NULL)
    {
        hashmap_free(index_map);
        index_map = NULL;
    }
    release_mutex(DATA_POOL_MUTEX);
}

int pool_register(const char *key, const char *tag, uint8_t type, float ratio,
                  uint8_t ch, uint64_t dev_id, pool_point_t **out)
{
    pool_point_t *p;
    any_t exist = NULL;
    size_t key_len, tag_len;
    int ret = POOL_OK;

    if(key == NULL || tag == NULL || out == NULL)
    {
        return POOL_ERR_ARG;
    }
    *out = NULL;
    key_len = strlen(key);
    tag_len = strlen(tag);
    /* key 拼接结果放不下就拒绝，不能截断，否则不同点位会撞 key */
    if(key_len == 0 || key_len >= POOL_KEY_SIZE || tag_len >= POOL_TAG_SIZE)
    {
        return POOL_ERR_ARG;
    }
    if(!inited)
    {
        return POOL_ERR_STATE;
    }

    take_mutex(DATA_POOL_MUTEX);
    if(index_map == NULL)
    {
        index_map = hashmap_new();
        if(index_map == NULL)
        {
            ret = POOL_ERR_NOMEM;
            goto done;
        }
    }
    /* 查重和插入在同一个临界区内 */
    if(hashmap_get(index_map, (char *)key, &exist) == MAP_OK)
    {
        *out = (pool_point_t *)exist;
        ret = POOL_ERR_EXISTS;
        goto done;
    }
    if(count >= POOL_MAX_POINTS)
    {
        ret = POOL_ERR_FULL;
        goto done;
    }
    p = (pool_point_t *)calloc(1, sizeof(pool_point_t));
    if(p == NULL)
    {
        ret = POOL_ERR_NOMEM;
        goto done;
    }
    memcpy(p->key, key, key_len + 1);
    memcpy(p->tag, tag, tag_len + 1);
    p->ch = ch;
    p->dev_id = dev_id;
    p->value.type = type;
    p->value.ratio = ratio;
    /* hashmap 只借用 key 指针，这里给它点位内部的 key，点位不会被释放 */
    if(hashmap_put(index_map, p->key, p) != MAP_OK)
    {
        free(p);
        ret = POOL_ERR_NOMEM;
        goto done;
    }
    if(tail == NULL)
    {
        head = p;
    }
    else
    {
        tail->next = p;
    }
    tail = p;
    count++;
    *out = p;
done:
    release_mutex(DATA_POOL_MUTEX);
    return ret;
}

pool_point_t *pool_find(const char *key)
{
    any_t item = NULL;
    pool_point_t *p = NULL;

    if(key == NULL || !inited)
    {
        return NULL;
    }
    /* 其它线程可能正在注册，hashmap 会 rehash，所以查找也要加锁 */
    take_mutex(DATA_POOL_MUTEX);
    if(index_map != NULL && hashmap_get(index_map, (char *)key, &item) == MAP_OK)
    {
        p = (pool_point_t *)item;
    }
    release_mutex(DATA_POOL_MUTEX);
    return p;
}

int pool_set(pool_point_t *p, int status, const data_t *v)
{
    if(p == NULL)
    {
        return POOL_ERR_ARG;
    }
    take_mutex(DATA_POOL_MUTEX);
    p->value.status = status;
    if(status > 0 && v != NULL)
    {
        if(p->value.type == STRING_TYPE)
        {
            /* 按点位缓冲区长度截断，并保证以 0 结束 */
            strncpy(p->value.s_data.str, v->s_data.str, sizeof(p->value.s_data.str) - 1);
            p->value.s_data.str[sizeof(p->value.s_data.str) - 1] = '\0';
        }
        else
        {
            memcpy(&p->value.n_data, &v->n_data, sizeof(numerical_data_t));
        }
    }
    p->tick = sys_tick_ms();
    p->written = 1;
    release_mutex(DATA_POOL_MUTEX);
    return POOL_OK;
}

/* 在锁内调用：计算点位当前状态 */
static int point_state(const pool_point_t *p, uint32_t now_ms)
{
    if(!p->written || p->value.status <= 0)
    {
        return POOL_INVALID;
    }
    /* 有符号相减，32 位回绕不影响结果。now_ms 是加锁之前取的，期间别的线程可能刚写入，
     * tick 会比 now_ms 新，差值为负，不能算过期 */
    if((int32_t)(now_ms - p->tick) > (int32_t)((uint32_t)POOL_EXPIRE_SEC * 1000U))
    {
        return POOL_EXPIRED;
    }
    return POOL_OK;
}

int pool_get_at(pool_point_t *p, data_t *out, uint32_t now_ms)
{
    int state;

    if(p == NULL || out == NULL)
    {
        return POOL_ERR_ARG;
    }
    take_mutex(DATA_POOL_MUTEX);
    state = point_state(p, now_ms);
    memcpy(out, &p->value, sizeof(data_t));
    release_mutex(DATA_POOL_MUTEX);
    return state;
}

int pool_get(pool_point_t *p, data_t *out)
{
    return pool_get_at(p, out, sys_tick_ms());
}

int pool_foreach(int ch, uint64_t dev_id, pool_cb cb, void *arg)
{
    pool_point_t *p;
    pool_item_t item;
    uint32_t now;
    int ret;

    if(cb == NULL)
    {
        return POOL_ERR_ARG;
    }
    if(!inited)
    {
        return POOL_ERR_STATE;
    }
    now = sys_tick_ms();
    take_mutex(DATA_POOL_MUTEX);
    p = head;
    release_mutex(DATA_POOL_MUTEX);

    while(p != NULL)
    {
        int match;

        /* 每个点单独加锁拷快照：链表只增不减，节点不会被释放，
         * 锁外执行回调，上传线程组包时不会拖住采集线程 */
        take_mutex(DATA_POOL_MUTEX);
        match = (ch == POOL_ANY_CH || p->ch == ch) &&
                (dev_id == POOL_ANY_DEV || p->dev_id == dev_id);
        if(match)
        {
            item.key = p->key;
            item.tag = p->tag;
            item.ch = p->ch;
            item.dev_id = p->dev_id;
            item.state = point_state(p, now);
            memcpy(&item.value, &p->value, sizeof(data_t));
        }
        release_mutex(DATA_POOL_MUTEX);

        if(match)
        {
            ret = cb(&item, arg);
            if(ret != 0)
            {
                return ret;
            }
        }
        take_mutex(DATA_POOL_MUTEX);
        p = p->next;
        release_mutex(DATA_POOL_MUTEX);
    }
    return 0;
}

int pool_count(void)
{
    int n;

    if(!inited)
    {
        return 0;
    }
    take_mutex(DATA_POOL_MUTEX);
    n = count;
    release_mutex(DATA_POOL_MUTEX);
    return n;
}
