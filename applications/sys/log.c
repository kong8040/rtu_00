
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

#include "log.h"

static char last_log[256];
void log_fun(int log_level, const char *str, ...)
{
    char s[256];

    va_list args;
    va_start(args, str);
    vsnprintf(s, sizeof(s), str, args);
    va_end(args);

    if(strcmp(last_log, s) == 0)
    {
        return;
    }
    strcpy(last_log, s);

    printf("%s", s);
}
