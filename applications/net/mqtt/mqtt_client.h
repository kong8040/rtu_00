
#ifndef _MQTT_CLIENT_H_
#define _MQTT_CLIENT_H_

#include <stdint.h>

/*
 * MQTT 客户端：基于 coreMQTT 和 mqtt_transport，同时只有一个连接。
 * 只由一个任务调用，缓冲是静态的。不依赖配置模块，参数都由调用者传入。
 * 本文件和实现用到 coreMQTT、socket，网络相关的调用都收在 net 目录里。
 */
#define MQTT_CLIENT_BUF_SIZE    1536    /* 收发共用缓冲，一包最大约这么长 */

typedef struct
{
    const char *host;
    uint16_t port;
    const char *client_id;
    const char *user;           /* 为空串或 NULL 时不填 */
    const char *password;       /* 为空串或 NULL 时不填 */
    int clean_session;
    uint16_t keepalive_s;
} mqtt_client_cfg_t;

/* 收到订阅主题的消息时的回调，payload 不带结束符 */
typedef void (*mqtt_client_msg_cb_t)(const char *topic, int topic_len, const void *payload, int payload_len);

/* 设置收到消息的回调，连接前调用 */
void mqtt_client_set_msg_cb(mqtt_client_msg_cb_t cb);

/* 解析域名、连接服务器并完成 MQTT 连接。返回 0 成功，负数失败（失败时没有残留连接） */
int mqtt_client_connect(const mqtt_client_cfg_t *cfg);

/* 订阅一个主题，QoS1。返回 0 成功，负数失败 */
int mqtt_client_subscribe(const char *topic);

/* 发布，QoS0。返回 0 成功，负数失败（连接可能已断，需要看 mqtt_client_is_connected） */
int mqtt_client_publish(const char *topic, const char *payload, int len);

/* 处理收包和心跳，最多约 100ms 返回。返回 0 正常，负数表示连接已断 */
int mqtt_client_process(void);

/* 当前是否处于已连接状态 */
int mqtt_client_is_connected(void);

/* 发 DISCONNECT 并关闭 socket，可重复调用 */
void mqtt_client_disconnect(void);

#endif
