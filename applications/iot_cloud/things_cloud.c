
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "third/cJSON.h"
#include "sys/log.h"
#include "base/io.h"
#include "base/ai.h"
#include "things_cloud.h"

#define PUSH_BUF_SIZE   512

/* 缓冲是静态的，只有 mqtt 任务调用 */
static char push_buf[PUSH_BUF_SIZE];
static things_ext_handler_t ext_handler;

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
}

int things_state_differs(const things_state_t *a, const things_state_t *b)
{
    int i;

    if(a->di_cnt != b->di_cnt || a->do_cnt != b->do_cnt || a->ai_cnt != b->ai_cnt)
    {
        return 1;
    }
    if(a->di != b->di || a->dout != b->dout || a->ai_valid != b->ai_valid)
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

void things_set_ext_handler(things_ext_handler_t h)
{
    ext_handler = h;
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
    int ch;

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
    if(ext_handler != NULL)
    {
        return ext_handler(key, value);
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
