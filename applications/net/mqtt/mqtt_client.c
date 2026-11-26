
#include <string.h>

#include "core_mqtt_config.h"
#include "core_mqtt.h"
#include "mqtt_transport.h"
#include "sys/log.h"
#include "mqtt_client.h"

#define CONNECT_TIMEOUT_MS      5000
#define ACK_RECORDS             2

static NetworkContext_t net = { -1 };
static TransportInterface_t transport;
static MQTTFixedBuffer_t fixed_buf;
static MQTTContext_t mqtt;
static MQTTPubAckInfo_t out_records[ACK_RECORDS];
static MQTTPubAckInfo_t in_records[ACK_RECORDS];
static uint8_t buf[MQTT_CLIENT_BUF_SIZE];
static volatile int connected;
static mqtt_client_msg_cb_t msg_cb;

void mqtt_client_set_msg_cb(mqtt_client_msg_cb_t cb)
{
    msg_cb = cb;
}

static void on_event(MQTTContext_t *ctx, MQTTPacketInfo_t *pkt, MQTTDeserializedInfo_t *info)
{
    MQTTPublishInfo_t *p;

    (void)ctx;
    if((pkt->type & 0xF0U) == MQTT_PACKET_TYPE_PUBLISH && info->pPublishInfo != NULL)
    {
        p = info->pPublishInfo;
        if(msg_cb != NULL)
        {
            msg_cb(p->pTopicName, (int)p->topicNameLength, p->pPayload, (int)p->payloadLength);
        }
    }
}

int mqtt_client_connect(const mqtt_client_cfg_t *cfg)
{
    MQTTConnectInfo_t conn;
    MQTTStatus_t st;
    bool session_present = false;

    if(cfg == NULL || cfg->host == NULL || cfg->client_id == NULL)
    {
        return -1;
    }
    mqtt_client_disconnect();

    if(mqtt_transport_connect(&net, cfg->host, cfg->port, MQTT_RECV_POLLING_TIMEOUT_MS) != 0)
    {
        return -2;
    }

    transport.pNetworkContext = &net;
    transport.send = mqtt_transport_send;
    transport.recv = mqtt_transport_recv;
    transport.writev = NULL;
    fixed_buf.pBuffer = buf;
    fixed_buf.size = sizeof(buf);

    st = MQTT_Init(&mqtt, &transport, mqtt_transport_time_ms, on_event, &fixed_buf);
    if(st == MQTTSuccess)
    {
        st = MQTT_InitStatefulQoS(&mqtt, out_records, ACK_RECORDS, in_records, ACK_RECORDS);
    }
    if(st != MQTTSuccess)
    {
        LOG(ERR, "mqtt init failed: %s\n", MQTT_Status_strerror(st));
        mqtt_transport_disconnect(&net);
        return -3;
    }

    memset(&conn, 0, sizeof(conn));
    conn.cleanSession = cfg->clean_session ? true : false;
    conn.keepAliveSeconds = cfg->keepalive_s;
    conn.pClientIdentifier = cfg->client_id;
    conn.clientIdentifierLength = (uint16_t)strlen(cfg->client_id);
    if(cfg->user != NULL && cfg->user[0] != '\0')
    {
        conn.pUserName = cfg->user;
        conn.userNameLength = (uint16_t)strlen(cfg->user);
    }
    if(cfg->password != NULL && cfg->password[0] != '\0')
    {
        conn.pPassword = cfg->password;
        conn.passwordLength = (uint16_t)strlen(cfg->password);
    }

    st = MQTT_Connect(&mqtt, &conn, NULL, CONNECT_TIMEOUT_MS, &session_present);
    if(st != MQTTSuccess)
    {
        LOG(ERR, "mqtt connect failed: %s\n", MQTT_Status_strerror(st));
        mqtt_transport_disconnect(&net);
        return -4;
    }
    connected = 1;
    return 0;
}

int mqtt_client_subscribe(const char *topic)
{
    MQTTSubscribeInfo_t sub;
    MQTTStatus_t st;

    if(!connected || topic == NULL || topic[0] == '\0')
    {
        return -1;
    }
    memset(&sub, 0, sizeof(sub));
    sub.qos = MQTTQoS1;
    sub.pTopicFilter = topic;
    sub.topicFilterLength = (uint16_t)strlen(topic);
    st = MQTT_Subscribe(&mqtt, &sub, 1, MQTT_GetPacketId(&mqtt));
    if(st != MQTTSuccess)
    {
        LOG(ERR, "mqtt subscribe %s failed: %s\n", topic, MQTT_Status_strerror(st));
        return -2;
    }
    return 0;
}

int mqtt_client_publish(const char *topic, const char *payload, int len)
{
    MQTTPublishInfo_t pub;
    MQTTStatus_t st;

    if(!connected || topic == NULL || topic[0] == '\0' || payload == NULL || len <= 0)
    {
        return -1;
    }
    memset(&pub, 0, sizeof(pub));
    pub.qos = MQTTQoS0;
    pub.pTopicName = topic;
    pub.topicNameLength = (uint16_t)strlen(topic);
    pub.pPayload = payload;
    pub.payloadLength = (size_t)len;
    st = MQTT_Publish(&mqtt, &pub, 0);
    if(st != MQTTSuccess)
    {
        LOG(ERR, "mqtt publish failed: %s\n", MQTT_Status_strerror(st));
        /* 发送失败时连接状态不可信，按断开处理，由上层重连 */
        connected = 0;
        return -2;
    }
    return 0;
}

int mqtt_client_process(void)
{
    MQTTStatus_t st;

    if(!connected)
    {
        return -1;
    }
    st = MQTT_ProcessLoop(&mqtt);
    if(st != MQTTSuccess && st != MQTTNeedMoreBytes)
    {
        LOG(ERR, "mqtt process loop: %s\n", MQTT_Status_strerror(st));
        connected = 0;
        return -2;
    }
    return 0;
}

int mqtt_client_is_connected(void)
{
    return connected;
}

void mqtt_client_disconnect(void)
{
    if(connected)
    {
        MQTT_Disconnect(&mqtt);
    }
    connected = 0;
    mqtt_transport_disconnect(&net);
}
