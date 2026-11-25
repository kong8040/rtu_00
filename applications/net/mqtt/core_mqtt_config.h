/*
 * coreMQTT configuration for this project.
 * coreMQTT includes this file through core_mqtt_config_defaults.h.
 * Anything not defined here uses the default in core_mqtt_config_defaults.h.
 */

#ifndef CORE_MQTT_CONFIG_H_
#define CORE_MQTT_CONFIG_H_

#include <rtthread.h>

/* Logging. The message argument is wrapped in parentheses by coreMQTT, e.g.
 * LogError( ( "format", args ) ), so it is passed straight to rt_kprintf. */
#define MQTT_LOG_PRINT( message )      do { rt_kprintf message; rt_kprintf( "\n" ); } while( 0 )

#define LogError( message )            do { rt_kprintf( "[mqtt E] " ); MQTT_LOG_PRINT( message ); } while( 0 )
#define LogWarn( message )             do { rt_kprintf( "[mqtt W] " ); MQTT_LOG_PRINT( message ); } while( 0 )
#define LogInfo( message )
#define LogDebug( message )

/* Time to wait for a PINGRESP before reporting a keep-alive timeout. */
#define MQTT_PINGRESP_TIMEOUT_MS       ( 5000U )

/* Upper bound for one transport receive call inside MQTT_ProcessLoop.
 * Must match the socket receive timeout set in mqtt_transport.c. */
#define MQTT_RECV_POLLING_TIMEOUT_MS   ( 100U )

#endif /* CORE_MQTT_CONFIG_H_ */
