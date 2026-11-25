#ifndef _SYS_RESET_H_
#define _SYS_RESET_H_

/*
 * 系统复位。业务层通过它重启设备，不直接使用 RT-Thread。
 * 换系统时在 sys_reset.c 里映射。调用后不会返回。
 */
void sys_reset(void);

#endif
