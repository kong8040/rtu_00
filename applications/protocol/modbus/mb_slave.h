
#ifndef _MB_SLAVE_H_
#define _MB_SLAVE_H_

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint16_t start_coils_addr;
    uint16_t start_discrete_inputs_addr;
    uint16_t start_holding_registers_addr;
    uint16_t start_input_registers_addr;
    uint16_t coils_num;
    uint16_t discrete_inputs_num;
    uint16_t holding_registers_num;
    uint16_t input_registers_num;
}mb_table_t;
extern mb_table_t mb_table;
typedef struct
{
    bool *coils;
    bool *discrete_inputs;
    uint8_t *holding_registers;
    uint8_t *input_registers;
}mb_memory_t;
extern mb_memory_t mb_memory;

int handle_mb_rtu_request(uint8_t *buffer, int length, uint8_t *send_buf, uint16_t *send_len);
int handle_mb_tcp_request(uint8_t *buffer, uint16_t length, uint8_t *send_buf, uint16_t *send_len);

void init_mb_table(mb_table_t *arg);
void init_modbus_slave();
void destory_modbus_slave();

#endif