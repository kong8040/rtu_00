
#ifndef _IDLE_BLL_H_
#define _IDLE_BLL_H_

/*
 * 空闲任务：软件看门狗检查、喂硬件狗、运行灯、按键长按恢复默认、定时重启。
 * 返回：0 成功，负数失败（失败时开机时的定时喂狗不会被停掉）
 */
int init_idle_bll(void);

#endif
