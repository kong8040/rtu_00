
#ifndef _CRC_H_
#define _CRC_H_

#include <stdint.h>

#define USING_CRC32

uint16_t calculate_crc( uint8_t *frame, uint16_t len);

#ifdef USING_CRC32
uint32_t crc32_init();
uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint16_t length);
uint32_t crc32_final(uint32_t crc);
#endif	

#endif