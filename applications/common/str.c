
#include <string.h>

#include "str.h"

void substring(const char *src, uint8_t start, uint8_t len, char *dst) 
{
    uint8_t i;
    for (i = 0; i < len && src[start + i] != '\0'; i++) 
    {
        dst[i] = src[start + i];
    }
    dst[i] = '\0';
}
int hexstr_to_int(char *s)
{
    int result = 0;
    int len = strlen(s);
    int temp;
    for(int i = 0; i < len; i++)
    {
        if(s[i] >= 'A' && s[i] <= 'F')
        {
            temp = s[i] - 'A' + 10;
        }
        else if(s[i] >= 'a' && s[i] <= 'f')
        {
            temp = s[i] - 'a' + 10;
        }
        else
        {
            temp = s[i] - '0';
        }
        result = result * 16 + temp;
    }
    return result;
}