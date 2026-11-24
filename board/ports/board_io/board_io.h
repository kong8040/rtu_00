#ifndef _BOARD_IO_H_
#define _BOARD_IO_H_

/*
 * 板级 DI/DO 接口。通道数是硬件事实，定长，业务层不能超过。
 * 换单片机或换板子时只重写 board_io.c，业务层（base/io.c）不用改。
 *
 *   DI 1~8 : PE7~PE14，光耦输入，默认高电平，输入有效时为低电平
 *   DO 1~4 : PD11~PD14，高电平输出
 *
 * 上电后 DO 全部拉低，由应用按配置恢复。
 */
#define BOARD_DI_NUM            8
#define BOARD_DO_NUM            4
#define BOARD_DI_ACTIVE_LEVEL   0       /* DI 有效时引脚上的电平 */

/* 返回引脚上的原始电平 0/1，通道越界返回 -1 */
int board_di_level(int ch);

/* DO 的读写，level 为 1 输出高电平。通道越界返回 -1 */
int board_do_get(int ch);
int board_do_set(int ch, int level);

#endif
