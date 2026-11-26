
#include <stdlib.h>

#include "config/config.h"
#include "common/crc.h"
#include "sys/log.h"
#include "sys/mutex.h"
#include "mb_slave.h"
#include "mb.h"

#define DEBUG_MB_SLAVE

mb_table_t mb_table;
mb_memory_t mb_memory;

int mb_data(uint8_t func, uint16_t addr, uint16_t quantity, uint8_t *data)
{
    take_mutex(MB_DATA_MUTEX);
    bool bool_value;
    uint16_t index = 0;
    int len = 0;
    switch (func)
    {
    case MB_READ_COILS:
        for(int i = 0; i < quantity; i++)
        {
            bool_value = mb_memory.coils[(addr - mb_table.start_coils_addr) + i];
            index = i / 8;
            data[index] |= (bool_value << (i % 8));
        }
        len = (quantity + 7) / 8;
        break;
    case MB_READ_DISCRETE_INPUTS:
        for(int i = 0; i < quantity; i++)
        {
            bool_value = mb_memory.discrete_inputs[(addr - mb_table.start_input_registers_addr) + i];
            index = i / 8;
            data[index] |= (bool_value << (i % 8));
        }
        len = (quantity + 7) / 8;
        break;
    case MB_READ_HOLDING_REGISTERS:
        memcpy(data, &mb_memory.holding_registers[addr * 2 - mb_table.start_holding_registers_addr], quantity * 2);
        len = quantity * 2;
        break;
    case MB_READ_INPUT_REGISTERS:
        memcpy(data, &mb_memory.input_registers[addr * 2 - mb_table.start_input_registers_addr], quantity * 2);
        len = quantity * 2;
        break;
    case MB_WRITE_SINGLE_COIL:
        mb_memory.coils[addr - mb_table.start_coils_addr] = data[0];
        len = 0x00;
        break;
    case MB_WRITE_SINGLE_REGISTER:
        memcpy(&mb_memory.holding_registers[addr * 2 - mb_table.start_holding_registers_addr], data, quantity * 2);
        len = 0x00;
        break;
    case MB_WRITE_MULTIPLE_REGISTERS:
        memcpy(&mb_memory.holding_registers[addr * 2 - mb_table.start_holding_registers_addr], data, quantity * 2);
        len = 0x00;
        break;
    default:
        len = -1;
        break;
    }
    release_mutex(MB_DATA_MUTEX);
    return len;
}
int handle_read_coils(uint8_t *buffer, uint8_t *send_buf) 
{
    uint16_t start_addr = (buffer[2] << 8) | buffer[3];
    uint16_t quantity = (buffer[4] << 8) | buffer[5];
    if (start_addr < mb_table.start_coils_addr)
        return -2;
    if (start_addr + quantity > mb_table.start_coils_addr + mb_table.coils_num)
        return -2;
	if (quantity == 0)
        return -2;
    
    uint8_t data[32] = {0};
    int length = mb_data(MB_READ_COILS, start_addr, quantity, data);
    if(length < 0) return -1;

    send_buf[0] = buffer[0];
    send_buf[1] = buffer[1];
    send_buf[2] = (quantity + 7) / 8;
    for(int i = 0; i < length; i++)
    {
        send_buf[3 + i] = data[i];
    }
    return length + 3;
}
int handle_read_discrete_inputs(uint8_t *buffer, uint8_t *send_buf) 
{
    uint16_t start_addr = (buffer[2] << 8) | buffer[3];
    uint16_t quantity = (buffer[4] << 8) | buffer[5];
    if (start_addr < mb_table.start_input_registers_addr) 
        return -2;
    if (start_addr + quantity > mb_table.start_input_registers_addr + mb_table.discrete_inputs_num) 
        return -2;
	if (quantity == 0)
        return -2;
    
    uint8_t data[32] = {0};
    int length = mb_data(MB_READ_DISCRETE_INPUTS, start_addr, quantity, data);
    if(length < 0) return -1;

    send_buf[0] = buffer[0];
    send_buf[1] = buffer[1];
    send_buf[2] = (quantity + 7) / 8;
    for(int i = 0; i < length; i++)
    {
        send_buf[3 + i] = data[i];
    }
    return length + 3;
}
int handle_read_holding_registers(uint8_t *buffer, uint8_t *send_buf) 
{
    uint16_t start_addr = (buffer[2] << 8) | buffer[3];
    uint16_t quantity = (buffer[4] << 8) | buffer[5];
    if (start_addr < mb_table.start_holding_registers_addr) 
        return -2;
    if (start_addr + quantity > mb_table.start_holding_registers_addr + mb_table.holding_registers_num) 
        return -2;
	if (quantity == 0)
        return -2;

    uint8_t data[256] = {0};
    int length = mb_data(MB_READ_HOLDING_REGISTERS, start_addr, quantity, data);
    if(length < 0) return -1;

    send_buf[0] = buffer[0];
    send_buf[1] = buffer[1];
    send_buf[2] = quantity * 2;
    for(int i = 0; i < length; i++)
    {
        send_buf[3 + i] = data[i];
    }
    return length + 3;
}
int handle_read_input_registers(uint8_t *buffer, uint8_t *send_buf)
{
    uint16_t start_addr = (buffer[2] << 8) | buffer[3];
    uint16_t quantity = (buffer[4] << 8) | buffer[5];
    if (start_addr < mb_table.start_input_registers_addr) 
        return -2;
    if (start_addr + quantity > mb_table.start_input_registers_addr + mb_table.input_registers_num) 
        return -2;
	if (quantity == 0)
        return -2;

    uint8_t data[256] = {0};
    int length = mb_data(MB_READ_INPUT_REGISTERS, start_addr, quantity, data);
    if(length < 0) return -1;

    send_buf[0] = buffer[0];
    send_buf[1] = buffer[1];
    send_buf[2] = quantity * 2;
    for(int i = 0; i < length; i++)
    {
        send_buf[3 + i] = data[i];
    }
    return length + 3;
}
int handle_write_single_coil(uint8_t *buffer, uint8_t *send_buf) 
{
    uint16_t address = (buffer[2] << 8) | buffer[3];
    uint16_t value = (buffer[4] << 8) | buffer[5];
    if (address < mb_table.start_coils_addr) 
        return -2;
    if (address >= mb_table.start_coils_addr + mb_table.coils_num) 
        return -2;
    if (value != 0x0000 && value != 0xFF00) 
        return -3;

    uint8_t data[1];
    if(value == 0xFF00) data[0] = 1;
    else data[0] = 0;
    mb_data(MB_WRITE_SINGLE_COIL, address, 1, data);

    memcpy(send_buf, buffer, 6);
    return 6;
}
int handle_write_single_register(uint8_t *buffer, uint8_t *send_buf) 
{
    uint16_t address = (buffer[2] << 8) | buffer[3];
    if (address < mb_table.start_holding_registers_addr) 
        return -2;
    if (address >= mb_table.start_holding_registers_addr + mb_table.holding_registers_num) 
        return -2;

    uint8_t data[2];
    memcpy(data, buffer + 4, 2);
    mb_data(MB_WRITE_SINGLE_REGISTER, address, 1, data);

    memcpy(send_buf, buffer, 6);
    return 6;
}
int handle_write_multiple_registers(uint8_t *buffer, uint8_t *send_buf)
{
    uint16_t address = (buffer[2] << 8) | buffer[3];
    uint16_t quantity = (buffer[4] << 8) | buffer[5];
    if (address < mb_table.start_holding_registers_addr) 
        return -2;
    if (address + quantity > mb_table.start_holding_registers_addr + mb_table.holding_registers_num) 
        return -2;
    
    uint8_t data[256];
    memcpy(data, buffer + 7, quantity * 2);
    mb_data(MB_WRITE_MULTIPLE_REGISTERS, address, quantity, data);

    memcpy(send_buf, buffer, 6);
    return 6;    
}

int handle_mb_request(uint8_t *buffer, int length, uint8_t *send_buf)
{
    uint8_t function_code = buffer[1];
    switch (function_code)
    {
        // 读线圈状态
        case MB_READ_COILS: return handle_read_coils(buffer, send_buf);
        // 读输入状态
        case MB_READ_DISCRETE_INPUTS: return handle_read_discrete_inputs(buffer, send_buf);
        // 读保持寄存器
        case MB_READ_HOLDING_REGISTERS: return handle_read_holding_registers(buffer, send_buf);
        // 读输入寄存器
        case MB_READ_INPUT_REGISTERS: return handle_read_input_registers(buffer, send_buf);
        // 写单个线圈
        case MB_WRITE_SINGLE_COIL: return handle_write_single_coil(buffer, send_buf);
        // 写单个寄存器
        case MB_WRITE_SINGLE_REGISTER: return handle_write_single_register(buffer, send_buf);
        // 写多个线圈
        //case MB_WRITE_MULTIPLE_COILS: return handle_write_multiple_coils(buffer, send_buf);
        // 写多个寄存器
        case MB_WRITE_MULTIPLE_REGISTERS: return handle_write_multiple_registers(buffer,send_buf);
        default: 
            return -1;
    }
}
int handle_mb_rtu_request(uint8_t *buffer, int length, uint8_t *send_buf, uint16_t *send_len)
{
    if (length < 8) return -1; //Tx:000010-01 03 00 01 00 02 95 CB
    uint16_t crc_received = buffer[length-1] << 8 |  buffer[length-2];
    uint16_t crc_calculated = calculate_crc(buffer, length-2);
    if (crc_received != crc_calculated) 
        return -2;
    
    int ret = handle_mb_request(buffer, length, send_buf);
    if(ret < 0)
    {
        #ifdef DEBUG_MB_SLAVE
            LOG(ERR, "modbus errno:%d\n", ret);
        #endif
        send_buf[0] = buffer[0];
        send_buf[1] = buffer[1] | 0x80;
        if(ret == -1) send_buf[2] = MB_ILLEGAL_FUNCTION;
        if(ret == -2) send_buf[2] = MB_ILLEGAL_DATA_ADDRESS;
        if(ret == -3) send_buf[2] = MB_ILLEGAL_DATA_VALUE;
        crc_calculated = calculate_crc(send_buf, 3);
        send_buf[3] = (uint8_t)crc_calculated;
        send_buf[4] = (uint8_t)(crc_calculated >> 8);
        *send_len = 5;
    }
    else 
    {
		crc_calculated = calculate_crc(send_buf, ret);
        send_buf[ret] = (uint8_t)crc_calculated;
        send_buf[ret + 1] = (uint8_t)(crc_calculated >> 8);
        *send_len = ret + 2;
    }
    return 0;
}
int handle_mb_tcp_request(uint8_t *buffer, uint16_t length, uint8_t *send_buf, uint16_t *send_len) 
{
    if (length < 12) return -1; //Tx:000003-00 3F 00 00 00 06 01 03 00 01 00 02 
    uint16_t protocol_id = (buffer[2] << 8) | buffer[3];
    uint16_t length_field = (buffer[4] << 8) | buffer[5];

    if(length_field != length - 6) return -2;
    if (protocol_id != 0) return -3;
    
    int ret = handle_mb_request(buffer + 6, length - 6, send_buf + 6);
    if(ret < 0) 
    {
        #ifdef DEBUG_MB_SLAVE
            LOG(ERR, "modbus errno:%d\n", ret);
        #endif
        memcpy(send_buf, buffer, 4);
        send_buf[4] = 0x00;
        send_buf[5] = 0x03;
        send_buf[6] = buffer[6];
        send_buf[7] = buffer[7] | 0x80;
        if(ret == -1) send_buf[8] = MB_ILLEGAL_FUNCTION;
        if(ret == -2) send_buf[8] = MB_ILLEGAL_DATA_ADDRESS;
        if(ret == -3) send_buf[8] = MB_ILLEGAL_DATA_VALUE;
        *send_len = 9;
    }
    else 
    {
        memcpy(send_buf, buffer, 4);
        send_buf[4] = ret / 256;
        send_buf[5] = ret % 256;
        *send_len = ret + 6;
    }
    return 0;
}

void init_mb_table(mb_table_t *arg)
{
    memcpy(&mb_table, arg, sizeof(mb_table_t));
}
void init_modbus_slave()
{
    init_mutex(MB_DATA_MUTEX);
    if(mb_table.coils_num == 0) mb_table.coils_num = 4;
    if(mb_table.discrete_inputs_num == 0) mb_table.discrete_inputs_num = 4;
    if(mb_table.holding_registers_num == 0) mb_table.holding_registers_num = 4;
    if(mb_table.input_registers_num == 0) mb_table.input_registers_num = 4;
    mb_memory.coils = (bool *)malloc(mb_table.coils_num);
    mb_memory.discrete_inputs = (bool *)malloc(mb_table.discrete_inputs_num);
    mb_memory.holding_registers = (uint8_t *)malloc(mb_table.holding_registers_num * 2);
    mb_memory.input_registers = (uint8_t *)malloc(mb_table.input_registers_num * 2);
    memset(mb_memory.coils, 0, mb_table.coils_num);
    memset(mb_memory.discrete_inputs, 0, mb_table.discrete_inputs_num);
    memset(mb_memory.holding_registers, 0, mb_table.holding_registers_num * 2);
    memset(mb_memory.input_registers, 0, mb_table.input_registers_num * 2);
}
void destory_modbus_slave()
{
    destory_mutex(MB_DATA_MUTEX);
    if(mb_memory.coils != NULL)
        free(mb_memory.coils);
    if(mb_memory.discrete_inputs != NULL)
        free(mb_memory.discrete_inputs);
    if(mb_memory.holding_registers != NULL)
        free(mb_memory.holding_registers);
    if(mb_memory.input_registers != NULL)
        free(mb_memory.input_registers);
}