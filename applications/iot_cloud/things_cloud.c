
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "third/cJSON.h"
#include "sys/log.h"
#include "base/io.h"
#include "base/ai.h"
#include "data_pool/data_pool.h"
#include "things_cloud.h"

#define PUSH_BUF_SIZE   512

/* 缓冲是静态的，只有 mqtt 任务调用 */
static char push_buf[PUSH_BUF_SIZE];
static things_ext_handler_t ext_handlers[THINGS_MAX_EXT_HANDLER];

static uint8_t clamp_cnt(int n)
{
    if(n < 0)
    {
        return 0;
    }
    if(n > THINGS_MAX_CH)
    {
        return THINGS_MAX_CH;
    }
    return (uint8_t)n;
}

/* 一个数据池点位的数值字节数，用来算摘要（联合体里没写到的高位字节可能是旧数据，不能整块算） */
static int pool_value_size(uint8_t type)
{
    switch(type)
    {
    case BOOL_TYPE: case UINT8_TYPE: case INT8_TYPE: case WORD_BIT_TYPE:
        return 1;
    case UINT16_TYPE: case INT16_TYPE:
        return 2;
    case UINT32_TYPE: case INT32_TYPE: case FLOAT_TYPE:
        return 4;
    case UINT64_TYPE: case INT64_TYPE: case DOUBLE_TYPE:
        return 8;
    default:
        return 0;
    }
}

static uint32_t fnv_add(uint32_t h, const void *p, int n)
{
    const uint8_t *b = (const uint8_t *)p;

    while(n-- > 0)
    {
        h ^= *b++;
        h *= 16777619U;
    }
    return h;
}

/* 数据池遍历的上下文：算摘要和组包共用 */
typedef struct
{
    uint32_t sig;
    cJSON *root;
    int cnt;
    int fail;
} pool_ctx_t;

/* 只处理状态有效且有 tag 的点位 */
static int pool_item_usable(const pool_item_t *it)
{
    return it->state == POOL_OK && it->tag != NULL && it->tag[0] != 0;
}

static int pool_sig_cb(const pool_item_t *it, void *arg)
{
    pool_ctx_t *c = (pool_ctx_t *)arg;

    if(!pool_item_usable(it))
    {
        return 0;
    }
    c->sig = fnv_add(c->sig, it->tag, (int)strlen(it->tag));
    c->sig = fnv_add(c->sig, &it->value.type, 1);
    if(it->value.type == STRING_TYPE)
    {
        c->sig = fnv_add(c->sig, it->value.s_data.str, (int)strnlen(it->value.s_data.str, sizeof(it->value.s_data.str)));
    }
    else
    {
        c->sig = fnv_add(c->sig, &it->value.n_data, pool_value_size(it->value.type));
    }
    return 0;
}

static int pool_pack_cb(const pool_item_t *it, void *arg)
{
    pool_ctx_t *c = (pool_ctx_t *)arg;
    const numerical_data_t *n = &it->value.n_data;
    cJSON *r = NULL;

    if(!pool_item_usable(it))
    {
        return 0;
    }
    switch(it->value.type)
    {
    case BOOL_TYPE: case WORD_BIT_TYPE: r = cJSON_AddBoolToObject(c->root, it->tag, (cJSON_bool)(n->bool_data != 0)); break;
    case UINT8_TYPE:  r = cJSON_AddNumberToObject(c->root, it->tag, n->u8_data); break;
    case INT8_TYPE:   r = cJSON_AddNumberToObject(c->root, it->tag, n->i8_data); break;
    case UINT16_TYPE: r = cJSON_AddNumberToObject(c->root, it->tag, n->u16_data); break;
    case INT16_TYPE:  r = cJSON_AddNumberToObject(c->root, it->tag, n->i16_data); break;
    case UINT32_TYPE: r = cJSON_AddNumberToObject(c->root, it->tag, n->u32_data); break;
    case INT32_TYPE:  r = cJSON_AddNumberToObject(c->root, it->tag, n->i32_data); break;
    case FLOAT_TYPE:  r = cJSON_AddNumberToObject(c->root, it->tag, n->float_data); break;
    case UINT64_TYPE: r = cJSON_AddNumberToObject(c->root, it->tag, (double)n->u64_data); break;
    case INT64_TYPE:  r = cJSON_AddNumberToObject(c->root, it->tag, (double)n->i64_data); break;
    case DOUBLE_TYPE: r = cJSON_AddNumberToObject(c->root, it->tag, n->double_data); break;
    case STRING_TYPE:
    {
        char str[sizeof(it->value.s_data.str) + 1];

        memcpy(str, it->value.s_data.str, sizeof(it->value.s_data.str));
        str[sizeof(it->value.s_data.str)] = 0;
        r = cJSON_AddStringToObject(c->root, it->tag, str);
        break;
    }
    default:
        return 0;
    }
    if(r == NULL)
    {
        c->fail = 1;
        return 1;
    }
    c->cnt++;
    return 0;
}

void things_state_read(things_state_t *s)
{
    int i;
    float v;

    memset(s, 0, sizeof(*s));
    s->di_cnt = clamp_cnt(io_di_count());
    s->do_cnt = clamp_cnt(io_do_count());
    s->ai_cnt = clamp_cnt(ai_count());

    for(i = 0; i < s->di_cnt; i++)
    {
        if(read_digital(DI_TYPE, (uint8_t)i) > 0)
        {
            s->di |= 1UL << i;
        }
    }
    for(i = 0; i < s->do_cnt; i++)
    {
        if(read_digital(DO_TYPE, (uint8_t)i) > 0)
        {
            s->dout |= 1UL << i;
        }
    }
    for(i = 0; i < s->ai_cnt; i++)
    {
        if(read_analog((uint8_t)i, &v) == 0)
        {
            s->ai[i] = v;
            s->ai_valid |= 1UL << i;
        }
    }

    /* 数据池没有初始化时 pool_foreach 直接返回错误，摘要保持 0 */
    {
        pool_ctx_t c;

        memset(&c, 0, sizeof(c));
        c.sig = 2166136261U;
        if(pool_foreach(POOL_ANY_CH, POOL_ANY_DEV, pool_sig_cb, &c) == 0)
        {
            s->pool_sig = c.sig;
        }
    }
}

int things_state_differs(const things_state_t *a, const things_state_t *b)
{
    int i;

    if(a->di_cnt != b->di_cnt || a->do_cnt != b->do_cnt || a->ai_cnt != b->ai_cnt)
    {
        return 1;
    }
    if(a->di != b->di || a->dout != b->dout || a->ai_valid != b->ai_valid || a->pool_sig != b->pool_sig)
    {
        return 1;
    }
    for(i = 0; i < a->ai_cnt; i++)
    {
        if(!((a->ai_valid >> i) & 1))
        {
            continue;
        }
        if(fabsf(a->ai[i] - b->ai[i]) >= THINGS_AI_CHANGE_THRESHOLD)
        {
            return 1;
        }
    }
    return 0;
}

int things_pack_state(const things_state_t *s, char *buf, int size)
{
    cJSON *root;
    char key[8];
    char val[16];
    int i, cnt = 0, fail = 0, ok;

    if(s == NULL || buf == NULL || size <= 0)
    {
        return -1;
    }
    root = cJSON_CreateObject();
    if(root == NULL)
    {
        return -3;
    }
    for(i = 0; i < s->di_cnt; i++)
    {
        snprintf(key, sizeof(key), "DI%d", i);
        fail |= (cJSON_AddBoolToObject(root, key, (cJSON_bool)((s->di >> i) & 1)) == NULL);
        cnt++;
    }
    for(i = 0; i < s->do_cnt; i++)
    {
        snprintf(key, sizeof(key), "DO%d", i);
        fail |= (cJSON_AddBoolToObject(root, key, (cJSON_bool)((s->dout >> i) & 1)) == NULL);
        cnt++;
    }
    for(i = 0; i < s->ai_cnt; i++)
    {
        if(!((s->ai_valid >> i) & 1))
        {
            continue;
        }
        snprintf(key, sizeof(key), "AI%d", i);
        snprintf(val, sizeof(val), "%.3f", s->ai[i]);
        fail |= (cJSON_AddStringToObject(root, key, val) == NULL);
        cnt++;
    }
    /* 数据池里的主站点位；数据池没有初始化时返回错误，当作没有点位 */
    {
        pool_ctx_t c;

        memset(&c, 0, sizeof(c));
        c.root = root;
        pool_foreach(POOL_ANY_CH, POOL_ANY_DEV, pool_pack_cb, &c);
        fail |= c.fail;
        cnt += c.cnt;
    }
    if(fail)
    {
        cJSON_Delete(root);
        return -3;
    }
    if(cnt == 0)
    {
        cJSON_Delete(root);
        return -1;
    }

    /* 预分配缓冲输出：放不下就失败，不会越界 */
    ok = cJSON_PrintPreallocated(root, buf, size, 0);
    cJSON_Delete(root);
    if(!ok)
    {
        LOG(ERR, "cloud pack too long (buffer %d), dropped\n", size);
        return -2;
    }
    return (int)strlen(buf);
}

int things_set_ext_handler(things_ext_handler_t h)
{
    int i;

    if(h == NULL)
    {
        return -1;
    }
    for(i = 0; i < THINGS_MAX_EXT_HANDLER; i++)
    {
        if(ext_handlers[i] == h)
        {
            return 0;
        }
        if(ext_handlers[i] == NULL)
        {
            ext_handlers[i] = h;
            return 0;
        }
    }
    return -1;
}

/* 严格解析 DO<数字>，后面不能有别的字符 */
static int parse_do_key(const char *key, int *ch)
{
    int n = 0;

    if(key == NULL || key[0] != 'D' || key[1] != 'O' || key[2] == '\0')
    {
        return -1;
    }
    key += 2;
    while(*key >= '0' && *key <= '9')
    {
        n = n * 10 + (*key - '0');
        if(n > 255)
        {
            return -1;
        }
        key++;
    }
    if(*key != '\0')
    {
        return -1;
    }
    *ch = n;
    return 0;
}

/* 返回 0 表示已执行 */
static int apply_one(const char *key, double value)
{
    int ch, i, handled_by_some = 0;

    if(parse_do_key(key, &ch) == 0)
    {
        /* 用 write_digital，不点亮条件动作灯 */
        if(write_digital((uint8_t)ch, value != 0 ? GPIO_HIGH : GPIO_LOW) != 0)
        {
            LOG(ERR, "cloud set %s failed\n", key);
            return -1;
        }
        return 0;
    }
    /* 其他键依次交给扩展回调（Modbus 主站点位），第一个处理成功的为准 */
    for(i = 0; i < THINGS_MAX_EXT_HANDLER && ext_handlers[i] != NULL; i++)
    {
        if(ext_handlers[i](key, value) == 0)
        {
            return 0;
        }
        handled_by_some = 1;
    }
    if(handled_by_some)
    {
        return -1;
    }
    LOG(INFO, "cloud key %s ignored\n", key);
    return -1;
}

int things_handle_push(const char *payload, int len)
{
    cJSON *root, *node;
    double v;
    int applied = 0;

    if(payload == NULL || len <= 0)
    {
        return -1;
    }
    if(len >= PUSH_BUF_SIZE)
    {
        LOG(ERR, "cloud push too long (%d), dropped\n", len);
        return -1;
    }
    /* coreMQTT 给的 payload 不带结束符，拷出来补 0 再解析 */
    memcpy(push_buf, payload, (size_t)len);
    push_buf[len] = '\0';

    root = cJSON_Parse(push_buf);
    if(root == NULL)
    {
        LOG(ERR, "cloud push is not valid json\n");
        return -2;
    }
    if(!cJSON_IsObject(root))
    {
        cJSON_Delete(root);
        return -2;
    }
    for(node = root->child; node != NULL; node = node->next)
    {
        if(node->string == NULL)
        {
            continue;
        }
        if(cJSON_IsBool(node))
        {
            v = cJSON_IsTrue(node) ? 1.0 : 0.0;
        }
        else if(cJSON_IsNumber(node))
        {
            v = node->valuedouble;
        }
        else
        {
            continue;
        }
        if(apply_one(node->string, v) == 0)
        {
            applied++;
        }
    }
    cJSON_Delete(root);
    return applied;
}
