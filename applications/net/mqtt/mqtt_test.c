/*
 * Minimal coreMQTT test.
 *
 *   mqtt_test [host] [port]
 *
 * Connects with a random client id, subscribes to rtu/test/<id>, publishes one
 * message to the same topic, runs the process loop for 10 seconds so the message
 * comes back through the subscription, then disconnects.
 * Default broker: broker.emqx.io:1883 (public, no auth, MQTT 3.1.1).
 */

#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST
#include <stdlib.h>
#include <string.h>
#include "core_mqtt_config.h"
#include "core_mqtt.h"
#include "mqtt_transport.h"

#define MQTT_TEST_DEFAULT_HOST   "broker.emqx.io"
#define MQTT_TEST_DEFAULT_PORT   1883
#define MQTT_TEST_BUF_SIZE       1024
#define MQTT_TEST_KEEPALIVE_S    60
#define MQTT_TEST_RUN_MS         10000

static void mqtt_test_event(MQTTContext_t *ctx, MQTTPacketInfo_t *pkt, MQTTDeserializedInfo_t *info)
{
    (void)ctx;

    if ((pkt->type & 0xF0U) == MQTT_PACKET_TYPE_PUBLISH)
    {
        MQTTPublishInfo_t *p = info->pPublishInfo;
        rt_kprintf("mqtt: received topic %.*s: %.*s\n",
                   (int)p->topicNameLength, p->pTopicName,
                   (int)p->payloadLength, (const char *)p->pPayload);
    }
    else if (pkt->type == MQTT_PACKET_TYPE_SUBACK)
    {
        rt_kprintf("mqtt: suback\n");
    }
    else if (pkt->type == MQTT_PACKET_TYPE_PUBACK)
    {
        rt_kprintf("mqtt: puback id %u\n", (unsigned int)info->packetIdentifier);
    }
}

static void mqtt_test(int argc, char **argv)
{
    const char *host = (argc > 1) ? argv[1] : MQTT_TEST_DEFAULT_HOST;
    uint16_t port = (argc > 2) ? (uint16_t)atoi(argv[2]) : MQTT_TEST_DEFAULT_PORT;

    NetworkContext_t net = { -1 };
    TransportInterface_t transport;
    MQTTFixedBuffer_t fixed_buf;
    MQTTContext_t mqtt;
    MQTTConnectInfo_t conn;
    MQTTSubscribeInfo_t sub;
    MQTTPublishInfo_t pub;
    MQTTPubAckInfo_t out_records[2];
    MQTTPubAckInfo_t in_records[2];
    MQTTStatus_t st;
    uint8_t *buf;
    bool session_present = false;
    char client_id[24];
    char topic[40];
    const char *payload = "hello from rtu";
    rt_tick_t start;

    buf = rt_malloc(MQTT_TEST_BUF_SIZE);
    if (buf == RT_NULL)
    {
        rt_kprintf("mqtt: no memory\n");
        return;
    }

    rt_snprintf(client_id, sizeof(client_id), "rtu-%08x", (unsigned int)rt_tick_get());
    rt_snprintf(topic, sizeof(topic), "rtu/test/%s", client_id);

    rt_kprintf("mqtt: connecting %s:%u as %s\n", host, (unsigned int)port, client_id);
    if (mqtt_transport_connect(&net, host, port, MQTT_RECV_POLLING_TIMEOUT_MS) != 0)
        goto out;

    transport.pNetworkContext = &net;
    transport.send = mqtt_transport_send;
    transport.recv = mqtt_transport_recv;
    transport.writev = RT_NULL;
    fixed_buf.pBuffer = buf;
    fixed_buf.size = MQTT_TEST_BUF_SIZE;

    st = MQTT_Init(&mqtt, &transport, mqtt_transport_time_ms, mqtt_test_event, &fixed_buf);
    if (st == MQTTSuccess)
        st = MQTT_InitStatefulQoS(&mqtt, out_records, 2, in_records, 2);
    if (st != MQTTSuccess)
    {
        rt_kprintf("mqtt: init failed %s\n", MQTT_Status_strerror(st));
        goto close;
    }

    memset(&conn, 0, sizeof(conn));
    conn.cleanSession = true;
    conn.keepAliveSeconds = MQTT_TEST_KEEPALIVE_S;
    conn.pClientIdentifier = client_id;
    conn.clientIdentifierLength = (uint16_t)strlen(client_id);

    st = MQTT_Connect(&mqtt, &conn, RT_NULL, 5000, &session_present);
    if (st != MQTTSuccess)
    {
        rt_kprintf("mqtt: connect failed %s\n", MQTT_Status_strerror(st));
        goto close;
    }
    rt_kprintf("mqtt: connected\n");

    memset(&sub, 0, sizeof(sub));
    sub.qos = MQTTQoS1;
    sub.pTopicFilter = topic;
    sub.topicFilterLength = (uint16_t)strlen(topic);
    st = MQTT_Subscribe(&mqtt, &sub, 1, MQTT_GetPacketId(&mqtt));
    rt_kprintf("mqtt: subscribe %s -> %s\n", topic, MQTT_Status_strerror(st));

    memset(&pub, 0, sizeof(pub));
    pub.qos = MQTTQoS1;
    pub.pTopicName = topic;
    pub.topicNameLength = (uint16_t)strlen(topic);
    pub.pPayload = payload;
    pub.payloadLength = strlen(payload);
    st = MQTT_Publish(&mqtt, &pub, MQTT_GetPacketId(&mqtt));
    rt_kprintf("mqtt: publish -> %s\n", MQTT_Status_strerror(st));

    start = rt_tick_get();
    while (rt_tick_get() - start < rt_tick_from_millisecond(MQTT_TEST_RUN_MS))
    {
        st = MQTT_ProcessLoop(&mqtt);
        if (st != MQTTSuccess && st != MQTTNeedMoreBytes)
        {
            rt_kprintf("mqtt: process loop %s\n", MQTT_Status_strerror(st));
            break;
        }
    }

    MQTT_Disconnect(&mqtt);
    rt_kprintf("mqtt: disconnected\n");

close:
    mqtt_transport_disconnect(&net);
out:
    rt_free(buf);
}
MSH_CMD_EXPORT(mqtt_test, coreMQTT test: mqtt_test [host] [port]);

#endif /* ENABLE_SELF_TEST */
