
#include <stdio.h>
#include <string.h>

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST

#include "sys/sys_tick.h"
#include "data_pool.h"

/*
 * 数据池的板上自测，命令：pool_test
 * 测试会清空整个池（pool_deinit），所以池里已有真实点位时拒绝运行。
 */
static int check(const char *name, int ok)
{
    rt_kprintf("  %-46s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static int visit_count(const pool_item_t *item, void *arg)
{
    int *n = (int *)arg;

    if(item->key == NULL || item->tag == NULL)
    {
        return -1;
    }
    (*n)++;
    return 0;
}

static int visit_stop(const pool_item_t *item, void *arg)
{
    (void)item;
    (*(int *)arg)++;
    return 7;
}

static int visit_ok_sum(const pool_item_t *item, void *arg)
{
    if(item->state == POOL_OK)
    {
        *(int *)arg += item->value.n_data.i32_data;
    }
    return 0;
}

int pool_test(int argc, char **argv)
{
    pool_point_t *a = NULL, *b = NULL, *c = NULL, *s = NULL, *dup = NULL, *none = NULL;
    data_t v, out;
    char longkey[POOL_KEY_SIZE + 8];
    uint32_t now;
    int n, sum, pass = 1;

    (void)argc;
    (void)argv;

    pass &= check("init", pool_init() == 0);
    pass &= check("init is idempotent", pool_init() == 0);
    if(pool_count() != 0)
    {
        rt_kprintf("pool is not empty (%d points), reboot and run again\n", pool_count());
        return -1;
    }

    pass &= check("empty pool: find returns NULL", pool_find("0.1.0.3") == NULL);
    pass &= check("empty pool: foreach visits nothing",
                  (n = 0, pool_foreach(POOL_ANY_CH, POOL_ANY_DEV, visit_count, &n) == 0 && n == 0));

    pass &= check("register a (ch0 dev1)", pool_register("0.1.0.3", "temp", INT32_TYPE, 1.0f, 0, 1, &a) == POOL_OK && a != NULL);
    pass &= check("register b (ch0 dev1)", pool_register("0.1.1.3", "humi", INT32_TYPE, 1.0f, 0, 1, &b) == POOL_OK && b != NULL);
    pass &= check("register c (ch1 dev2)", pool_register("1.2.0.3", "volt", INT32_TYPE, 1.0f, 1, 2, &c) == POOL_OK && c != NULL);
    pass &= check("register string point", pool_register("0.1.9.3", "name", STRING_TYPE, 1.0f, 0, 1, &s) == POOL_OK && s != NULL);
    pass &= check("count", pool_count() == 4);
    pass &= check("duplicate key rejected, returns existing",
                  pool_register("0.1.0.3", "x", INT32_TYPE, 1.0f, 0, 1, &dup) == POOL_ERR_EXISTS && dup == a);
    pass &= check("count unchanged after duplicate", pool_count() == 4);

    memset(longkey, 'k', sizeof(longkey));
    longkey[sizeof(longkey) - 1] = '\0';
    pass &= check("key too long rejected", pool_register(longkey, "t", INT32_TYPE, 1.0f, 0, 1, &none) == POOL_ERR_ARG && none == NULL);
    pass &= check("tag too long rejected", pool_register("k", "0123456789abcdefg", INT32_TYPE, 1.0f, 0, 1, &none) == POOL_ERR_ARG);
    pass &= check("empty key rejected", pool_register("", "t", INT32_TYPE, 1.0f, 0, 1, &none) == POOL_ERR_ARG);
    pass &= check("NULL arguments rejected", pool_register(NULL, "t", INT32_TYPE, 1.0f, 0, 1, &none) == POOL_ERR_ARG &&
                  pool_set(NULL, 1, NULL) == POOL_ERR_ARG && pool_get(a, NULL) == POOL_ERR_ARG);

    pass &= check("find a by key", pool_find("0.1.0.3") == a && pool_find("1.2.0.3") == c);
    pass &= check("find missing key", pool_find("9.9.9.9") == NULL);

    pass &= check("never written is INVALID", pool_get(a, &out) == POOL_INVALID);

    memset(&v, 0, sizeof(v));
    v.n_data.i32_data = 123;
    pass &= check("set a = 123", pool_set(a, 1, &v) == POOL_OK);
    pass &= check("get a = 123", pool_get(a, &out) == POOL_OK && out.n_data.i32_data == 123 &&
                  out.type == INT32_TYPE && out.status == 1);

    v.n_data.i32_data = 999;
    pass &= check("failed read keeps old value, state INVALID",
                  pool_set(a, -1, &v) == POOL_OK && pool_get(a, &out) == POOL_INVALID && out.n_data.i32_data == 123);
    pass &= check("failed read with NULL value is fine", pool_set(a, 0, NULL) == POOL_OK);
    v.n_data.i32_data = 456;
    now = sys_tick_ms();    /* 取在写入之前，写入时刻一定不早于它 */
    pass &= check("recovers after a good read", pool_set(a, 1, &v) == POOL_OK && pool_get(a, &out) == POOL_OK && out.n_data.i32_data == 456);

    /* 过期：刚写入时不过期，边界 120 秒仍有效，121 秒后过期 */
    pass &= check("not expired right after write", pool_get_at(a, &out, now) == POOL_OK);
    pass &= check("valid at the 120 s boundary", pool_get_at(a, &out, now + POOL_EXPIRE_SEC * 1000U) == POOL_OK);
    pass &= check("expired after 121 s", pool_get_at(a, &out, now + (POOL_EXPIRE_SEC + 1) * 1000U) == POOL_EXPIRED);

    /* 字符串按缓冲区长度截断并补结束符 */
    memset(&v, 'x', sizeof(v));
    pass &= check("long string is truncated and terminated",
                  pool_set(s, 1, &v) == POOL_OK && pool_get(s, &out) == POOL_OK &&
                  out.s_data.str[sizeof(out.s_data.str) - 1] == '\0' &&
                  strlen(out.s_data.str) == sizeof(out.s_data.str) - 1);

    /* 遍历与过滤 */
    memset(&v, 0, sizeof(v));
    v.n_data.i32_data = 10;
    pool_set(b, 1, &v);
    v.n_data.i32_data = 100;
    pool_set(c, 1, &v);
    pass &= check("foreach all", (n = 0, pool_foreach(POOL_ANY_CH, POOL_ANY_DEV, visit_count, &n) == 0 && n == 4));
    pass &= check("foreach ch0", (n = 0, pool_foreach(0, POOL_ANY_DEV, visit_count, &n) == 0 && n == 3));
    pass &= check("foreach ch1", (n = 0, pool_foreach(1, POOL_ANY_DEV, visit_count, &n) == 0 && n == 1));
    pass &= check("foreach ch0 dev1", (n = 0, pool_foreach(0, 1, visit_count, &n) == 0 && n == 3));
    pass &= check("foreach ch0 dev2 (none)", (n = 0, pool_foreach(0, 2, visit_count, &n) == 0 && n == 0));
    pass &= check("foreach stops when callback returns non-zero",
                  (n = 0, pool_foreach(POOL_ANY_CH, POOL_ANY_DEV, visit_stop, &n) == 7 && n == 1));
    pass &= check("foreach only counts valid points",
                  (sum = 0, pool_foreach(POOL_ANY_CH, POOL_ANY_DEV, visit_ok_sum, &sum) == 0 && sum == 456 + 10 + 100));

    /* 释放后可以重新使用，同一个 key 又能注册 */
    pool_deinit();
    pass &= check("deinit empties the pool", pool_count() == 0 && pool_find("0.1.0.3") == NULL);
    pass &= check("register again after deinit", pool_register("0.1.0.3", "temp", INT32_TYPE, 1.0f, 0, 1, &a) == POOL_OK);
    pool_deinit();

    rt_kprintf("pool_test: %s (sizeof(data_t)=%u)\n", pass ? "ALL PASS" : "FAILED", (unsigned)sizeof(data_t));
    return pass ? 0 : -1;
}
MSH_CMD_EXPORT(pool_test, run the data_pool self-test);

/* pool_dump：遍历数据池，打印每个点的 key、tag、状态和值。只读，浮点按 x1000 的整数打印 */
static int dump_cb(const pool_item_t *it, void *arg)
{
    const data_t *v = &it->value;
    long long n = 0;

    (void)arg;
    switch(v->type)
    {
    case BOOL_TYPE:   n = v->n_data.bool_data; break;
    case UINT16_TYPE: n = v->n_data.u16_data; break;
    case INT16_TYPE:  n = v->n_data.i16_data; break;
    case UINT32_TYPE: n = v->n_data.u32_data; break;
    case INT32_TYPE:  n = v->n_data.i32_data; break;
    case FLOAT_TYPE:  n = (long long)(v->n_data.float_data * 1000.0f); break;
    case DOUBLE_TYPE: n = (long long)(v->n_data.double_data * 1000.0); break;
    default: break;
    }
    rt_kprintf("  %-14s tag=%-8s state=%d type=%d value=%d%s\n", it->key, it->tag, it->state, v->type, (int)n,
               (v->type == FLOAT_TYPE || v->type == DOUBLE_TYPE) ? " (x1000)" : "");
    return 0;
}

static void pool_dump(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    rt_kprintf("pool points: %d\n", pool_count());
    pool_foreach(POOL_ANY_CH, POOL_ANY_DEV, dump_cb, NULL);
}
MSH_CMD_EXPORT(pool_dump, dump all data pool points);

/* master_write <tag> <值>：走和云端下行相同的路径（things_handle_push），用来验证主站点位的下行写入 */
#include "iot_cloud/things_cloud.h"
static void master_write(int argc, char **argv)
{
    char json[64];
    int n;

    if(argc < 3)
    {
        rt_kprintf("usage: master_write <tag> <value>\n");
        return;
    }
    rt_snprintf(json, sizeof(json), "{\"%s\":%s}", argv[1], argv[2]);
    n = things_handle_push(json, (int)rt_strlen(json));
    rt_kprintf("things_handle_push(%s) = %d\n", json, n);
}
MSH_CMD_EXPORT(master_write, push a cloud write to a master point: master_write <tag> <value>);

#endif /* ENABLE_SELF_TEST */
