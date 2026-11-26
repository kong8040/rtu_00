
#ifndef _TCP_SERVER_H_
#define _TCP_SERVER_H_

#include <stdint.h>

/*
 * 通用 TCP 服务：一个任务管理监听和所有连接，socket 都是非阻塞的，每 10ms 轮询一遍。
 * 绑定 INADDR_ANY，不依赖 e0 开机时的地址。监听失败（还没有网络等）会隔 2 秒重试。
 * 连接数达到上限时，新连接直接关闭。连接打开 TCP_NODELAY 和 keepalive，对端掉线由 keepalive 回收。
 * 不使用 select，所以不需要打开 DFS 和 POSIX 文件系统层。
 */

#define TCP_SERVER_MAX_CONN     3
/* 每个连接的接收缓冲，必须比协议最长的一帧大 */
#define TCP_SERVER_BUF_SIZE     512

typedef struct
{
    uint16_t port;

    /* 在接收缓冲开头找一个完整的帧。返回：大于 0 是这一帧的长度；0 是数据还不够；
     * 负数是帧非法，服务会关闭这个连接 */
    int (*frame_len)(const uint8_t *buf, uint16_t len);

    /* 处理一个完整的帧。返回应答的长度，0 表示不应答。rsp_size 是 TCP_SERVER_BUF_SIZE */
    int (*handle)(const uint8_t *req, uint16_t req_len, uint8_t *rsp, uint16_t rsp_size);
} tcp_server_cfg_t;

/* 启动服务任务。返回 0 成功，负数失败（参数不对、已经启动、创建任务失败）。只能启动一个服务 */
int tcp_server_start(const tcp_server_cfg_t *cfg);

#endif
