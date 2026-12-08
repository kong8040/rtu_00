# 移植记录

来源是旧工程 `D:/code/rtu/rtu_s/doc.txt`，这里只整理该文件。`p/applications` 下的 doc.txt 不再参考。

本文件记录设计决策和环境；每一项问题的原始问题、修改和验证按模块登记在 **docs/fix-log.md**，之后每改一项都要在那里补一条。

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
| 配置存储 | 放外部 Flash 的 cfg 分区，整块 config_blob_t 加头部和 CRC，单份（原来的 12 个 512 字节槽已废弃），A/B 双份留到 bootloader 阶段。详见「配置模块」 |
| 片内 Flash | boot 64KB（S0-S3），app 从 0x08010000 开始。调试期保留切回 0x08000000 的开关 |
| 时间 | 业务层只用 sys_time_get/set，运行中读片内 RTC，DS1302 只在开机和校时时访问。详见「时间接口」 |
| 电源脚 | PA0（4G 电源）和 PA3（VCC_3V3_EN）都是高有效 |
| 看门狗 | PB1 接 SP706R，超时 1.6s。已删除 USE_HARD_WATCHDOG 宏，开机即由硬定时器喂狗，调试期物理断开 WDI，上线前恢复 |
| 配置和升级通道 | UDP 和串口都支持 |
| 以太网 | HAL Legacy ETH 加 5.3.0 自带 drv_eth.c，IP101，PHY 复位 PC13 |

## 目录分层规则（2026-11-25 确定并整理完成）

原则：**碰硬件的都在 board，对操作系统的封装在 sys，base 只放纯逻辑**。换芯片或换板子主要改 board，换操作系统主要改 sys。

| 目录 | 放什么 | 现有内容 |
|---|---|---|
| `board/ports/` | 一切碰引脚、寄存器、芯片的代码，包括外部芯片驱动 | board_io（DI/DO）、board_ai（选通加 CS1237）、board_rtc（片内时钟 hw_rtc、外部时钟 ds1302、统一接口 board_rtc.h）、board_gpio（LED/按键/PA0）、board_wdt、board_adc、ext_flash、cellular（4G 的 AT 设备注册）、phy_reset |
| `applications/sys/` | 对操作系统的封装：线程、锁、延时、tick、事件、队列 | task、mutex、delay_m、sys_tick、event、msg_queue，以及业务时间接口 sys_time |
| `applications/base/` | 不依赖具体硬件和系统的逻辑，只调 board 和 sys 的接口 | io、pulse、do_store、indicator、ai |
| `applications/net/` | 建立在 socket 之上的协议和网络工具，不直接碰硬件（网卡驱动在 board） | mqtt（coreMQTT 的 SAL 传输层、配置、测试命令）、net_probe |
| `applications/` 其余 | 业务 | config、data_pool、common、third，以后还有 protocol、bll、iot_cloud |

接口约定：
- 业务层不出现具体芯片名。时间走 `sys_time` → `board_rtc.h`（`board_rtc_*` 片内、`board_ext_rtc_*` 外部），模拟量走 `ai` → `board_ai.h`（`board_ai_init/sample`，选通、500ms 稳定时间、读一次都在板级层）。
- 板级接口返回统一的错误码，芯片驱动自己的返回码在板级层映射。
- DS1302 的引脚和微秒延时直接用 `rt_pin_*`、`rt_hw_us_delay`（用户决定不再加 port 层），搬进 board 后这和"board 是平台相关层"一致。

整理过程：时钟（c8f1668）、ADC（bbc9ff9）、网络（538bb7f）三个提交，都用 `git mv`，历史可追溯，驱动代码本身没有改动，板上验证行为与整理前一致。

board/ports 里没被使用的 BSP 遗留（不删，登记在此）：`drv_filesystem.c`、`ef_fal_port.c`、`soft_spi_flash_init.c`、根目录的 `spi_flash_init.c`、`fal/`、`pm/`。它们由 `BSP_USING_FS`、`BSP_USING_EASYFLASH`、`BSP_USING_SOFT_SPI_FLASH`、`BSP_USING_SPI_FLASH`、`BSP_USING_FAL`、`BSP_USING_ONBOARD_PM` 控制，当前都没有打开，工程也没有引用（核对过：工程用的是 `ext_flash/` 下的 `fal_cfg.h` 和 `spi_flash_init.c`，FAL 的 sfud 移植用 RT-Thread 自带的 `fal_flash_sfud_port.c`）。不删是因为 BSP 的 Kconfig 菜单里这些选项还在，有人在 menuconfig 里打开会找不到文件。

## 引脚（来自 PIN_Define.xlsx）

- USART1：PA9/PA10。USART2：PD5/PD6。UART4：PC10/PC11。
- ETH RMII：PA1(REF_CLK) PA2(MDIO) PC1(MDC) PA7(CRS_DV) PC4(RXD0) PC5(RXD1) PB11(TX_EN) PB12(TXD0) PB13(TXD1)，复位 PC13。
- ADC：PC2(ADC_VIN，ADC1 通道 12)、PC3(ADC_VBAT)、PC0(Temp_detect)、PB0(AIN_ADC)。
- DI：PE7-PE14。DO：PD11-PD14。LED：PE2-PE5。按键：PE6。
- CS1237：SCK=PB3，DATA=PB4。CD4051 选择：PB9、PE0、PE1。RTD 通道选择：PA15。
- DS1302：CE=PA4，SCLK=PA5，SDA=PA6。看门狗 WDI：PB1。

## Keil 工程和编译流程

- project.uvprojx、project.uvoptx 是 scons --target=mdk5 的生成产物，不入库（已加入 .gitignore）。克隆仓库后需要自己生成。
- 每次重新生成后的完整流程：
  1. 在 Env 里执行 scons --pyconfig-silent（按 .config 重新生成 rtconfig.h；这版 Env 的 menuconfig --silent 会报 defconfig._main 不存在，所以不用它）。
  2. 执行 scons --target=mdk5 生成 Keil 工程。
  3. 执行 python remove_c99.py project.uvprojx。生成器会写入 17 处 --c99，armclang 不认，不删会报 17 个 unknown argument 错误。脚本会先备份成 .bak（已忽略）。运行前要关闭 Keil，否则 Keil 退出时会覆盖文件。
  4. 用 Keil 全量编译（Rebuild）。
- 命令行编译：D:\Program Files\Keil_v5\core\UV4\UV4.exe -r project.uvprojx -j0 -o 日志文件。
- 编译器是 ARMCLANG V6.23。rt-thread/components/libc/compilers/common/cwchar.c(117) 有 2 个 wchar_t 比较警告，属于内核自带代码，可以忽略。

## 构建脚本说明

- board/SConscript 的目录遍历循环会跳过 ports。原因是 SConstruct 第 77 行已经单独加载了 board/ports/SConscript，循环再加载一次会让 ports 下的源文件被收集两遍，Keil 工程里出现重名条目（例如 phy_reset.c、spi_flash_init.c），导致自动初始化函数被编译两次。
- 开了 RT_USING_FAL 后，drv_flash_f4.c 会编译片内 Flash 的 FAL 设备，需要 STM32_FLASH_START_ADRESS_16K/64K/128K 和 FLASH_SIZE_GRANULARITY_16K/64K/128K 这几个宏。它们定义在 board/ports/ext_flash/fal_cfg.h 里。这些片内设备不在 FAL 设备表中，不会被当作分区。

## 外部 Flash（已完成）

- 路径是 board/ports/ext_flash/。不开 BSP_USING_SPI_FLASH 和 BSP_USING_FAL，因为它们会连带选上 SPI1，并编译模板里写死 SPI1、PA4、W25Q128 的文件。
- SPI2：SCK=PB10，MISO=PB14，MOSI=PB15，CS=PE15，不开 DMA。SFUD 设备名 norflash0，通过 JEDEC ID 或 SFDP 识别芯片，W25Q32 和 W25Q64 共用同一套代码。
- 分区：opt 0x000000(8KB)，cfg 0x002000(16KB)，state 0x010000(64KB)，log 0x020000(128KB)，download 0x100000(512KB)，backup 0x180000(512KB)，other 0x200000(1MB)。opt 和 cfg 按 A/B 双份预留空间，state 和 log 用追加带序号和 CRC 的记录，写满再整扇区擦除。
- msh 命令 ext_flash_info 可以查看芯片信息和分区表。

## 以太网（IP101，RMII，Legacy HAL）

- 配置：board/Kconfig 新增 BSP_USING_ETH，它会选上 PHY_USING_IP101 和 BSP_ETH_LEGACY_MODULE_ENABLED。HAL 包的 SConscript 据此编译 Src/Legacy/stm32f4xx_hal_eth.c，和 5.3.0 自带 drv_eth.c 的旧接口一致，不需要改 packages/。
- stm32f4xx_hal_conf.h 只开 HAL_ETH_LEGACY_MODULE_ENABLED，不开 HAL_ETH_MODULE_ENABLED。模板里 PHY_SR、PHY_SPEED_STATUS、PHY_DUPLEX_STATUS 三个宏只有 ((uint16_t)) 没有数值，会报 4 个 expected expression 错误，必须填值。
- 引脚：PA1(REF_CLK) PA2(MDIO) PA7(CRS_DV) PB11(TX_EN) PB12(TXD0) PB13(TXD1) PC1(MDC) PC4(RXD0) PC5(RXD1)，AF11，在 HAL_ETH_MspInit 里初始化。PHY 复位 PC13，PHY 地址 1。
- IP101 寄存器 30 的位定义（J-Link 经 MDIO 实测）：bit0=10M，bit1=100M，bit2=全双工。100M 全双工读到 0x0106，10M 全双工 0x0105，10M 半双工 0x0101。drv_eth.h 用 0x01/0x02/0x04，HAL 宏用 PHY_SPEED_STATUS=0x0001（HAL 把它当作 10M 判断）。
- 限制：drv_eth.c 初始化时把 MAC 固定为 100M 全双工（MACCR=0xCA0C），链路变化时只记录速度，不重新配置 MAC。对端只支持 10M 或半双工时，PHY 能协商成功但 MAC 不匹配，可能丢包或不通，这一点未实测。现场需要时再改 drv_eth.c。
- 已验证：静态 IP 下 ping 正常，长时间 ping 和 1400 字节大包无丢包，插拔网线 LINK 状态正确恢复。DHCP 还没在有 DHCP 服务器的网络里验证。
- 调试用静态 IP：电脑网卡设 192.168.1.10/24，msh 执行 ifconfig e0 192.168.1.30 192.168.1.1 255.255.255.0。
- 编译警告：sal_low_lvl.h 和 lwip/sockets.h 都定义了 socklen_t，有 3 个重复定义警告，属于内核自带代码，暂不处理。

## 4G（EC801E / EG800Z，UART4，at_device EC200X 驱动）

- 代码在 board/ports/cellular/。设备名 ec800（兼容 rtu_s 应用代码），AT 客户端 uart4，电源由 power_ctrl 回调经 board_lte_power() 控制 PA0。power_pin、power_status_pin、wakeup_pin 都填 -1。
- 开了 AT_DEVICE_EC200X_INIT_ASYN，模块在独立线程里上电初始化，不阻塞启动。
- msh 命令 cell_at <AT 指令> 可以直接给模块发指令。
- 修掉了 rtu_s 的两个问题：注册函数被注释掉导致模块从未注册；先给 netdev->status_callback 赋值再判空，模块没注册时会 HardFault。
- 已验证（EC801E，固件 EC801ECNCGR07A03M02）：SIM 就绪，CSQ 31，+CGREG: 0,1 和 +CEREG: 0,1 都已注册，拿到 IP 和 DNS，ping 223.5.5.5 ec800 和 ping www.baidu.com ec800 正常。
- 驱动的注册检查只查 AT+CGREG?，EC801E 上没问题。EG800Z 还要实测，如果它只有 +CEREG 是 1/5，需要给驱动加 AT+CEREG? 判断（改动在 packages/ 里，要做成补丁）。

## 网卡选择策略（待实现）

- 现状：RT-Thread 的 NETDEV_USING_AUTO_DEFAULT 只按 LINK_UP 切换默认网卡，不看能否上网。网线插着时 e0 一直 LINK_UP，即使 e0 没有 IP，默认网卡也不会切到 ec800。ping 不指定网卡、SAL socket（包括 coreMQTT）都走默认网卡，所以会连不上。
- 调试时的办法：ping 指定网卡（ping <地址> ec800），或拔掉网线让 e0 变成 LINK_DOWN。
- 要实现的策略：
  1. 按配置项选择优先网卡（以太网优先或 4G 优先），沿用 rtu_s 里 system_cfg.netdev_default 的含义。
  2. 判断依据用 INTERNET_UP，不用 LINK_UP。优先网卡 INTERNET_UP 时用它，否则切到另一块 INTERNET_UP 的网卡。
  3. 优先网卡恢复上网后切回来，加防抖（例如连续多次检测到可用才切），避免来回跳。
  4. 默认网卡变化时通知 MQTT 等长连接重新建立连接（用 netdev_set_default_change_callback）。
  5. 4G 掉线后能重新拨号或重启模块。
- 实现时参考 rtu_s/base/eth.c 的 netdev_auto_change()，不照搬，它有 3 个问题（已对照源码确认）：
  1. 第 16 行每次进函数都执行 system_cfg.netdev_default = AUTO_CELLULAR_FIRST，把配置强制改成 4G 优先，上位机配置的以太网优先永远不生效。
  2. 第 22、57 行判断"以太网不是默认网卡"时写成了 !memcmp(...)（相同才设置），应为 memcmp(...) != 0。4G 那两处是对的。另外用 memcmp 比较整个 netdev 结构体判断是否为同一网卡，应直接比较指针 netdev == netdev_default。
  3. netdev_get_by_name() 的返回值没有判空，网卡未注册时会 HardFault。

## 硬件看门狗（SP706R，WDI=PB1，超时 1.6s）

- 代码在 board/ports/board_wdt/。已删除 USE_HARD_WATCHDOG 宏，开机（INIT_PREV_EXPORT 阶段）无条件创建 300ms 的硬定时器翻转 PB1。msh 命令 board_wdt <0|1> 可以手动启停喂狗。
- 调试期的做法：物理断开 SP706R 的 WDI 连接，固件开机即喂狗，暂停 CPU 或打断点时喂狗会停止并触发复位。不断开且没人喂狗时，PB1 为输入且被外部电路拉低，约 1.6s 后 SP706R 会拉低 NRST，板子反复重启（已用 J-Link 验证：RCC_CSR 只出现 PINRSTF，用 J-Link 翻转 PB1 后复位消失，CFSR/HFSR 为 0）。
- 已验证：board_wdt 1 返回 0，PB1 的 ODR 在翻转。物理看门狗接通后，喂狗状态下板子不再重启。
- 待验证：喂狗状态下执行 board_wdt 0，约 1.6s 后板子应当复位。
- 上线前：恢复 WDI 的物理连接。
- 迁移应用时：旧工程 idle_bll 线程（优先级 31）每 1 秒喂一次，对 1.6s 超时只有 0.6s 余量，要改成更短的周期并复核线程优先级。旧工程 DEFINED_SOFT_WDG_NUM 为 0，软件看门狗没有启用。

## 网络出口验证与待办（已记录，暂不做）

- net_probe 命令（applications/net/net_probe/，原在 board/ports）：net_probe <网卡名> [主机] [端口]，临时把指定网卡设为默认网卡，解析域名并创建 TCP socket，立刻恢复默认网卡，再打印 socket 所在网卡并尝试 connect。
- 已验证 ec800：域名经 4G 的 DNS 解析，默认网卡恢复为 e0 后 socket 仍留在 ec800 上，connect 成功。
- 已验证 e0：设静态 IP 后连接电脑上监听的端口成功。
- 结论：默认网卡固定为 e0，只在创建连接的瞬间临时切换，socket 会记住所属网卡，之后的 connect、收发不再看默认网卡。DNS 解析和 socket 创建都跟默认网卡走，所以切换期间要用互斥锁保护。
- 待办 1：AT+QICLOSE 超时警告。现象是 [W/at.clnt] execute command (AT+QICLOSE=0) timeout (300 ticks)。原因是 packages/at_device-latest/class/ec200x/at_socket_ec200x.c 的 ec200x_socket_close() 给该指令只设了 300ms 的响应超时。板子侧 at_closesocket 失败时仍会释放本地 socket 槽位，模块侧是否残留连接、5 个 socket 是否会被占满还没有实测。以后需要时先连续执行 6 次以上 net_probe ec800 观察，确认占满再把超时改为 3 秒左右。改动在 packages/ 里，要做成补丁并登记。
- 待办 2：外网出口。配置里加一个通用的外网出口选项，默认 4G，可改为网口，只管 MQTT 和以后扩展的上行协议，其他功能固定走 e0。做法是连接时在互斥锁保护下临时把默认网卡设为所选出口，解析域名并创建 socket 后立刻恢复为 e0。需要关闭 NETDEV_USING_AUTO_DEFAULT，让默认网卡一直是 e0。不做自动切换，出口不可用时由 MQTT 重连逻辑重试。物联网专用卡和通用卡都要支持，专用卡的 APN 在迁移 apn_cfg 时接上，具体 AT 指令还没核对。

## 配置模块（已完成，已上板验证）

- 文件：applications/config/config.c/h（类型、默认值、校验、暂存区）、config_store.c/h（带头部和 CRC 的整块存储，只依赖 FAL）、config_tool.c/h（上位机协议，一帧一应答，不依赖网络层和 RT-Thread）、config_test.c（cfg_test、cfg_init、cfg_opt）、config_tool_test.c（cfgtool_test、cfgtool_hex）。
- 存储：cfg 分区放 config_blob_t（4868 字节），头部 cfg_header_t{magic, ver, len, seq, crc} 在最前，写入顺序为擦除、写负载、最后写头部，写后读回校验 CRC。断电最坏结果是头部无效，下次开机回到默认值，不会读到垃圾。只擦需要的扇区（原代码在 8KB 的 opt 分区里擦 16KB，FAL 会拒绝）。
- opt 分区放 option_t（9 字节，DI/DO/AI/串口路数，上限 32），用 cfg_opt 设置，不随「恢复默认」丢失。first_run_flag 去掉。
- 开机 config_init()：opt 和 cfg 各自加载，空白、CRC 错、版本不符就恢复默认并写回。main 总是先调用它。
- 配置重启后生效。上位机读写暂存区，commit 时校验并写 Flash，不改运行中的配置，因此不需要锁，也没有改 sys/。
- 结构体大小用 CFG_STATIC_ASSERT 锁住，修改字段要同时改 CFG_VER 和上位机 DAL/ConfigData.cs。
- 上位机协议（已重写，见「配置工具协议」）：整块按偏移读写，COMMIT 校验并持久化，固件不认识字段，上位机拼成一个结构体 Marshal，先比较 ver 和 len。
- 板上验证：cfg_test 全部 PASS；cfg_init wipe 后默认值正确且重启后保持；cfg_init corrupt 报 CRC 错并恢复默认；cfg_opt 重启后保持。
- 未做：旧格式迁移（按没有现场设备处理）、A/B 双份、写入中途断电的压力测试。

## 时间接口（已完成，已上板验证）

- 业务层：sys/sys_time.h，sys_time_init/get/set，tm_year 为年份减 1900，tm_mon 为 0~11，整个系统一个设备本地时间。
- sys/hw_rtc.c 是片内 RTC 的 port：hw_rtc_init/get/set。
- 坑 1：RT-Thread 的 RTC 硬件（LSE、RTC 时钟）要等 rtc 设备被 rt_device_open 才初始化。time() 会顺带打开设备，get_timestamp/set_timestamp 不会。现象是 RCC_BDCR 一直为 0，读到的时间固定不动。hw_rtc_init 显式打开。
- 坑 2：time()/mktime/localtime_r 按配置的时区（RT_LIBC_TZ_DEFAULT_HOUR 8）折算，片内时间会比 DS1302 少 8 小时。改用 get_timestamp/set_timestamp 存取原始秒数，gmtime_r/timegm 只做日历换算。
- 坑 3：复位后片内 RTC 不保持时间（BKP_DR1 标志丢失，驱动认为没配置过，从 2000-01-01 起走），必须由 sys_time_init 从 DS1302 同步。
- DS1302：applications/base/ds1302.c/h，突发读写（0xBF/0xBE）保证秒分时日期一致，检查停止位和 BCD，12 小时制，tm 全部初始化。引脚 PA4/PA5/PA6（RTC_CE/SCLK/SDA）和微秒延时直接用 rt_pin_* 和 rt_hw_us_delay，不再加 port 层（用户决定）。
- 板上验证：突发读 1000 次无异常，闰日 2024-02-29 到 03-01 正确，复位后同步一致。
- 未验证：DS1302 备用电池断电保持。
- config_tool.c 的校时已改为 sys_time_set（包里带完整的年月日时分秒）。

## data_pool 设计（已完成，已上板验证）

rtu_s 的 data_pool 是扁平的「字符串 key → data_t 指针」hashmap，key 格式 `通道.device_id.addr.reg_type[.bit]`（十六进制）。ch_key 只是配置层级到 key 的缓存，真正的层级在 mb_serial_cfg[ch].master.registers[reg]。下发走 tag 扫配置，不经过 ch_key。protocol.read 成功返回 1，失败返回负数，所以 status>0 才是有效值，status<=0 时保留旧值只更新状态。

确认的方案：
- **按需分配的点位 + 惰性 hashmap 索引，不换库，不修改 third/hashmap.c。** 每个点注册时单独 malloc 一次，开机后不释放；没有配置采集功能就一个点都不分配。hashmap 只在第一次注册时创建，不用时不占那 3KB。以后接入 Modbus TCP 等协议，各协议线程各自注册，不依赖固定上限。
- key 存在点位结构里（hashmap 只借用 key 指针，所以点位必须长期有效），去掉 ch_key。key 用 snprintf 拼到 48 字节缓冲，截断就拒绝注册（旧代码 malloc(32) 加 %llx，64 位 device_id 和 addr 最长 42 字符会越界）。
- 轮询线程注册时拿到点位句柄，之后读写直接用句柄，不再查找。按设备上传：点位带 ch 和 dev_id，按注册顺序串成链表，pool_foreach 按通道和设备过滤。
- 锁：沿用 sys/mutex.h 的 DATA_POOL_MUTEX。注册、写入、读取都在锁内，临界区只做 memcpy，不做 IO、日志、cJSON 分配；上传时先拷成局部快照再在锁外组 JSON。
- **时间戳用 sys_tick_ms()（新增，sys/sys_tick.h，内部用 rt_tick_get，是新增的 RT-Thread 用法，隔离在 sys/ 内，换单片机时只重写这一个函数）**，入池时由 data_pool 取，不用日历时间。理由：不会失败，没有开机同步前 2000 年被误判过期的特例，data_pool 不依赖 sys_time。32 位毫秒计数 49 天回绕，用无符号相减，对 2 分钟间隔没有影响。data_t 里的 time_t time 字段去掉。
- **过期阈值固定常量 POOL_EXPIRE_SEC 120**（用户决定），写在 data_pool.h，不做成注册参数。过期的点按无效处理，上传跳过，pool_get 返回独立的 POOL_EXPIRED，区分「读失败」和「太久没更新」。轮询一圈的时间超过阈值是配置本身不合理，需要时在 config_validate 里检查。
- 接口：pool_register(key, tag, type, ratio, ch, dev_id)、pool_find(key)、pool_set(p, status, value)、pool_get(p, out)、pool_foreach(ch, dev_id, cb, arg)。

必须修的旧问题：
- get_data_from_pool 先 memcpy 后判查找结果，key 不存在时从 NULL 拷贝；
- insert 的查重和插入不在同一临界区，重复 key 时 hashmap_put 会 size++，失败也返回 0；
- strcpy 无长度限制。另外 rtu_s 的 storage_proto_data 把 proto_data->num 字节（最大 128）拷进 str[10]，是越界写，在 protocol 迁移时修；
- destory_data_from_pool 对未初始化的指针 free；
- set_data_to_pool 里 data->type = item->type 是对调用者临时结构的赋值，没有作用，去掉。

## 配置工具协议（已完成，固件和上位机都已改，已联调）

- 帧格式不变：`'#' | CMD | ARG | STATUS | ERR_L | ERR_H | DATA | CRC16 低字节在前 | '*'`，CRC 为 Modbus CRC16。应答的 CMD、ARG 与请求一致，STATUS=0 成功，0xFF 失败，失败时第 4、5 字节是错误码（原来恒为 0）。
- READ(2)：请求 `{offset u16, len u16}`，应答 `{offset, len}` + 数据。WRITE(3)：请求 `{offset, len}` + 数据，只写固件的暂存区，应答回显 `{offset, len}`。每帧最多 512 字节，整块 4868 字节共 10 帧，单帧约 525 字节，不会 IP 分片。COMMIT(8，新增)：校验暂存区并写 Flash，重启后生效。RESTORE_DEFAULT(4)：默认值写进暂存区和 Flash，重启后生效。RESTART(5)：只回应答，真正的重启由 udp_bll 和 serial_port_bll 在发完应答后根据 buf[CMD] 执行。CALIBRATION_TIME(6)：`{year u16, month, day, hour, minute, second, reserved}` 共 8 字节，调用 sys_time_set。UPGRADE(7)：暂时一律回 0x0004。
- CONNECT(1) 应答在 `{version_code, device_model[20]}` 后新增 `cfg_ver u16`、`cfg_len u16`，上位机必须和自己的 CFG_VER、ConfigBlob 大小一致才继续。
- 错误码：0x0001 数据长度不符，0x0002 offset 或 len 越界或为 0，0x0003 写 Flash 失败，0x0004 命令不支持，0x0005 应答缓冲放不下，0x0006 时间非法，0x01xx 提交校验失败（xx 是 config_validate 的段号：1 串口，3 DI，4 DO，5 AI，6 Modbus TCP，7 Modbus 串口，8 MQTT，9 条件，10 系统）。
- handle_config_tool(buf, len, out, out_size, local_ip)：返回应答长度，负数表示这帧不需要应答（-1 不是完整帧，-2 CRC 错，-3 应答缓冲小于最小帧）。local_ip 只用于广播应答，串口传 NULL。检查了 len 下溢、数据长度与声明不符、offset+len 溢出，没有 malloc，应答先清零。config_blob_commit 返回 CFG_COMMIT_ERR_VALIDATE(-200) + 段号区分校验错误和存储错误（两个范围原来重叠）。
- 上位机（D:/code/rtu/Tool，C# WPF，.NET Framework 4.7.2）：
  - ConfigData.cs：新增 ConfigBlob（与 config_blob_t 字节一致，Pack=4，启动前后可用 Marshal.SizeOf 对 4868），BlobToPacks/PacksToBlob 在整块和界面用的 configPack1~4 之间转换，所以各个 ViewModel 没有改；AI_NUM 改为 32；NetworkCfg.mac 原来声明成 ByValTStr，6 字节 MAC 当字符串封送会被破坏，改为 byte[6]；ReplayConnect 增加 cfgVer、cfgLen；CalibrationTimeData 改为带年月日；新增 CFG_VER、CFG_CHUNK。
  - Common.cs：CfgCmd 增加 COMMIT_CMD，CfgPos 增加 ERRCODE，新增 BuildFrame。
  - 新增 BLL/ConfigLink.cs：UDP 和串口共用的「发一帧等应答」，带超时和重试，丢弃过期的迟到应答（原来 NetComm.UdpSendRecv 没有超时）。
  - BLL/UpDownLoad.cs 改成 async：读取 = CONNECT 检查版本 → 逐块 READ → 拆给界面；下载 = 先整块读出设备配置（界面没有用到的部分，比如第二路 Modbus 串口，保持设备上的值）→ 用界面覆盖 → 逐块 WRITE → COMMIT；COMMIT 失败时提示是哪一段配置的值非法。恢复默认后自动重读。升级入口用 UPGRADE_SUPPORTED=false 关闭，等 Bootloader。
  - SystemViewModel：校时包日期取电脑日期；读取后校时默认值取电脑当前时间（固件不再把当前时间写进配置读回来，system_cfg.calibration_* 只是保留字段）。ConnectViewModel：旧固件的短应答加长度保护。
- 构建上位机：`C:\Windows\Microsoft.NET\Framework64\v4.0.30319\MSBuild.exe Tool.sln -p:Configuration=Debug "-p:CscToolPath=C:\Program Files\dotnet\sdk\11.0.100\Roslyn\bincore" -p:CscToolExe=csc.exe -p:UseSharedCompilation=false`。系统自带的 Framework MSBuild 只带 C# 5 编译器，而上位机用了 C# 6 语法（using static 等），所以要换成 .NET SDK 里的 Roslyn；`dotnet msbuild` 不行，缺 WPF 的 XAML 标记编译。
- 验证：固件 cfgtool_test 和 cfgtool_test restore 全部通过；用 C# 测试程序（复用上位机真实的 BuildFrame、Crc16、ConfigBlob 封送）经控制台桥 cfgtool_hex（clr/add/run，控制台一行最多 80 字符）走完整流程，19 项全部通过：连接版本检查、广播、分块读、改配置、分块写、提交、回读逐字节一致、第二路 Modbus 保持不变、非法值被拒并给出 MQTT 段号 0x0108、还原、校时、重启应答、升级被拒。
- 未验证：上位机 WPF 界面本身（没有人点按钮）和真实的 UDP、串口传输（udp_bll、serial_port_bll 还没有迁移，传输层逻辑只在 ConfigLink 里写了，没有跑过）。上位机仓库里有你自己未提交的改动，我的改动和它们混在同一批文件里，没有提交。

## base：DI/DO/脉冲（已完成，已上板验证）

- 硬件（PIN_Define.xlsx）：DI 8 路 PE7~PE14（有效为低电平），DO 4 路 PD11~PD14，AI 8 路。`opt` 里的 32 是软件上限，通道数取 `min(option, 硬件)`。板子的 opt 已设回 8/4/8。
- 不迁移 rtu_s 的 gpio.c、misc.c、watchdog.c：LED、按键、电源脚、硬件看门狗已在板级层。indicator 保留灯的语义（运行灯 LED0、串口灯 LED1、条件灯 LED3）。
- 板级层 board_io（board/ports/board_io）：定长引脚表，上电在 INIT_BOARD_EXPORT 阶段先把 DO 拉低再配输出。业务层 base/io.c 不含 RT-Thread 调用，建线程走 sys/task.c 的 task_create（新增的 RT-Thread 用法，隔离在一个文件里）。
- 旧代码的问题：di_port/do_port 数组没填满的元素是 0，而 GET_PIN(A,0) 是 4G 电源脚，通道越界或 di_num>8 会碰 PA0；digital_action 没有通道检查；DO 恢复判断 `!= 0`，空白 Flash 读出 0xFF 会让 4 路 DO 上电全开。
- DO 掉电保持（do_store）：16 字节记录 {magic, seq, bits, crc} 追加写进 state 分区，写满一个 4KB 扇区（256 条）才擦下一个，残缺或损坏的记录跳过，没有有效记录时全部关断（行为变化）。输出稳定 500ms 才写一条。NONE_HOLD 上电全关；RESTART_HOLD 没有实现，行为同 NONE_HOLD（含义待用户确认）。
- 脉冲计数（pulse）：1ms 采样去抖的纯逻辑，替代每路引脚中断加定时器；边沿指引脚原始电平；32 位计数；去抖时间取 di_cfg.anti_shake_time。擦新扇区时 io 任务会暂停几十毫秒，这段时间的脉冲可能漏计。
- 验证：io_test 36 项通过；J-Link 读寄存器核对引脚模式和输出；擦空 state 分区重启输出全关；用 J-Link 驱动 PE7，5 个 60ms 脉冲计 5，50ms 去抖下 20 个毛刺计 0。10ms 去抖下 J-Link 的 USB 延迟会偶尔超过 10ms，所以毛刺测试要用 50ms。
- 未做：SPI Flash 总线在多线程下是否有锁（DO 记录写和配置提交可能同时访问），没有核实。

## base：AI（已移植，已适配新板 JW02_1V1；换算自测板上通过，数值准确度未验证）

- 硬件（新板 JW02_1V1 第 15 页，见 fix-log 第 41 节）：8 路输入，每路一个 **56Ω 0.10%** 采样电阻（AIN_x 经它下到 GND_AISO 回线），信号经 **GS8554 电压跟随器**（增益 1，无偏置、无分压），再进 **74HC4051** 八选一（S0=PB9、S1=PE0、S2=PE1，Y0=pin13=AIN1 … Y7=pin4=AIN8），到 **CS1237**（SCK=PB3、DATA=PB4）。CS1237 的 REFI 由 **REF3025 供 2.5 V**（REFI 和 REFO 经 0R 都接 AVREF_2V5），所以 `board_ai_init` 传 `REF_OUT_OFF`。RTD 通道选择 PA15。老板的 iDAC、VREF_1V65、AIN_COM 差分前端在新板上都没有了。
- 换算：**只有电流型**。CS1237 差分满量程 ±VREF/(2·PGA) = **±1.25 V**，`V_ADC = I × 56`，电流系数 `2.5×1000/(2×8388607×56) = 2.660922e-6 mA/码值`，满量程码值对应 **22.3214 mA**。20 mA → 1.120 V → 码值 7,516,192；4 mA → 0.224 V → 码值 1,503,238。校准斜率偏移作用在换算后的 mA 上。负值截成 0，带符号码值用 ai_raw_code 取。上位机约定：Modbus 输入寄存器 0~31 是 AI，值×0.001 显示，mode 0 为 mA。
- **电压型本版不做**：原理图上 R337 贴 0R、R338 不贴（14k 分压电阻标 DNP），没有分压网络时 0~10 V 会直接打到 56Ω 上烧掉。`CURRENT_TYPE`/`VOLTAGE_TYPE` 枚举、`ai_cfg.mode` 字段、上位机下拉框都保留，但 `ai_convert` 拒掉电压型、`config` 校验不让提交电压型、`init_ai` 直接返回 -1。以后焊上 R337=110k + R338=14k（同时拆 R226）再实现，系数是 `ADC × 2.5/(2×8388607) × 124/14`。
- 扫描：选通一路、等 **400ms**、读一次，8 路一轮约 3.2 秒，独立任务。原先 500ms 是按老板浮空输入的台阶定的；新板模拟建立只要 0.56 µs（56Ω×10nF），400 ms 是给 Σ-Δ 滤波器留 4 个转换周期（10 Hz，一个周期 100 ms）。CS1237 读超时的通道保留上一次的值并标成无效（read_analog 返回 -3），旧代码当 0。
- 采样率保持 10 Hz，没有采纳"改 1280 Hz"的建议：1280 Hz 下有效位从约 21.5 掉到约 19 位，工频抑制变差；10 Hz 下一轮 3.2 秒对 RTU 够用。
- 以后接 PT100：不是 AI 的一个模式，应做成温度通道（option.temp_num，Modbus 32~47，单位 ℃）。用 iDAC 恒流源、PA15 切换，需要 4 路模拟通道（旧 test_io：vrtd = ai1 - 2*(ai1-ai2) - ai3，R = vrtd/ai4×100），所以要保证 AI 路数加 4×温度路数不超过 8，再用 Callendar-Van Dusen 公式换算。等电压电流跑通并给出硬件细节后单独做。
- CS1237 驱动（cs1237.c 已从原样导入改写，位序列不变）：
  - 板上实测：写配置后约 100ms 第一次就绪；转换周期 100ms；就绪后不读，DOUT 一直保持低电平（600ms 以上）；上电后第一次就绪约 308ms。
  - 旧 read_reg 只等 200µs，12/20 次返回 0，而 0 也是合法的寄存器值。现在等 200ms 并让出 CPU（旧 write_reg 最多空转 2 秒）；init 等 3 秒。接口改为返回 0/-1(超时)/-2(参数)，数据走指针，read_adc 做符号扩展。
  - 每个时钟脉冲高电平期间关中断（SCLK 高电平超过约 100µs 芯片会掉电，这一条是凭记忆，没有核对数据手册）。cs1237_init 写后读回比较，读回不一致或超时则 init_ai 不启动任务。
  - 选通后等待时间：老板实测浮空输入下满量程到零的台阶要 400 ms 才稳定（300ms 时仍差 6.6 万码），新板前端时间常数小，400 ms 主要留给滤波器。
- 验证（老板 JW02）：ai_test 14 项通过；J-Link 读 GPIO 寄存器核对 8 个通道的地址线；暂停任务后扫两遍，两遍一致；通过上位机协议切换 mode 并提交，同一个饱和码值电流型 40.160mA、电压型 10.000V；100 次读寄存器全部成功。**这些数字是老板 249Ω/1.65V 的，新板换了 56Ω/2.5V，要重新验。**
- 验证（新板，2026-12-08）：**`ai_test` 16 项板上 ALL PASS**（满量程 22.3214 mA、20 mA 码值 7516192、4 mA 码值 1503238、12 mA 码值 4509715、单码值 2.660922e-6 mA、电压型被拒绝且不改写出参、负值截 0、通道越界、通道数上限）。`ai_test status`：`mode current (mA)`、通道 8/8、`adc config register 0x40 (expect 0x40)`、首次数就绪 308 ms、init 615 ms；`ai0`/`ai1` 满量程码 8388607（未接信号饱和），`ai2`~`ai7` 码值 -683~-727（换算 0.000 mA）。`ps` 里 `ai` 线程在跑。换算用例的期望值另按 float32 单精度在本机逐个复核过，与代码一致。
- 未验证（新板）：数值准确度（没有标准信号源）、REFI 脚实测是否真 2.5 V（REFO 若还输出会拉偏）、56Ω 实际贴片值、12 mA 标准源单点比对、通道号与端子 AIN_01~AIN_08 的对应、端子第 9 脚 AIN_COM 的实际接法、拔掉 CS1237 时 init 是否报错。ai_test 里的 sel/release、reg、ai_scan 是诊断命令。
- 已决定暂不做：硬件通道数的运行时配置（BOARD_*_NUM 是硬件能力上限，不是默认值；option_default 的 8/4/8 仍是魔数，以后改为取硬件能力，并把 option 和硬件能力加进上位机协议）。

## UDP 配置通道和 e0 网络参数（已完成，已上板和上位机联调）

- `applications/net/net_if.c`：开机把 `network_cfg` 应用到 e0（rtu_s 里这是 base/eth.c 的 init_eth，没有迁移，所以之前上位机改的 IP 重启后不会生效）。DHCP 或"关 DHCP 加静态 IP、掩码、网关、DNS"；四项地址先全部解析，任何一项不合法都不改 e0。`net_if_get_ip` 给广播应答用。用 netdev 自带的地址函数（`netdev_ip4addr_aton/ntoa_r`），`ip_addr_t` 来自 `netdev_ipaddr.h`，不是 lwIP 的，不要再包含 `lwip/ip4_addr.h`，会重复定义。
- `applications/net/udp/udp_m.c`：UDP 封装，绑定 INADDR_ANY 并打开广播。函数必须叫 `udp_m_*`，`udp_send`、`udp_recv` 会和 lwIP 的 `udp.o` 链接冲突。业务层只拿到句柄和对端地址。
- `applications/bll/udp_bll.c`：监听 2025 端口，一包一应答。静态缓冲，socket 出错关闭重开并等 2 秒；RESTART、RESTORE_DEFAULT 执行成功（应答 STATUS 为 0）才复位，发完应答等 200ms 后通过 sys_reset 复位。
- 旧代码的问题：用 uint16_t 接 handle_config_tool 的返回值，负数变成 65535 会把内存发到网络上；发完立刻复位；recvfrom 出错空转；每包 malloc 不判空；socket 只绑开机时 e0 的 IP。
- 决定：绑 INADDR_ANY；恢复默认后设备复位（上位机恢复默认后不再自动重读，提示设备正在重启）；调试期板子 IP 设为 192.168.1.30（默认配置仍是 192.168.1.100，调试 IP 靠上位机协议写进 Flash）。
- 验证：e0 为 `DHCP_DISABLE`、静态 192.168.1.100；用上位机真实的 `NetComm.BroadCast` 和 `ConfigLink` 经以太网走完整流程 17 项通过（广播搜索、连接、版本检查、分块读、错误请求回错误应答、CRC 错无应答、校时、改 IP 复位后回到新地址、恢复默认后自动复位回默认 IP）；500 次单播和 20 次广播全部应答，堆不变。
- 电脑有以太网口和无线网卡同在 192.168.1.x 时，路由度量相同，发往板子的包可能从无线出去。测试时用以太网地址作源地址（ping -S；`ConfigLink.OpenNet` 增加了可选的本机地址参数）。
- 直连电脑、没有 DHCP 服务器时，打开 DHCP 的板子没有 IP，所以现场默认配置用静态 IP。
- 未验证：上位机 WPF 界面本身（没有人点按钮）、串口配置通道、4G 方向不会收到配置包（运营商一般不给入站连接，没有实测）。

## 待核实

- 已确认：MCU 侧 32.768kHz 晶振已焊接，片内 RTC 用 LSE 走时正常（2026-11-24 板上验证）。
- IP101 状态寄存器 30 的位定义。
- Legacy ETH 编译是否通过。
- DMA 流是否冲突（UART1/2/4 开 DMA 时对照 dma_config.h）。
- 已确认：外部 Flash JEDEC ID 为 EF 40 17（Winbond W25Q64，8MB）。

## packages 补丁登记

- `patches/at_device_ec200x_apn.patch`：改 `packages/at_device-latest/class/ec200x/at_device_ec200x.c`，在激活数据通道之前发应用提供的 APN 设置命令。改动位于 packages 里，`pkgs --update` 会覆盖，要重新打补丁，见 `docs/packages.lock.md`。
