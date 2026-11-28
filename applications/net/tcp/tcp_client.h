
#ifndef _TCP_CLIENT_H_
#define _TCP_CLIENT_H_

#include <stdint.h>

/*
 * 通用 TCP 客户端：同时只有一个连接，只由一个任务调用，缓冲由调用者提供。
 * socket 用 SO_RCVTIMEO、SO_SNDTIMEO 做超时，不使用非阻塞（板上 ioctlsocket 返回 ENOSYS）。
 * 连接失败只返回错误，不重试，重连的退避由上层任务负责。
 * 本文件用到 socket，网络相关的调用都收在 net 目录里。
 */

/* 连接 ip:port（点分十进制），connect 最多等 timeout_ms。返回 0 成功，负数失败 */
int tcp_client_connect(const char *ip, uint16_t port, uint32_t timeout_ms);

/* 关闭连接，可重复调用 */
void tcp_client_close(void);

/* 当前是否已连接 */
int tcp_client_is_connected(void);

/* 发送全部数据。返回 0 成功，负数失败（连接已被关闭） */
int tcp_client_send(const uint8_t *buf, uint16_t len);

/* 丢弃接收缓冲里已有的数据，发请求前调用，避免把上一次超时后迟到的应答当成这一次的 */
void tcp_client_flush(void);

/*
 * 收一个完整的帧，最多等 timeout_ms。frame_len 的约定同 tcp_server：
 * 返回大于 0 是这一帧的长度，0 是数据还不够，负数是帧非法。
 * 返回：大于 0 是帧长（帧在 buf 开头）；0 超时没有收到完整帧；
 *       -1 连接已断开（对端关闭或出错，连接已关闭）；-2 帧非法（连接已关闭）；-3 参数错误
 */
int tcp_client_recv_frame(uint8_t *buf, uint16_t size, uint32_t timeout_ms,
                          int (*frame_len)(const uint8_t *buf, uint16_t len));

#endif
