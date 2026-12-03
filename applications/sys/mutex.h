
#ifndef _MUTEX_H_
#define _MUTEX_H_

enum
{
    DATA_POOL_MUTEX = 0,
    MB_DATA_MUTEX = 1,
    NET_EGRESS_MUTEX = 2,
    MB_SERIAL_DATA_MUTEX = 3,
};

void release_mutex(int arg);
int take_mutex(int arg);
int init_mutex(int arg);
void destory_mutex(int arg);

#endif