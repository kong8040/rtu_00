
#ifndef _STR_H_
#define _STR_H_

#include <stdint.h>

void substring(const char *src, uint8_t start, uint8_t len, char *dst);
int hexstr_to_int(char *s);

#endif
