#ifndef _MQTT_TRANSPORT_H_
#define _MQTT_TRANSPORT_H_

#include <stdint.h>
#include <stddef.h>
#include "transport_interface.h"

/* coreMQTT leaves NetworkContext_t incomplete, the transport defines it. */
struct NetworkContext
{
    int sock;
};

/* Resolve host, open a TCP socket through SAL (works for Ethernet and the AT 4G netdev)
 * and connect. Socket send/receive timeouts are set to recv_timeout_ms.
 * Returns 0 on success, negative on failure. */
int mqtt_transport_connect(NetworkContext_t *ctx, const char *host, uint16_t port, uint32_t recv_timeout_ms);
void mqtt_transport_disconnect(NetworkContext_t *ctx);

/* coreMQTT transport callbacks: 0 means "nothing transferred yet, retry",
 * negative means the connection is broken. */
int32_t mqtt_transport_recv(NetworkContext_t *ctx, void *buf, size_t len);
int32_t mqtt_transport_send(NetworkContext_t *ctx, const void *buf, size_t len);

/* Millisecond tick for coreMQTT. */
uint32_t mqtt_transport_time_ms(void);

#endif
