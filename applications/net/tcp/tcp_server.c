
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

#include <rtthread.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netdev.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "config/config.h"
#include "base/tcp_server.h"

//#define DEBUG_TCP_SERVER

typedef struct
{   
    uint16_t listen_port;
    int sock;
}arg_t;

int (*accept_tcp_server_callback)(int sock, uint16_t port);
void (*into_tcp_server_callback)(tcp_server_mng_t *mng);
void (*leave_tcp_server_callback)(tcp_server_mng_t *mng);
void (*tcp_server_recv_callback)(tcp_server_mng_t *mng);

void tcp_server_send(int sock, uint8_t *buf, uint16_t len)
{
    int ret = send(sock, buf, len, 0);
    if (ret < 0)
    {
        LOG(ERR, "send failed, errno:%d\n",errno);
    }
}
void tcp_server_task(void *arg)
{
    arg_t a = *(arg_t*)arg;

    tcp_server_mng_t mng;
    mng.tid = rt_thread_self();
    mng.listen_port = a.listen_port;
    mng.sock = a.sock;
	mng.send_buf = (uint8_t *)malloc(TCP_SERVER_BUF_SIZE);
	mng.recv_buf = (uint8_t *)malloc(TCP_SERVER_BUF_SIZE);
    int sock = mng.sock;

    into_tcp_server_callback(&mng);

    int no_delay = 1;
    if (setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(no_delay)) < 0)
    {
        LOG(ERR, "unable to set socket TCP_NODELAY\n");
    }

    int keep_alive = 1;
    int keep_idle = 60;
    int keep_interval = 3;
    int keep_count = 2;
    setsockopt(sock, SOL_SOCKET, SO_KEEPALIVE, &keep_alive, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPIDLE, &keep_idle, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPINTVL, &keep_interval, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPCNT, &keep_count, sizeof(int));
    
    while (1)
    {
        int len = recv(sock, mng.recv_buf, TCP_SERVER_BUF_SIZE, 0);
        if (len < 0)
        {
            if (errno == EINPROGRESS || errno == EAGAIN || errno == EWOULDBLOCK)
            {
                continue;;
            }
            else 
            {
                goto tcp_server_exit;
            }
        }
        else if(len == 0)
        {
            goto tcp_server_exit;
        }

#ifdef DEBUG_TCP_SERVER
        LOG(INFO, "socket recv:%d bytes\n", len);
#endif
        mng.recv_len = len;
        tcp_server_recv_callback(&mng);
        continue;

tcp_server_exit:
        {
			if(mng.send_buf != NULL)
			{
				free(mng.send_buf);
			}
			if(mng.recv_buf != NULL)
			{
				free(mng.recv_buf);
			}
            leave_tcp_server_callback(&mng);
            LOG(INFO, "socket:%d recving occur error, errno:%d\n", sock, errno);
            closesocket(sock);
			break;
        }
    }
}

void tcp_server_listen_task(void *arg)
{
    int port = *(int*)arg;
    if (port <= 0 || port > 65535)
    {
        LOG(ERR, "port illegal\n");
        return;
    }

	struct netdev *netdev = RT_NULL;
	
    int sockfd;
    struct sockaddr_in server_addr;

    int sock;
    struct sockaddr_in source_addr;
    socklen_t addr_len;
tcp_server_init:
    netdev = netdev_get_by_name("e0");
    if (netdev == RT_NULL)
    {
		LOG(ERR, "not finde netdev e0\n");
        return;
    }
	
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) 
    {
        LOG(ERR, "create socket failed, errno:%d\n", errno);
        delay_ms(5000);
        goto tcp_server_init;
    }
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = netdev->ip_addr.addr; //INADDR_ANY;
    server_addr.sin_port = htons(port);
    if (bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) 
    {
#ifdef DEBUG_TCP_SERVER
        LOG(ERR, "bind failed\n");
#endif
        closesocket(sockfd);
        delay_ms(5000);
        goto tcp_server_init;
    }
    if (listen(sockfd, 3) < 0) 
    {
#ifdef DEBUG_TCP_SERVER
        LOG(ERR, "listen failed\n");
#endif
        closesocket(sockfd);
        delay_ms(5000);
        goto tcp_server_init;
    }

    LOG(INFO, "port:%d\n", port);
    while (1)
    {
        addr_len = sizeof(source_addr);
        sock = accept(sockfd, (struct sockaddr *)&source_addr, &addr_len);
        if (sock < 0)
        {
            LOG(ERR, "accept errno:%d\n", errno);
            continue;
        }

        if(accept_tcp_server_callback(sockfd, port) < 0)
        {
            closesocket(sock);
            delay_ms(5000);
            LOG(ERR, "listen port:%d connection was exceeded\n", port);
            continue;
        }

        LOG(INFO, "accepted ip address:%s:%d\n",
             inet_ntoa(source_addr.sin_addr), ntohs(source_addr.sin_port));
        arg_t arg;
        arg.listen_port = port; 
        arg.sock = sock; 

        char str[20];
        sprintf(str, "tcp_server:%d", sock);
        rt_thread_t tid = rt_thread_create(str, tcp_server_task, (void*)&arg, 1024, 10, 10);
        if (tid != RT_NULL)
            rt_thread_startup(tid);
        delay_ms(50);
    }
}