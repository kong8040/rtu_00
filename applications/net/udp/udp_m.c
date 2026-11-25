
#include <stdio.h>
#include <errno.h>

#include <rtthread.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netdev.h>

#include "sys/log.h"
#include "config/config.h"
#include "base/udp_m.h"

//#define DEBUG_UDP

void (*udp_recv_callback)(udp_mng_t *udp_mng);
void udp_receive_task(void *arg)
{
    udp_mng_t udp_mng = *(udp_mng_t*)arg;

    while (1)
    {
        struct sockaddr addr;
        socklen_t socklen = sizeof(addr);
        int len = recvfrom(udp_mng.sock, udp_mng.recv_buf, 2096, 0, &addr, &socklen);
        if (len < 0)
        {
            continue;
        }
        struct sockaddr_in *s = (struct sockaddr_in *)&addr;
        strcpy(udp_mng.dest_ip, inet_ntoa(s->sin_addr));
        udp_mng.dest_port = ntohs(s->sin_port);
        udp_mng.recv_len = len;

        if (getsockname(udp_mng.sock, &addr, &socklen) < 0) 
        {
            LOG(ERR, "getsockname failed\n");
        }
        s = (struct sockaddr_in *)&addr;
        udp_mng.listen_port = ntohs(s->sin_port);

#ifdef DEBUG_UDP
        LOG(INFO, "udp from %s:%d, recv:%d bytes\n", 
            udp_mng.dest_ip, udp_mng.dest_port, len);
#endif
        
        udp_recv_callback(&udp_mng);
    }
}
void udp_send_fun(udp_mng_t *udp_mng)
{
    struct sockaddr_in dest_addr;
    dest_addr.sin_addr.s_addr = inet_addr(udp_mng->dest_ip);
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(udp_mng->dest_port);
    int ret = sendto(udp_mng->sock, udp_mng->send_buf, udp_mng->send_len, 0, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
    if (ret < 0)
    {
        LOG(ERR, "socket send failed, errno:%d\n", errno);
    }
#ifdef DEBUG_UDP
	LOG(INFO, "udp send : %d bytes\n", udp_mng->send_len);
#endif
}
int init_udp(uint16_t port)
{
	struct netdev *netdev = RT_NULL;
    netdev = netdev_get_by_name("e0");
    if (netdev == RT_NULL)
    {
		LOG(ERR, "not finde netdev e0\n");
        return -1;
    }
	
    struct sockaddr_in host_addr;
	memset(&host_addr, 0, sizeof(host_addr));
    host_addr.sin_addr.s_addr = netdev->ip_addr.addr; //INADDR_ANY;
    host_addr.sin_family = AF_INET;
    host_addr.sin_port = htons(port);

    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (sock < 0)
    {
        LOG(ERR, "init failed:errno %d\n",errno);
        return -1;
    }
    int optval = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &optval, sizeof(optval));
    int ret = bind(sock, (struct sockaddr *)&host_addr, sizeof(host_addr));
    if (ret < 0)
    {
        LOG(ERR, "unable to bind errno:%d\n", errno);
        closesocket(sock);
        return -1;
    }

    return sock;
}