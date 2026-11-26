
#include <string.h>
#include <rtthread.h>

#include "sys/delay_m.h"
#include "sys/mutex.h"
#include "config/config.h"
#include "common/common.h"
#include "base/io.h"
#include "protocol/modbus/mb_slave.h"
#include "mb_slave_bll.h"

static rt_thread_t mb_slave_bll_tid;

void mb_slave_bll_task(void *arg)
{
    int ret, cnt = 0;
	int value;
    float fvalue;
    int temp;
	bool last_do_status[MAX_DO_NUM];
	while(1)
    {
        take_mutex(MB_DATA_MUTEX);

		for(int i = 0; i < option.di_num; i++)
		{
			ret = read_digital(DI_TYPE, i);
			if(ret >= 0)
				mb_memory.discrete_inputs[i] = ret;
		}
		for(int i = 0; i < option.do_num; i++)
		{
			if(cnt != 0)
			{
				if(mb_memory.coils[i] != last_do_status[i])
				{
					write_digital(i, mb_memory.coils[i]);
				}
			}
		
			ret = read_digital(DO_TYPE, i);
			if(ret >= 0)
			{
				mb_memory.coils[i] = ret;
				last_do_status[i] = ret;
			}
		}
		for(int i = 0; i < option.ai_num; i++)
		{
		    ret = read_analog(i, &fvalue);
			if(ret >= 0)
			{
				temp = (int)(fvalue * 1000);
				mb_memory.input_registers[i * 2] = (uint8_t)(temp >> 8);
				mb_memory.input_registers[i * 2 + 1] = (uint8_t)(temp);
			}
		}
		for(int i = 0; i < option.di_num; i++)
		{
			ret = read_pulse(i, &value);
			if(ret >= 0)
			{
				mb_memory.input_registers[(0x30 + i) * 2] = (uint8_t)(value >> 8);
				mb_memory.input_registers[(0x30 + i) * 2 + 1] = (uint8_t)(value);
			}
		}
        if(cnt++ > 10000) 
            cnt = 1;
        release_mutex(MB_DATA_MUTEX);

        delay_ms(200);
    }
}
void init_mb_slave_bll()
{
    mb_table_t table;
	table.start_coils_addr = 0x00;
    table.coils_num = 32;
    table.start_discrete_inputs_addr = 0x00;
    table.discrete_inputs_num = 32;
    table.start_input_registers_addr = 0x00;
    table.input_registers_num = 80;
    init_mb_table(&table);
    init_modbus_slave();
    mb_slave_bll_tid = rt_thread_create("mb_sla", 
        mb_slave_bll_task, NULL, 1024, 10, 10);
    if (mb_slave_bll_tid != RT_NULL)
        rt_thread_startup(mb_slave_bll_tid);
    delay_ms(50);
}
void deinit_mb_slave_bll()
{
    destory_modbus_slave();
    if(mb_slave_bll_tid != RT_NULL)
    {
        rt_thread_delete(mb_slave_bll_tid);
    }
}