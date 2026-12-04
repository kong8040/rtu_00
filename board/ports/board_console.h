#ifndef _BOARD_CONSOLE_H_
#define _BOARD_CONSOLE_H_

/*
 * 调试控制台的挂载和卸载。UART1 平时既作控制台（日志 + shell），
 * 短按按键时改成上位机配置口，这时控制台和 shell 一起换到一个注册的空设备上，
 * 既安静又不影响看门狗和业务。业务层不出现 RT-Thread，只用这里的接口。
 */

/* 把控制台和 shell 移到空设备（之后日志和 shell 都没有输出，也不接收输入） */
void board_console_detach(void);

/* 把控制台和 shell 挂回 uart1（uart1 必须已经被打开） */
void board_console_attach(void);

#endif
