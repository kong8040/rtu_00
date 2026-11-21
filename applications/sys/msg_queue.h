
#ifndef _MSG_QUEUE_H_
#define _MSG_QUEUE_H_

#include <stdint.h>

int recv_msg(int arg, uint8_t *data, uint16_t len);
void send_msg(int arg, uint8_t *data, uint16_t len);
int init_msg_queue(int arg);
void destory_msg_queue(int arg);

#endif