
#ifndef _SOFT_WDG_H_
#define _SOFT_WDG_H_

#include <stdint.h>

/*
 * 软件看门狗：各任务每圈上报一次，空闲任务检查上报间隔。
 * 只在 init 阶段由同一个线程注册，运行中不再增减，所以注册不加锁。
 * 这里只做记录和判断，不碰硬件；复位和喂硬件狗由 idle_bll 负责。
 */
#define SOFT_WDG_MAX_TASK       8
#define SOFT_WDG_TIMEOUT_MS     10000   /* 超过这么久没上报就算任务卡死 */

/* 注册一个任务，返回 id（>=0），失败返回负数。注册的时刻算作第一次上报 */
int soft_wdg_register(const char *name);

/* 任务每圈调用一次。id 为负数或未注册时直接忽略，任务先于注册运行也不会出错 */
void soft_wdg_report(int id);

/*
 * 任务要做一件已知会阻塞、但耗时有上限的事（比如经 4G 建立连接）之前调用：
 * 接下来 ms 毫秒内允许不上报，不算超时。只放宽这一次，超过 ms 仍然会判超时，
 * 所以真正卡死的任务最多晚 ms 毫秒被发现。id 无效时忽略。
 */
void soft_wdg_allow(int id, uint32_t ms);

/* 检查所有已注册的任务。全部正常返回 0；有任务超时返回 1，并把任务名写到 *name（name 可为 NULL） */
int soft_wdg_check(const char **name);

#endif
