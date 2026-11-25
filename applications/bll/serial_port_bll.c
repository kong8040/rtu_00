
#include <stdint.h>
#include <stdlib.h>

#include <rtthread.h>

#include "sys/log.h"
#include "sys/event.h"
#include "sys/delay_m.h"
#include "config/config_tool.h"
#include "base/serial_port.h"
#include "protocol/protocol_poll.h"
#include "protocol/modbus/mb_slave.h"
#include "serial_port_bll.h"

//#define DEBUG_SERIAL_PORT_BLL

static rt_thread_t serial_port_bll_tid;
static rt_thread_t serial_protocol_tid[MAX_SERIAL_PORT_NUM];

int wait_serial_port_recv(uint8_t cnt, uint16_t timeout)
{
    if( recv_event(SERIAL_RECV_EVENT_0 + cnt, timeout) < 0)
		return -1;
	
    int len = serial_port_recv(cnt);
	if(len <= 0) 
		return -2;
	
	return len;
}
void serial_port_bll_task(void *arg)
{
	int ret = 0;
    serial_port_mng_t *mng = serial_port_mng;

	while(1)
	{
		for(int cnt = 0; cnt <= option.serial_num; cnt++)
		{
			if(cnt == option.serial_num)
			{
				if(recv_event(SERIAL_RECV_EVENT_0 + cnt, 10) < 0)
					continue;
				if(serial_port_recv(cnt) <= 0)
					continue;
				
				if(mng[cnt].recv_buf[0] == '#' && mng[cnt].recv_buf[mng[cnt].recv_len - 1] == '*')
				{
					mng[cnt].send_buf = (uint8_t *)malloc(2096);
					int send_len = handle_config_tool(mng[cnt].recv_buf, mng[cnt].recv_len, mng[cnt].send_buf);
					if(send_len <= 0)
					{
						free(mng[cnt].send_buf);
						continue;
					}
					serial_port_send(cnt, mng[cnt].send_buf, send_len);
					free(mng[cnt].send_buf);
					
					if(mng[cnt].recv_buf[CMD] == RESTART ||
						mng[cnt].recv_buf[CMD] == RESTORE_DEFAULT)
					{
						delay_ms(100);
						rt_hw_cpu_reset();
					}
				}
				else
				{
					ret = handle_mb_rtu_request(mng[cnt].recv_buf, mng[cnt].recv_len, 
					mng[cnt].send_buf, &mng[cnt].send_len);
					if(ret < 0) 
					{
						#ifdef DEBUG_SERIAL_PORT_BLL
							LOG(ERR, "handle mb rtu errno:%d\n", ret);
						#endif
						continue;
					}
					serial_port_send(cnt, mng[cnt].send_buf, mng[cnt].send_len);
				}
			}
			else
			{
				if(mb_serial_cfg[cnt].mode == SLAVE_MODE)
				{
					if( recv_event(SERIAL_RECV_EVENT_0 + cnt, 10) < 0 )
						continue;
					if(serial_port_recv(cnt) <= 0)
						continue;
					
					ret = handle_mb_rtu_request(mng[cnt].recv_buf, mng[cnt].recv_len, 
						mng[cnt].send_buf, &mng[cnt].send_len);
					if(ret < 0) 
					{
						#ifdef DEBUG_SERIAL_PORT_BLL
							LOG(ERR, "handle mb rtu errno:%d\n", ret);
						#endif
						continue;
					}
					serial_port_send(cnt, mng[cnt].send_buf, mng[cnt].send_len);
				}
			}
		}
	}
}

void init_serial_port_bll()
{
    for(int cnt = 0; cnt <= option.serial_num; cnt++)
    {
		init_event(SERIAL_RECV_EVENT_0 + cnt);
        if(mb_serial_cfg[cnt].mode == MASTER_MODE)
        {
            serial_protocol_tid[cnt] = rt_thread_create("seri_pro", 
                protocol_poll, (void*)&cnt, 2 * 1024, 10, 10);
            if (serial_protocol_tid[cnt] != RT_NULL)
                rt_thread_startup(serial_protocol_tid[cnt]);
            delay_ms(50);
        }
    }
	
	serial_port_bll_tid = rt_thread_create("ser_bll", 
		serial_port_bll_task, RT_NULL, 1024, 10, 10);
	if (serial_port_bll_tid != RT_NULL)
		rt_thread_startup(serial_port_bll_tid);
	delay_ms(50);
}
void deinit_serial_port_bll()
{
    for(uint8_t cnt = 0; cnt <= option.serial_num; cnt++)
    {
		delete_event(SERIAL_RECV_EVENT_0 + cnt);
        if(mb_serial_cfg[cnt].mode == MASTER_MODE)
        {
			if(serial_protocol_tid[cnt] != RT_NULL)
           		rt_thread_delete(serial_protocol_tid[cnt]); 
        }
    }
	if(serial_port_bll_tid != RT_NULL)
		rt_thread_delete(serial_port_bll_tid); 
}