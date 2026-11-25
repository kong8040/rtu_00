

#include <stdio.h>
#include <stdlib.h>

#include <rtthread.h>
#include <rtdevice.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/event.h"
#include "config/config.h"
#include "misc.h"
#include "serial_port.h"

//#define DEBUG_SERIAL_PORT
#define MAX_HW_SERIAL_NUM   3
rt_device_t serial_ob[MAX_HW_SERIAL_NUM];
serial_port_mng_t serial_port_mng[MAX_HW_SERIAL_NUM];

static int serial_port_10byte_time(uint32_t baud_rate)
{
    int polling_time;
    switch (baud_rate)
    {
    case 300:
        polling_time = 320;
        break;
    case 600:
        polling_time = 160;
        break;
    case 1200:
        polling_time = 80;
        break;
    case 1800:
        polling_time = 60;
        break;
    case 2400:
        polling_time = 40;
        break;
    case 4800:
        polling_time = 20;
        break;
    case 9600:
        polling_time = 10;
        break;
    case 19200:
        polling_time = 5;
        break;
    case 38400:
        polling_time = 3;
        break;
    case 57600:
        polling_time = 2;
        break;
    case 115200:
        polling_time = 1;
        break;
    case 230400:
        polling_time = 1;
        break;
    case 460800:
    case 921600:
        polling_time = 1;
        break;
    default:
        polling_time = 10;
        break;
    }
    return polling_time;
}
static rt_err_t rx_indicate(rt_device_t dev, rt_size_t size)
{
    uint8_t cnt;
    for(cnt = 0; cnt < MAX_HW_SERIAL_NUM; cnt++)
    {
        if(dev == serial_ob[cnt])
        {
            break;
        }
    }
    if(cnt == MAX_HW_SERIAL_NUM) return RT_ERROR;
    
	send_event(SERIAL_RECV_EVENT_0 + cnt);
    return RT_EOK;
}
int serial_port_recv(uint8_t cnt)
{
	uint16_t recv_len, len = 0;
	open_serial_port_led();
	do
	{
		recv_len = rt_device_read(serial_ob[cnt], 0, serial_port_mng[cnt].recv_buf + len, 2048);
		if(recv_len <= 0) break;
		if(cnt == option.serial_num)
			delay_ms(100);
		else
		{
			delay_ms(10 * serial_port_10byte_time(serial_port_cfg[cnt].baud_rate));
		}
		len += recv_len;
	}while(recv_len > 0);
	
	serial_port_mng[cnt].recv_len = len;
#ifdef DEBUG_SERIAL_PORT
	printf("serial:%d recv len : %d :", cnt, len);
	for (uint16_t i = 0; i < len; i++)
	{
		printf("%02x ", serial_port_mng[cnt].recv_buf[i]);
	}
	printf("\n");
#endif
	close_serial_port_led();
	return len;
}
int serial_port_send(uint8_t cnt, uint8_t *buf, uint16_t len)
{
    if (buf == NULL)
    {
        LOG(ERR, "input parameter is null\n");
        return -1;
    }
//    #ifdef DEBUG_SERIAL_PORT
//        for (uint16_t i = 0; i < len; i++)
//        {
//            printf("%02x ", buf[i]);
//        }
//        printf("\n");
//    #endif
    
    rt_device_write(serial_ob[cnt], 0, buf, (rt_size_t)len);
    return 0;
}
static int do_init_serial_port(uint8_t cnt)
{
    rt_uint32_t speed;
    rt_uint32_t data_bits;
    rt_uint32_t stop_bis;
    rt_uint32_t parity;

    if (cnt > MAX_HW_SERIAL_NUM)
    {
        LOG(ERR, "cnt:%d exceed the maximum:%d\n", cnt, MAX_HW_SERIAL_NUM);
        return -1;
    }

    char serial_name[32];
    if(cnt == option.serial_num)
        sprintf(serial_name, "uart5");
    else if(cnt == 0)
        sprintf(serial_name, "uart2");

    serial_ob[cnt] = rt_device_find(serial_name);
    if(! serial_ob[cnt])
    {
        LOG(ERR, "find %s failed\n", serial_name);
        return -1;
    }

    switch (serial_port_cfg[cnt].baud_rate)
    {
    case 2400:
        speed = BAUD_RATE_2400;
        break;
    case 4800:
        speed = BAUD_RATE_4800;
        break;
    case 9600:
        speed = BAUD_RATE_9600;
        break;
    case 19200:
        speed = BAUD_RATE_19200;
        break;
    case 38400:
        speed = BAUD_RATE_38400;
        break;
    case 57600:
        speed = BAUD_RATE_57600;
        break;
    case 115200:
        speed = BAUD_RATE_115200;
        break;
    case 230400:
        speed = BAUD_RATE_230400;
        break;
    case 460800:
        speed = BAUD_RATE_460800;
        break;
    case 921600:
        speed = BAUD_RATE_921600;
        break;
    default:
        speed = BAUD_RATE_9600;
        break;
    }
    switch (serial_port_cfg[cnt].data_bits)
    {
    case 5:
        data_bits = DATA_BITS_5;
        break;
    case 6:
        data_bits = DATA_BITS_6;
        break;
    case 7:
        data_bits = DATA_BITS_7;
        break;
    case 8:
        data_bits = DATA_BITS_8;
        break;
    case 9:
        data_bits = DATA_BITS_9;
        break;
    default:
        data_bits = DATA_BITS_8;
        break;
    }
    switch (serial_port_cfg[cnt].stop_bits)
    {
    case 1:
        stop_bis = STOP_BITS_1;
        break;
    case 2:
        stop_bis = STOP_BITS_2;
        break;
    default:
        stop_bis = STOP_BITS_1;
        break;
    }
    switch (serial_port_cfg[cnt].parity)
    {
    case NONE_VERIFY:
        parity = PARITY_NONE;
        break;
    case ODD:
        parity = PARITY_ODD;
        break;
    case EVEN:
        parity = PARITY_EVEN;
        break;
    default:
        parity = PARITY_NONE;
        break;
    }
    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
    config.baud_rate = speed;
    config.data_bits = data_bits;
    config.stop_bits = stop_bis;
	if(cnt == option.serial_num)
		config.rx_bufsz = 2096;
	else 
		config.rx_bufsz = 512;
	config.tx_bufsz = 64;
    config.parity = parity;
    rt_device_control(serial_ob[cnt], RT_DEVICE_CTRL_CONFIG, &config);
	rt_device_open(serial_ob[cnt], RT_DEVICE_FLAG_RX_NON_BLOCKING | RT_DEVICE_FLAG_TX_BLOCKING);
	rt_device_set_rx_indicate(serial_ob[cnt], rx_indicate);

    return 0;
}
void init_serial_port()
{
    for(int i = 0; i <= option.serial_num; i++)
    {
        if(i == option.serial_num)
        {
            //config tool serial port
            serial_port_cfg[i].baud_rate = 230400;
            serial_port_cfg[i].data_bits = 8;
            serial_port_cfg[i].stop_bits = 1;
            serial_port_cfg[i].parity = NONE_VERIFY;
            serial_port_mng[i].recv_buf = malloc(2096);
        }
        else
        {
			serial_port_mng[i].send_buf = malloc(256);
            serial_port_mng[i].recv_buf = malloc(256);      
        }
        do_init_serial_port(i);
    }
}
void deinit_serial_port()
{
    for(int i = 0; i <= option.serial_num; i++)
    {
        if(serial_ob[i] != RT_NULL)
            rt_device_close(serial_ob[i]);
        if(serial_port_mng[i].recv_buf != NULL)
        {
            free(serial_port_mng[i].recv_buf);
        }
        if(serial_port_mng[i].send_buf != NULL)
        {
            free(serial_port_mng[i].send_buf);
        }
    }
}