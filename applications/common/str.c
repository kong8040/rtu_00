
#include <string.h>

#include "str.h"

void substring(const char *src, uint8_t start, uint8_t len, char *dst)
{
    uint8_t i;

    if(src == NULL || dst == NULL) return;
    if(start > strlen(src))
    {
        dst[0] = '\0';
        return;
    }
    for (i = 0; i < len && src[start + i] != '\0'; i++)
    {
        dst[i] = src[start + i];
    }
    dst[i] = '\0';
}
int hexstr_to_int(const char *s)
{
    uint32_t result = 0;
    size_t len;
    int temp;

    if(s == NULL) return -1;
    len = strlen(s);
    if(len == 0 || len > 8) return -1;
    for(size_t i = 0; i < len; i++)
    {
        if(s[i] >= 'A' && s[i] <= 'F')
        {
            temp = s[i] - 'A' + 10;
        }
        else if(s[i] >= 'a' && s[i] <= 'f')
        {
            temp = s[i] - 'a' + 10;
        }
        else if(s[i] >= '0' && s[i] <= '9')
        {
            temp = s[i] - '0';
        }
        else
        {
            return -1;
        }
        result = result * 16 + (uint32_t)temp;
    }
    return (int)result;
}
