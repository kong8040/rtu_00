# 移植记录

来源是旧工程 `D:/code/rtu/rtu_s/doc.txt`，这里只整理该文件。`p/applications` 下的 doc.txt 不再参考。

## 基础信息

- 目标芯片 STM32F407VE，RT-Thread 5.3.0，BSP 为 stm32f407-lckfb-skystar，工具链 Keil MDK（armclang）。
- 原理图和引脚表在 `D:/code/rtu/hardware`（JW02_Sch.pdf、PIN_Define.xlsx）。
- 「在 packages 里」表示改动位于 `packages/`，`pkgs --update` 会覆盖，要用 patch 保存。

## 旧 doc.txt 条目处理

| # | 旧条目 | 新工程处理 | 在 packages 里 |
|---|---|---|---|
| 1 | board/Kconfig 加 gd32_drivers 的 rsource | 废弃（GD32 相关） | 否 |
| 2 | menuconfig 选项：UART1/2/4 的 RX/TX DMA、SPI2、SAL、LWIP、Kawaii-mqtt、AT commands、AT Device、FAL | 按模块逐个开启，见下表 | 否 |
| 3 | GD32F4xx_Firmware_Library 的 fmc.c | 废弃（GD32 相关） | 否 |
| 4 | rtconfig.py 的 PLATFORM 和编译器路径改为 armclang | 到 Keil 模块里核对 skystar BSP 是否已是 armclang | 否 |
| 5 | stm32f4xx_hal_eth.c 的 ETH_TIMEOUT_SWRESET（旧工程没改） | 不处理 | 是 |
| 6 | drv_eth.h 增加 PHY_USING_IP101 段（状态寄存器 30，掩码 0x01/0x02/0x04） | ETH 模块里加入，并对照 IP101 数据手册核实寄存器值 | 否 |
| 7 | phy_reset.c：复位脚 PC13，PA3 拉高供电 | ETH 模块里加入。PA3 拆到板级电源初始化，补 rtthread.h 和 drv_gpio.h | 否 |
| 8 | stm32f4xx_hal_conf.h：开 ETH、RTC、ADC，PHY_SR 等宏 | 开 ADC、RTC。ETH 改开 HAL_ETH_LEGACY_MODULE_ENABLED。PHY 相关宏编译时再核对 | 否 |
| 9 | board/Kconfig 增加 BSP_USING_ETH、PHY_USING_IP101 | 保留，另加 BSP_ETH_LEGACY_MODULE_ENABLED | 否 |
| 10 | stm32f4xx_hal_msp.c 里 ETH、SPI、UART 的 GPIO 初始化 | 按 PIN_Define.xlsx 重写，去掉模板里的 SPI1 和 SDIO | 否 |
| 11 | 看门狗：在 hal_eth.c 里循环翻转 PB1 | 改到板级代码，用硬定时器每 300ms 翻转，应用接管后停掉。不再改 packages | 是（旧做法） |
| 12 | 内部 ADC：hal_adc.c 约 1985 行补 HAL_ADC_MspInit | 先验证是否还需要，不需要就放进板级 msp.c | 是（旧做法） |
| 13 | startup_stm32f407xx.s 栈改为 0x1000 | 保留，到应用迁移阶段处理 | 否 |
| 14 | drv_flash_f4.c 增加 16K/64K/128K 分区并改名 onchip | 不再需要，配置迁到外部 Flash | 否 |
| 15 | drv_usart_v2.c 的 UART1 缓冲改为 128 | 取消，串口缓冲用默认值 | 否 |

## 已确定的设计决策

| 项目 | 决定 |
|---|---|
| 串口 | UART1：上位机配置和升级（调试期同时是控制台，用宏切换）。UART2：RS232/RS485 业务口。UART4：4G。UART5：不开，代码保留，rt_device_find 失败时直接跳过 |
| SPI | SPI2（PB10/PB14/PB15，CS=PE15），不开 DMA，不开 BSP_USING_SPI_FLASH，自己 attach 并用 SFUD。W25Q32 和 W25Q64 共用同一套代码，通过 JEDEC ID 识别 |
| 外部 Flash | 先放 opt，再放 cfg，另有 do_state（沿用偏移 0x80000）、download、backup。具体偏移在 SPI Flash 模块里定 |
| 配置存储 | 放外部 Flash，保持 12 个 512 字节槽布局，上位机协议不变。先用单份加 CRC，A/B 双份留到 bootloader 阶段 |
| 片内 Flash | boot 64KB（S0-S3），app 从 0x08010000 开始。调试期保留切回 0x08000000 的开关 |
| 时间 | 开片内 RTC 供 time() 使用，业务时间用外部 DS1302 |
| 电源脚 | PA0（4G 电源）和 PA3（VCC_3V3_EN）都是高有效 |
| 看门狗 | PB1 接 SP706R，超时 1.6s。USE_HARD_WATCHDOG 宏控制，调试期关闭，最后打开 |
| 配置和升级通道 | UDP 和串口都支持 |
| 以太网 | HAL Legacy ETH 加 5.3.0 自带 drv_eth.c，IP101，PHY 复位 PC13 |

## 引脚（来自 PIN_Define.xlsx）

- USART1：PA9/PA10。USART2：PD5/PD6。UART4：PC10/PC11。
- ETH RMII：PA1(REF_CLK) PA2(MDIO) PC1(MDC) PA7(CRS_DV) PC4(RXD0) PC5(RXD1) PB11(TX_EN) PB12(TXD0) PB13(TXD1)，复位 PC13。
- ADC：PC2(ADC_VIN，ADC1 通道 12)、PC3(ADC_VBAT)、PC0(Temp_detect)、PB0(AIN_ADC)。
- DI：PE7-PE14。DO：PD11-PD14。LED：PE2-PE5。按键：PE6。
- CS1237：SCK=PB3，DATA=PB4。CD4051 选择：PB9、PE0、PE1。RTD 通道选择：PA15。
- DS1302：CE=PA4，SCLK=PA5，SDA=PA6。看门狗 WDI：PB1。

## 待核实

- MCU 侧 32.768kHz 晶振是否焊接，决定片内 RTC 选 LSE 还是 LSI。
- IP101 状态寄存器 30 的位定义。
- Legacy ETH 编译是否通过。
- DMA 流是否冲突（UART1/2/4 开 DMA 时对照 dma_config.h）。
- 实际焊接的外部 Flash 型号，读 JEDEC ID 确认。
