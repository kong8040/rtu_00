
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

#endif
