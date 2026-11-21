
#ifndef _LOG_H_
#define _LOG_H_

#include <string.h>
enum
{
    ERR = 3,
    INFO = 6,
};
#define __FILENAME__ (strrchr(__FILE__, '/') ? (strrchr(__FILE__, '/') + 1):__FILE__)
#define LOG(log_level, format, ...) log_fun((log_level), "%s:%d " format, __FUNCTION__, __LINE__, ##__VA_ARGS__)

void log_fun(int log_level, const char *str, ...);

#endif
