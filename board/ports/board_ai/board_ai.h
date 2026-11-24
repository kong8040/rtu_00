#ifndef _BOARD_AI_H_
#define _BOARD_AI_H_

/*
 * 板级模拟量输入选通。8 路输入经 CD4051 八选一后接 CS1237，
 * 选通地址 S0=PB9、S1=PE0、S2=PE1。RTD 通道选择 PA15（IDAC_CHN_CS）上电保持低电平。
 * 换板子时只重写 board_ai.c。
 */
#define BOARD_AI_NUM    8

/* 选通第 ch 路，返回 0；通道越界返回 -1，不改变选通 */
int board_ai_select(int ch);

/* 读回当前选通的通道，用于自测 */
int board_ai_selected(void);

#endif
