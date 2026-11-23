
#ifndef _STR_H_
#define _STR_H_

#include <stdint.h>

/* dst must have room for len + 1 bytes. If start is beyond the end of src, dst is set to "". */
void substring(const char *src, uint8_t start, uint8_t len, char *dst);

/* Parses 1 to 8 hex digits. Returns -1 for NULL, an empty string, more than 8 characters
 * or a non hex character. 8 digits above 0x7FFFFFFF come back as negative values, and
 * FFFFFFFF is the same as the error value -1. */
int hexstr_to_int(const char *s);

#endif
