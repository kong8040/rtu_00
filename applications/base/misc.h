#ifndef _MISC_H_
#define _MISC_H_

#include "base/indicator.h"

/*
 * 临时兼容头文件：只为让原样导入的 serial_port.c 通过编译。
 * 旧代码的 misc 模块不迁移，串口指示灯统一走 indicator_serial。
 * 重写 serial_port 时直接调用 indicator_serial，并删除本文件。
 */
static inline void open_serial_port_led(void)
{
    indicator_serial(1);
}

static inline void close_serial_port_led(void)
{
    indicator_serial(0);
}

#endif
