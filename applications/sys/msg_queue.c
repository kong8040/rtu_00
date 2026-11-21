
#include <stdio.h>

#include <rtthread.h>

#include "msg_queue.h"

#define MAX_MSG_QUEUE_NUM   5
#define MSG_SIZE    128
static rt_mq_t mq[MAX_MSG_QUEUE_NUM];

int recv_msg(int arg, uint8_t *data, uint16_t len)
{
    if(arg < 0 || arg >= MAX_MSG_QUEUE_NUM || mq[arg] == RT_NULL ||
        data == NULL || len > MSG_SIZE)
    {
        return -1;
    }

    int ret = rt_mq_recv(mq[arg], data, len, 0);
    if(ret < 0) return -1;
    else return ret;
}
void send_msg(int arg, uint8_t *data, uint16_t len)
{
    if(arg < 0 || arg >= MAX_MSG_QUEUE_NUM || mq[arg] == RT_NULL ||
        data == NULL || len > MSG_SIZE)
    {
        return;
    }

    rt_mq_send(mq[arg], data, len);
}
int init_msg_queue(int arg)
{
    if(arg < 0 || arg >= MAX_MSG_QUEUE_NUM) return -1;
    char str[20];
    snprintf(str, sizeof(str), "mq%d", arg);
    mq[arg] = rt_mq_create(str, MSG_SIZE, 4, RT_IPC_FLAG_FIFO);
    if(mq[arg] == RT_NULL) return -2;
    return 0;
}
void destory_msg_queue(int arg)
{
    if(arg < 0 || arg >= MAX_MSG_QUEUE_NUM || mq[arg] == RT_NULL) return;

    rt_mq_delete(mq[arg]);
    mq[arg] = RT_NULL;
}
