/*
 * 控制台的挂载、卸载。
 *
 * 注册一个只吞数据的字符设备 nullcon，切换时把控制台和 shell 都挪过去：
 * 切到空设备时 rt_console_set_device、finsh_set_device 各关 uart1 一次，
 * 正好抵消开机时控制台打开一次、shell 打开一次的两次引用，uart1 的驱动缓冲
 * 随之释放，可以干净地交给上位机配置口使用（配置口按 115200 8N1 重新打开）。
 *
 * 空设备是常驻注册的：切走再切回时它的引用数各加一次各减一次，保持平衡，
 * 不重新注册、不释放内存，避免和 shell 线程读设备时竞争。
 *
 * 切回 uart1 的顺序是 shell 先、控制台后：shell 的读循环里如果发现设备还是 RT_NULL
 * 会立即返回 -1 并退出线程，所以不能先让 shell 停在一个还没打开的设备上。
 */

#include <rtthread.h>
#include <rtdevice.h>

#include "board_console.h"

#define CONSOLE_DEVICE_NAME     "uart1"
#define NULL_CONSOLE_NAME       "nullcon"

static struct rt_device nullcon;

/* 只收不回的字符设备：读永远没有数据，写直接丢掉 */
static rt_ssize_t nullcon_read(rt_device_t dev, rt_off_t pos, void *buffer, rt_size_t size)
{
    (void)dev;
    (void)pos;
    (void)buffer;
    (void)size;
    return 0;
}

static rt_ssize_t nullcon_write(rt_device_t dev, rt_off_t pos, const void *buffer, rt_size_t size)
{
    (void)dev;
    (void)pos;
    (void)buffer;
    return (rt_ssize_t)size;
}

static int board_console_init(void)
{
    nullcon.type = RT_Device_Class_Char;
    /* 工程没开 RT_USING_DEVICE_OPS，用设备结构里的函数指针而不是 ops 表 */
    nullcon.init = RT_NULL;
    nullcon.open = RT_NULL;
    nullcon.close = RT_NULL;
    nullcon.read = nullcon_read;
    nullcon.write = nullcon_write;
    nullcon.control = RT_NULL;
    rt_device_register(&nullcon, NULL_CONSOLE_NAME, RT_DEVICE_FLAG_RDWR);
    return 0;
}
INIT_DEVICE_EXPORT(board_console_init);

void board_console_detach(void)
{
    /* 先切控制台（它的设备始终有效，切换必定成功），再切 shell */
    if(rt_console_set_device(NULL_CONSOLE_NAME) == RT_NULL)
    {
        rt_kprintf("console: switch to %s failed\n", NULL_CONSOLE_NAME);
    }
    finsh_set_device(NULL_CONSOLE_NAME);
}

void board_console_attach(void)
{
    /* 顺序相反：先把 shell 挂回来（它会打开 uart1），再让控制台指过去 */
    finsh_set_device(CONSOLE_DEVICE_NAME);
    if(rt_console_set_device(CONSOLE_DEVICE_NAME) == RT_NULL)
    {
        rt_kprintf("console: switch to %s failed\n", CONSOLE_DEVICE_NAME);
    }
}
