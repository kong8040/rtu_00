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
| 配置存储 | 放外部 Flash 的 cfg 分区，整块 config_blob_t 加头部和 CRC，单份（原来的 12 个 512 字节槽已废弃），A/B 双份留到 bootloader 阶段。详见「配置模块」 |
| 片内 Flash | boot 64KB（S0-S3），app 从 0x08010000 开始。调试期保留切回 0x08000000 的开关 |
| 时间 | 业务层只用 sys_time_get/set，运行中读片内 RTC，DS1302 只在开机和校时时访问。详见「时间接口」 |
| 电源脚 | PA0（4G 电源）和 PA3（VCC_3V3_EN）都是高有效 |
| 看门狗 | PB1 接 SP706R，超时 1.6s。已删除 USE_HARD_WATCHDOG 宏，开机即由硬定时器喂狗，调试期物理断开 WDI，上线前恢复 |
| 配置和升级通道 | UDP 和串口都支持 |
| 以太网 | HAL Legacy ETH 加 5.3.0 自带 drv_eth.c，IP101，PHY 复位 PC13 |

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

- net_probe 命令（board/ports/net_probe/）：net_probe <网卡名> [主机] [端口]，临时把指定网卡设为默认网卡，解析域名并创建 TCP socket，立刻恢复默认网卡，再打印 socket 所在网卡并尝试 connect。
- 已验证 ec800：域名经 4G 的 DNS 解析，默认网卡恢复为 e0 后 socket 仍留在 ec800 上，connect 成功。
- 已验证 e0：设静态 IP 后连接电脑上监听的端口成功。
- 结论：默认网卡固定为 e0，只在创建连接的瞬间临时切换，socket 会记住所属网卡，之后的 connect、收发不再看默认网卡。DNS 解析和 socket 创建都跟默认网卡走，所以切换期间要用互斥锁保护。
- 待办 1：AT+QICLOSE 超时警告。现象是 [W/at.clnt] execute command (AT+QICLOSE=0) timeout (300 ticks)。原因是 packages/at_device-latest/class/ec200x/at_socket_ec200x.c 的 ec200x_socket_close() 给该指令只设了 300ms 的响应超时。板子侧 at_closesocket 失败时仍会释放本地 socket 槽位，模块侧是否残留连接、5 个 socket 是否会被占满还没有实测。以后需要时先连续执行 6 次以上 net_probe ec800 观察，确认占满再把超时改为 3 秒左右。改动在 packages/ 里，要做成补丁并登记。
- 待办 2：外网出口。配置里加一个通用的外网出口选项，默认 4G，可改为网口，只管 MQTT 和以后扩展的上行协议，其他功能固定走 e0。做法是连接时在互斥锁保护下临时把默认网卡设为所选出口，解析域名并创建 socket 后立刻恢复为 e0。需要关闭 NETDEV_USING_AUTO_DEFAULT，让默认网卡一直是 e0。不做自动切换，出口不可用时由 MQTT 重连逻辑重试。物联网专用卡和通用卡都要支持，专用卡的 APN 在迁移 apn_cfg 时接上，具体 AT 指令还没核对。

## 配置模块（已完成，已上板验证）

- 文件：applications/config/config.c/h（类型、默认值、校验、暂存区）、config_store.c/h（带头部和 CRC 的整块存储，只依赖 FAL）、config_test.c（cfg_test、cfg_init、cfg_opt 命令）。config_tool.c/h 仍是 rtu_s 原样代码，不参与编译。
- 存储：cfg 分区放 config_blob_t（4868 字节），头部 cfg_header_t{magic, ver, len, seq, crc} 在最前，写入顺序为擦除、写负载、最后写头部，写后读回校验 CRC。断电最坏结果是头部无效，下次开机回到默认值，不会读到垃圾。只擦需要的扇区（原代码在 8KB 的 opt 分区里擦 16KB，FAL 会拒绝）。
- opt 分区放 option_t（9 字节，DI/DO/AI/串口路数，上限 32），用 cfg_opt 设置，不随「恢复默认」丢失。first_run_flag 去掉。
- 开机 config_init()：opt 和 cfg 各自加载，空白、CRC 错、版本不符就恢复默认并写回。main 总是先调用它。
- 配置重启后生效。上位机读写暂存区，commit 时校验并写 Flash，不改运行中的配置，因此不需要锁，也没有改 sys/。
- 结构体大小用 CFG_STATIC_ASSERT 锁住，修改字段要同时改 CFG_VER 和上位机 DAL/ConfigData.cs。
- 上位机协议（待重写 config_tool.c）：GET_CFG_INFO 返回 ver 和 len，READ_CFG(offset, n)，WRITE_CFG(offset, n, data) 写暂存区，COMMIT_CFG 校验并持久化。固件不认识字段，上位机拼成一个结构体 Marshal。上位机先比较 ver，不一致就提示版本不匹配。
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
- config_tool.c 里原来调用 ds1302_get_time/set_time 的地方，重写时改成 sys_time_get/set。

## data_pool 设计建议（待用户确认，尚未改代码）

rtu_s 的 data_pool 是扁平的「字符串 key → data_t 指针」hashmap，key 格式为 `通道.device_id.addr.reg_type[.bit]`（十六进制）。ch_key[ch].key[dev][reg] 只是预先生成好的 key 缓存，上传时用来遍历，真正的层级信息在配置 mb_serial_cfg[ch].master.registers[reg] 里。已核对的事实：
- 写入方：每个通道一个轮询线程，storage_proto_data → set_data_to_pool。读取方：MQTT 线程，things_cloud 遍历配置，get_data_from_pool，status<=0 的点跳过。
- protocol.read 成功返回 1，失败返回负数（-1 超时类，-5 起为长度和校验类，再叠加偏移），所以 status>0 才表示值有效；set_data_to_pool 在 status<=0 时保留旧值，只更新 status 和 time。
- 点位集合只在开机时由配置建立，运行期不增删；而配置又是重启后才生效，所以结构在运行期不会变化。

建议做法（按推荐程度）：
1. **推荐：点位表。** 开机时按配置建一个静态数组 `point[]`（上限 MAX_SERIAL_PORT_NUM × MAX_REG_NUM = 80，每点约 80 字节，不用 malloc），每点存 key、tag、通道、设备 id、数据类型、ratio 和一份 data_t。轮询线程按下标写入，上传按配置顺序遍历数组，不需要任何字符串查找，也就不需要 ch_key。按 key 查找（下发时按 tag 找点、调试）用开机时建好的只读排序索引做二分或一个只读 hashmap，建好后不再修改，查找不用加锁。MQTT「按设备上传」靠点位按（通道、设备）连续排列，给出区间或带过滤的遍历接口。好处：无堆、无 key 生命周期问题、地址固定、确定性好，直接解决旧代码里 ch_key 的 malloc/free、重复 key、free 未初始化指针等问题。
2. 备选：保持 rtu_s 结构（hashmap + 互斥锁），只修 bug。可行，但上传仍要一套 ch_key 之类的外部索引，key 所有权要人工保证。
3. 不建议：继续使用 third/map_port（rtu_s 里没有调用点，设计不贴合这个场景）。

不论哪种，都要做的修复：
- 先判 hashmap_get/查找结果再 memcpy（rtu_s 在 get_data_from_pool 里先 memcpy，key 不存在时从 NULL 拷贝）；
- 查重和插入在同一临界区；
- 字符串拷贝必须带长度（STRING_TYPE 的 str 只有 10 字节，rtu_s 的 storage_proto_data 把 proto_data->num 字节拷进 str[10]，最大可到 128，是越界写，protocol 迁移时修）；
- 点的 insert 失败要返回错误码，旧代码永远返回 0；
- 销毁函数不要释放未初始化的指针。

锁：
- 值的读写要保持一致（status、值、时间一起），写入方和读取方不在同一线程，需要一把锁。沿用 sys/mutex.h 里已有的 DATA_POOL_MUTEX（RT-Thread 封装在 sys/ 内，业务层不直接依赖）。
- 临界区只做 memcpy，不做 IO、不打日志、不做 cJSON 分配。上传时先在锁内把要上传的点拷贝成局部快照，再在锁外组 JSON，避免 MQTT 线程拖住轮询线程。
- 时间戳由写入方传入（或统一取 sys_time），data_pool 自己不调用 time()。

待你确认：
1. 采用点位表（推荐）还是保留 hashmap；
2. 去掉 ch_key（建议去掉）；
3. 时间戳由调用方传入，还是 data_pool 内部取 sys_time；
4. 上传是否需要「数据过期」判断（轮询线程挂了时 status 一直是 1，需要用 time 判断超时）。

## 待核实

- 已确认：MCU 侧 32.768kHz 晶振已焊接，片内 RTC 用 LSE 走时正常（2026-11-24 板上验证）。
- IP101 状态寄存器 30 的位定义。
- Legacy ETH 编译是否通过。
- DMA 流是否冲突（UART1/2/4 开 DMA 时对照 dma_config.h）。
- 已确认：外部 Flash JEDEC ID 为 EF 40 17（Winbond W25Q64，8MB）。
