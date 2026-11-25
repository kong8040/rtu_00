
#ifndef _SERIAL_PORT_H_
#define _SERIAL_PORT_H_

#include <stdint.h>

#pragma pack(push, 4)

typedef struct
{
	int fd;
	uint8_t *send_buf;
	uint8_t *recv_buf;
	uint16_t send_len;
	uint16_t recv_len;
}serial_port_mng_t;
extern serial_port_mng_t serial_port_mng[];

int serial_port_recv(uint8_t cnt);
int serial_port_send(uint8_t cnt, uint8_t *buf, uint16_t len);
void init_serial_port();
void deinit_serial_port();

#pragma pack(pop)

#endif