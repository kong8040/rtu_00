
#ifndef _EVENT_H_
#define _EVENT_H_

enum
{
    SERIAL_RECV_EVENT_0 = 1,
};

void send_event(int arg);
int recv_event(int arg, int timeout);
int init_event(int arg);
void delete_event(int arg);

#endif