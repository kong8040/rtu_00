
#include <stdint.h>
#include <string.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "sys/sys_tick.h"
#include "config/config.h"
#include "base/soft_wdg.h"
#include "net/mqtt/mqtt_client.h"
#include "iot_cloud/things_cloud.h"
#include "mqtt_bll.h"

#define MQTT_TASK_STACK         4096
#define MQTT_TASK_PRIORITY      10
#define MQTT_KEEPALIVE_S        60
#define MQTT_PUB_BUF_SIZE       2048   /* 加了主站点位，原来 1024 放不下 */
#define RETRY_MIN_MS            2000
#define RETRY_MAX_MS            30000
#define CONNECT_ALLOW_MS        45000   /* 经 4G 建连（域名解析、socket、connect、订阅）可能阻塞近 20 秒，给足余量 */
#define WAIT_STEP_MS            200     /* 等待、轮询的最小间隔，每一步都上报软件看门狗 */
#define CHANGE_POLL_MS          200     /* 变化上传时读一次状态的间隔 */

/* 缓冲是静态的，只有这一个任务使用 */
static char pub_buf[MQTT_PUB_BUF_SIZE];
static things_state_t last_sent;
static things_state_t now_state;
/* 软件看门狗的 id，任务建好后才注册，注册前上报会被忽略 */
static volatile int wdg_id = -1;

/* 等 ms 毫秒，期间每一步都上报软件看门狗 */
static void wait_ms(uint32_t ms)
{
    uint32_t start = sys_tick_ms();

    while((uint32_t)(sys_tick_ms() - start) < ms)
    {
        soft_wdg_report(wdg_id);
        delay_ms(WAIT_STEP_MS);
    }
}

/* 订阅到的消息：在 mqtt 任务里处理，里面会写 DO */
static void on_message(const char *topic, int topic_len, const void *payload, int payload_len)
{
    int n;

    (void)topic;
    (void)topic_len;
    n = things_handle_push((const char *)payload, payload_len);
    if(n < 0)
    {
        LOG(ERR, "cloud push handle failed (%d)\n", n);
    }
}

/* 读一次当前状态并整包发布。成功后记下已发的状态，变化上传用它比较 */
static int publish_state(void)
{
    int len;

    things_state_read(&now_state);
    len = things_pack_state(&now_state, pub_buf, sizeof(pub_buf));
    if(len < 0)
    {
        /* 没有通道或者放不下，已经记过日志；不是连接问题，不断开 */
        return len;
    }
    if(mqtt_client_publish(mqtt_cfg.publish_topic, pub_buf, len) != 0)
    {
        return -10;
    }
    last_sent = now_state;
    return 0;
}

/* 连接并订阅，成功返回 0 */
static int connect_and_subscribe(void)
{
    mqtt_client_cfg_t c;

    c.host = mqtt_cfg.server;
    c.port = (uint16_t)mqtt_cfg.port;
    c.client_id = mqtt_cfg.client_id;
    c.user = mqtt_cfg.user;
    c.password = mqtt_cfg.password;
    c.clean_session = mqtt_cfg.clean_session;
    c.keepalive_s = MQTT_KEEPALIVE_S;

    if(mqtt_client_connect(&c) != 0)
    {
        return -1;
    }
    if(mqtt_cfg.subscribe_topic[0] != '\0' && mqtt_client_subscribe(mqtt_cfg.subscribe_topic) != 0)
    {
        mqtt_client_disconnect();
        return -2;
    }
    return 0;
}

/* 已连接时的主循环，连接断开时返回 */
static void run_connected(void)
{
    uint32_t last_pub = sys_tick_ms();
    uint32_t last_poll = last_pub;
    uint32_t cycle_ms = (uint32_t)mqtt_cfg.upload_cycle * 1000U;
    uint32_t now;

    /* 连上先发一包，两种上传模式都一样 */
    if(publish_state() == -10)
    {
        return;
    }
    while(mqtt_client_is_connected())
    {
        soft_wdg_report(wdg_id);
        /* 收包和心跳，最多约 100ms */
        if(mqtt_client_process() != 0)
        {
            return;
        }
        now = sys_tick_ms();
        if(mqtt_cfg.upload_mode == CYCLE_UPLOAD)
        {
            if((uint32_t)(now - last_pub) >= cycle_ms)
            {
                last_pub = now;
                if(publish_state() == -10)
                {
                    return;
                }
            }
        }
        else if((uint32_t)(now - last_poll) >= CHANGE_POLL_MS)
        {
            last_poll = now;
            things_state_read(&now_state);
            if(things_state_differs(&now_state, &last_sent))
            {
                if(publish_state() == -10)
                {
                    return;
                }
            }
        }
    }
}

static void mqtt_task(void *arg)
{
    uint32_t retry_ms = RETRY_MIN_MS;

    (void)arg;
    mqtt_client_set_msg_cb(on_message);
    while(1)
    {
        soft_wdg_report(wdg_id);
        soft_wdg_allow(wdg_id, CONNECT_ALLOW_MS);
        if(connect_and_subscribe() == 0)
        {
            LOG(INFO, "mqtt connected to %s:%d\n", mqtt_cfg.server, mqtt_cfg.port);
            retry_ms = RETRY_MIN_MS;
            run_connected();
            LOG(INFO, "mqtt disconnected, reconnect\n");
            mqtt_client_disconnect();
        }
        else
        {
            LOG(ERR, "mqtt connect failed, retry in %d ms\n", (int)retry_ms);
        }
        wait_ms(retry_ms);
        retry_ms *= 2;
        if(retry_ms > RETRY_MAX_MS)
        {
            retry_ms = RETRY_MAX_MS;
        }
    }
}

int init_mqtt_bll(void)
{
    int ret;

    if(!mqtt_cfg.enable)
    {
        return 0;
    }
    if(mqtt_cfg.server[0] == '\0' || mqtt_cfg.client_id[0] == '\0' || mqtt_cfg.publish_topic[0] == '\0')
    {
        LOG(ERR, "mqtt server, client id or publish topic is empty, not started\n");
        return -1;
    }
    ret = task_create("mqtt", mqtt_task, NULL, MQTT_TASK_STACK, MQTT_TASK_PRIORITY);
    if(ret == 0)
    {
        wdg_id = soft_wdg_register("mqtt");
        if(wdg_id < 0)
        {
            LOG(ERR, "mqtt task register soft wdg failed\n");
        }
    }
    return ret;
}
