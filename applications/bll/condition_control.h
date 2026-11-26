
#ifndef _CONDITION_CONTROL_H_
#define _CONDITION_CONTROL_H_

/*
 * 条件控制：按配置的规则自动控制 DO，每 100ms 执行一圈。
 * 规则有 5 类：大于阈值、小于阈值、跟随 DI、取反 DI、定时。
 * 配置只在开机时读取，修改后重启生效。
 * 返回：0 成功，负数失败
 */
int init_condition_control(void);

#endif
