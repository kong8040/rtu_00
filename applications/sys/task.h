
#ifndef _TASK_H_
#define _TASK_H_

#include <stdint.h>

/*
 * 创建并启动一个任务（线程）。业务层通过它创建线程，不直接使用 RT-Thread。
 * priority 数值越小优先级越高，与 RT-Thread 一致；换系统时在 task.c 里映射。
 * 返回：0 成功，负数失败
 */
int task_create(const char *name, void (*entry)(void *), void *arg,
                uint32_t stack_size, uint8_t priority);

/*
 * 创建并启动一个会自己退出的短任务（任务函数返回就结束）。栈和控制块放主堆，任务退出后由系统回收。
 * 常驻任务用 task_create（栈放 CCM，不回收），会退出的任务不能用它，否则每次都白占 CCM 栈区。
 * 返回：0 成功，负数失败
 */
int task_create_temp(const char *name, void (*entry)(void *), void *arg,
                     uint32_t stack_size, uint8_t priority);

#endif
