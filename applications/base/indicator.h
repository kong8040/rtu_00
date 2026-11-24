
#ifndef _INDICATOR_H_
#define _INDICATOR_H_

/*
 * 指示灯：运行灯 LED0，串口通信灯 LED1，条件动作灯 LED3。
 * 业务层只用这里的接口，LED 的引脚和极性属于板级层（board_gpio）。
 */
void indicator_run(int on);
void indicator_serial(int on);
void indicator_cond(int on);

#endif
