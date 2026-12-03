#ifndef _BOARD_ADC_H_
#define _BOARD_ADC_H_

/*
 * 外部供电电压检测（VIN）。
 *
 * 原理图：VIN 经 30k/3k 分压（÷11）、RC 滤波、运放缓冲后接到片内 ADC1 通道 12（PC2）。
 * 12 位、3.3V 参考。换算比例来自原理图，没有用实物核对。
 */

/* 读 VIN，单位毫伏，取 4 次平均。成功返回 >= 0，找不到 ADC 设备或通道打开失败返回负数 */
int board_vin_mv(void);

#endif
