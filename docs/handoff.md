# 会话交接文档

日期 2026-12-04（上一版 2026-12-03、2026-11-26，第 0 节「本次会话」之后的内容见下面「2026-12-02~03 新增」）。新会话先读本文件，再按需看另外两份文档：

- **docs/fix-log.md**：问题 → 修改 → 验证的完整台账，**之后每改一项都必须在那里补一条**（这是用户的硬性要求）。
- **docs/porting-notes.md**：设计决策、环境、各模块的详细记录。

## 0. 工作区状态（交接时）

- 固件仓库 `D:/code/rtu/project`（git，分支 master）。
- **本次会话已完成并提交**：
  - 36f8b2a、cb60f01、f441172、d62e24a：Modbus 从站 + TCP 服务重写，含以太网驱动死循环修复，Modbus TCP 已上板验证。
  - 7331067、77f738e：串口业务线程重写并接入 main（Modbus RTU 从站 + 上位机配置口），配置口已上板验证，Modbus RTU 未上板（UART2 没接线）。
  - f88aee3、6b6b7bf：空闲任务 `bll/idle_bll`、软件看门狗 `base/soft_wdg`、按键长按 5 秒恢复默认、定时重启（改用 `sys_time_get`），已上板验证，**长按 5 秒恢复默认未验证**（需要手按，且会写 Flash）。详见 fix-log 第 15 节。
- **工作区没有未提交的代码改动**，本文件 `docs/handoff.md` 已单独提交（文档提交，不含代码）。
- `applications/base/serial_port.h`：`CFG_PORT_SHARE_CONSOLE` 现在是 1（开机默认控制台）；运行中按一下按键就能在配置口和控制台之间切，串口测试不用再改这个宏（第 34 节）。
- 生成文件不入库：`project.uvoptx`、`project.uvprojx`、`rtthread.bin`、`JLinkLog.txt`、`*.bak`、`build/`、`rt-thread/`、`packages/`。
- 上位机 `D:/code/rtu/Tool` 是独立 git 仓库，**2026-12-04 已按模块提交**：通信层 32 位寄存器（`d77ee3b`）、寄存器表 32 位布局（`2b108c8`）、IO 状态显示（`1ec90ad`）、`RESTART_HOLD` 文字和选项（`ba956e2`）、Modbus 地址表（`bc4502b`）、系统页「同步时间」按钮（`081e3a1`）、IO 状态页左边距（`77d8687`）。`ConfigBlob` 实际 6824 字节，与固件断言一致。**条件控制页按用户决定不做**。**未验证**：Modbus TCP 主站真实联调（需要一台对端从站）、界面按钮实机操作。
- 备份分支 `backup-1123`（指向 89ea233）：保存被撤销的 map_port 重写和 data_pool 原样导入，确定不要了可删。

### 0.1 2026-12-02~03 新增（均已提交，工作区干净）

- **Modbus TCP 主站**（第 18 节，978af3a、f7a3bb3 等）：`protocol/modbus/mb_master`（纯逻辑）、`net/tcp/tcp_client`、`bll/mb_master_bll`；本机从站板上验证。
- **内存优化**（第 19 节，2309825）：`link.sct` 加 `RW_IRAM2`（CCM 64KB），部分应用静态数据和 `task_create` 的任务栈（`sys/task.c` 24KB 栈区，`ccm_info` 命令）放进 CCM；堆空闲 9KB → 43KB。**CCM 不能被 DMA 访问，串口相关目标文件和 lwIP、以太网缓冲不要放进去。**
- **数据池上传**（第 20 节，8981986）：主站点位按 tag 放进 MQTT 上行包；变化上传带数据池摘要。
- **DO 的 `RESTART_HOLD`**（第 21 节，b6cd1d1）：和 `HOLD` 一样，任何上电恢复。
- **网络出口**（第 22 节，db4bb52）：`net/net_egress`，默认网卡固定 e0，MQTT 建连时临时切到 `system_cfg.netdev_default` 选的出口；`soft_wdg_allow` 放宽建连时的看门狗；关了 `NETDEV_USING_AUTO_DEFAULT`。
- **掉电检测**（第 23 节，479b910）：`board_vin_mv` + `base/power`，只检测和日志。
- **lwIP PBUF 池** 16 → 12 个（第 24 节，0c48139）。
- **串口 Modbus 主站**（第 25、26 节，c004a16、b89b5e1）：`bll/mb_serial_master_bll`（一个任务轮流处理所有主站模式业务口，数据池 key 为 `<通道>.<设备号>.<地址>.<功能码>`，TCP 主站通道 0、串口 `1+端口号`）、`mb_master` 补了 RTU 组包解析、`things_set_ext_handler` 改成最多 3 个回调（**两个主站的 tag 要唯一**）。**只在控制台串口上验证过**：`board/ports/board_uart.c` 的 `BOARD_TEST_BIZ_ON_CONSOLE`（默认 0，提交必须是 0）为 1 时业务口 0 映射到 UART1（COM7），这时 shell 不可用。测试工具在 `D:/code/rtu/mqtt_tools/rtu_serial/`：`rtu_suite.ps1`（RTU 从站 38 项）、`rtu_slave_sim.ps1`（电脑端模拟 RTU 从站，可注入异常码/延迟/坏 CRC/不应答/站号偏移）、`mkmaster.py`（生成 J-Link 往 RAM 写主站配置的脚本）。PowerShell 5 脚本要存成带 BOM 的 UTF-8；`[byte] -shl 8` 会溢出成 0，要先转 `[int]`；结束脚本别按命令行匹配（会杀到自己的 bash）。
- **2026-12-04 新增**（均已提交）：
  - 串口透传、`MBRTU_TO_TCP` 枚举删除，校验模式上限收到主站（第 27 节）。
  - 从站 `response_delay` 应答延时（第 28 节）。
  - 4G 专用卡 APN：`apn_cfg` 非空才发 `AT+QICSGP`，改的是 packages，补丁 `patches/at_device_ec200x_apn.patch`，**`pkgs --update` 后要重新 `git apply`**（第 29 节）。
  - **NTP 校时**（第 30 节）：开机联网后校一次，`ntp_test [服务器]` 命令；**经 4G 走模块自带的 `AT+QNTP`**（at_device 的 AT 套接字层经 4G 收不到 UDP 应答，原因没查清，**所以 4G 上除 NTP 外的真实数据收发都没验证过**），经以太网走 UDP SNTP；模块上报的 `+QNTP` 时间数值是 UTC；设备固定东八区；`sys/task` 新增 `task_create_temp`（会退出的短任务栈放主堆，常驻任务才放 CCM）。
  - **条件控制线程第一版关闭**（`main.c` 的 `ENABLE_CONDITION_CONTROL` 默认 0，代码和配置保留；第 31 节），关闭前补验证了小于阈值、跟随、取反、同路覆盖、通道越界。
  - 长按 5 秒恢复默认已验证（第 32 节）。**测这个会清掉调试 IP**，用 `D:/code/rtu/mqtt_tools/rtu_serial/setip.py <当前IP> <新IP>`（UDP 配置通道：连接、读写偏移 97、提交、重启）写回；电脑上 192.168.1.100 有别的设备的静态 ARP 条目（TTL=64），排查 IP 时看 TTL（板子是 255）。
  - **自测命令总开关 `ENABLE_SELF_TEST`**（第 33 节）：`rtconfig.h` 里默认 1；发布版设 0 时所有 `*_test.c` 和 `ntp_test` 编译成空，实测省 51,884 字节（约 50.7KB）Flash。板级调试命令（`board_*`、`cell_at`、`ccm_info`）不受影响。
  - **按键短按切换配置口/控制台**（第 34 节）：短按（0.25~4.75 秒）切 UART1 的角色，切到配置口后控制台和日志全静默、运行灯常亮，再短按切回；长按 5 秒仍是恢复默认。实现要点：控制台和 shell 先一起挂到空设备 `nullcon`（`board/ports/board_console.c`），再按配置口参数打开 uart1，**顺序不能反**；串口任务和切换动作用互斥量互斥。
  - 测试辅助脚本在 `D:/code/rtu/mqtt_tools/`：`rtu_serial/`（RTU 从站/模拟器、条件控制驱动 DI 的 `mkcond.py`、按键模拟 `key.jlink`、`setip.py`、配置口串口测试 `cfg_frame.ps1`/`cfg_read.ps1`）、`fake_ntp.py`（本机假 NTP 服务器，可注入坏应答）。
- 板子当前调试 IP 是 **192.168.1.235**（见 memory `debug-ip-235`）；控制台 **COM7**（Xshell 开着会占用）；**COM3** 是接在 RS485 端子上的 USB 转 485，UART2 接收正常、发送到电脑不通（2026-12-04 复测，见第 5 节第 11 条和 fix-log 第 35 节）。
- **J-Link 往 RAM 写配置的坑**：不能用 `loadbin` 写 CCM（0x10000000 起）——会复位板子、配置丢失，改用逐字 `w4`；等断点用 `waithalt <毫秒>`，不要 `sleep` 干等（停太久软件看门狗会复位）；新增源文件后要 `scons --target=mdk5` 再 `remove_c99.py`；**`rtconfig.h` 里不能写中文注释**（scons 用 gbk 读它会报 UnicodeDecodeError）。
- 本机测试工具在仓库外：`D:/code/rtu/mqtt_tools/mini_broker.py`（MQTT broker）、`mini_mb_slave.py`（Modbus TCP 从站，可注入异常）；`build/mbtcp_test.py`、`build/mbtcp_stress.py` 是 Modbus TCP 功能和连接压测（里面的板子 IP 要改成 192.168.1.235）。

## 0.5 目录分层（2026-11-25 整理完成，新代码必须遵守）

原则：**碰硬件的都在 board，对操作系统的封装在 sys，base 只放纯逻辑，net 放基于 socket 的协议和工具**。业务层不出现具体芯片名。

| 目录 | 内容 |
|---|---|
| `board/ports/` | board_io（DI/DO）、board_ai（CD4051 选通 + CS1237）、board_rtc（片内时钟、DS1302、统一接口 `board_rtc.h`）、board_gpio、board_wdt、board_adc、board_uart、ext_flash、cellular、phy_reset |
| `applications/sys/` | task、mutex、delay_m、sys_tick、event、msg_queue、sys_reset，以及业务时间接口 sys_time |
| `applications/base/` | io、pulse、do_store、indicator、ai、serial_port（只调 board 和 sys） |
| `applications/net/` | net_if（e0 地址）、udp（`udp_m_*`）、tcp（tcp_server）、mqtt（coreMQTT 传输层）、net_probe |
| `applications/protocol/` | modbus（mb_slave PDU 核心、mb_frame RTU/TCP 帧层） |
| `applications/bll/` | udp_bll、mb_slave_bll、tcp_server_bll、serial_port_bll、idle_bll（都已接入 main） |
| `applications/` 其余 | config、data_pool、common、third |

接口约定：时间走 `sys_time` → `board_rtc.h`；模拟量走 `ai` → `board_ai.h`（选通、500ms 稳定、读一次都在板级层）；串口走 `serial_port` → `board_uart.h`。板级层把芯片自己的返回码映射成统一错误码。

## 1. 项目与环境

- 目标：RTU 固件，STM32F407VE，RT-Thread 5.3.0，BSP stm32f407-lckfb-skystar，Keil MDK（armclang V6.23）。
- 旧代码只参考 `D:/code/rtu/rtu_s`（只读）。`D:/code/rtu/p/applications` 不再参考。上位机 `D:/code/rtu/Tool`（C# WPF，.NET Framework 4.7.2）。原理图 `D:/code/rtu/hardware`（JW02_Sch.pdf、PIN_Define.xlsx；PDF 没有 poppler，可以用 `pdftotext -layout` 提取文字）。
- Env：`D:/soft/env-windows-v2.0.0/env-windows/.venv/Scripts`（scons、python）。J-Link：`D:/Program Files/SEGGER/JLink_V976`。Keil：`D:/Program Files/Keil_v5/core/UV4/UV4.exe`，armclang 在 `core/ARM/ARMCLANG/bin`。
- **控制台串口 COM7，115200（2026-12-02 起；之前是 COM6）**（UART1，CH340）。端口号会随 USB 重插变化。`CFG_PORT_SHARE_CONSOLE = 1` 时 UART1 留给控制台，上位机配置口暂时不能用串口，走 UDP。
- **网络**：板子用网线直连电脑的以太网口。电脑以太网口有 192.168.1.208（另外还有 192.168.0.208、192.168.8.208），无线网卡 192.168.1.162 也在同一网段，路由度量相同——发往板子的包可能从无线出去，测试时要以太网地址作源地址（`ping -S 192.168.1.208`；Python 测试脚本要 `sock.bind(('192.168.1.208', 0))`）。板子**当前调试 IP 192.168.1.30**（通过上位机协议写进 Flash），默认配置仍是 192.168.1.100。
- 构建：新增/删除源文件后 `scons --target=mdk5` → `python -I remove_c99.py project.uvprojx` → `UV4.exe -r project.uvprojx -j0 -o 日志`；只改已有文件直接 `UV4.exe -r`。**生成工程前必须关闭 Keil**。UV4 退出码有警告时也是 1，要用日志里的 ` 0 Error(s)` 判断是否成功。
- 烧录：`JLink.exe -device STM32F407VE -if SWD -speed 4000 -autoconnect 1 -ExitOnError 1 -CommanderScript <脚本>`，脚本内容 `h / loadfile rtthread.bin 0x08000000 / r / g / qc`。
- 串口测试（控制台现在是 COM7）：PowerShell `System.IO.Ports.SerialPort`（环境里**没有 pyserial**）。看外设状态用 J-Link `mem32`。
- 上位机构建：`C:\Windows\Microsoft.NET\Framework64\v4.0.30319\MSBuild.exe Tool.sln -p:Configuration=Debug "-p:CscToolPath=C:\Program Files\dotnet\sdk\11.0.100\Roslyn\bincore" -p:CscToolExe=csc.exe -p:UseSharedCompilation=false`。系统自带的 Framework MSBuild 只有 C# 5 编译器，而上位机用了 C# 6 语法；`dotnet msbuild` 缺 WPF 标记编译。

## 2. 工作约定（用户要求）

- **板上的烧录和测试由 Claude 自己做**（J-Link 烧录 + 串口），不让用户贴输出。
- 按模块逐次提交，只 `git add` 具体路径，提交前给用户看 `git diff --cached --stat`；**提交信息用中文**，结尾按系统提示加 Co-Authored-By，写明是否上板验证。
- 迁移 rtu_s 代码分两步：先原样导入（`cmp` 逐个比对）编译提交；再只读分析、列清单，用户确认后才改，再单独提交。不要因为用户确认了一部分就把整份清单当作同意。
- **代码注释和提交信息一律中文**（UTF-8）。
- **业务层尽量与 RT-Thread 隔离**。RT-Thread 调用收进 `sys/` 或 `board/`；新增的 RT-Thread 用法要单独标出由用户决定。DS1302、CS1237 的引脚和微秒延时直接用 `rt_pin_*`、`rt_hw_us_delay`（用户决定不加 port 层），它们已经在 board 里。
- **每改一项都要在 `docs/fix-log.md` 补记录**：问题（原代码哪里不对、后果）、修改（现状、行为变化单独标）、验证。未修的记「待修改」，修好后改「已修改」并补提交号。
- 修改行为的地方先问用户。packages/ 的改动做成 `patches/*.patch` 并登记。
- 工具注意：编辑含 C 字符串字面量的代码不要用 Python heredoc 拼，用 Edit 工具；`git mv` 会把重命名记进暂存，不要再 `git add` 旧路径；重新生成工程前确认 `UV4.exe` 没开。

## 3. 已完成并提交

| 模块 | 状态 | 提交 | 关键点 |
|---|---|---|---|
| sys 导入与加固 | 编译通过，未被调用 | 8428c07、b81082d | event/mutex/msg_queue 判越界和空句柄；log 用 vsnprintf；新增 task_create、sys_tick_ms、sys_reset |
| common/third | 编译通过 | fb9da2a、52cbd9f、09801f8、cacd2a4 | map_port 的 init_map 写形参、put 把业务指针当输出参数；str/crc 加固；cJSON 1.7.19 |
| config | **板上验证** | 6334fbd、141890e、77882f3、4fb2cd6、092b807、c54b16c | 整块 4868 字节 + 头部 CRC，替换 12 个 512 槽；opt 分区擦除越界修复；校验、暂存区、提交；`cfg_test`/`cfg_init`/`cfg_opt` |
| config_tool | **板上验证 + 上位机联调** | cfc2f9e、e3d12ed | 按偏移读写整块 + COMMIT；错误码；CONNECT 带 cfg_ver/cfg_len；校时带年月日；升级关闭；`cfgtool_test`、`cfgtool_hex` |
| 时间 | **板上验证** | f7d9a62、887c5e6、0b49519、c43f2b6、8fbeca5 | DS1302 突发读写/校验；片内 RTC 打开设备、绕开时区；`time_test` |
| main | **板上验证** | da60511 | config_init → sys_time_init → init_io → init_ai → net_if_init → init_udp_bll，心跳灯 LED0 |
| data_pool | **板上验证**（尚未接入 main） | 52dfb50、77df83d、fc7e340 | 按需点 + 惰性 hashmap + 句柄 + 锁 + 快照遍历 + 120 秒过期；去掉 ch_key；`pool_test` 全部通过 |
| IO | **板上验证** | ef5d290、ba1bd70、285d49a | 板级定长表（不再碰 PA0）；DO 追加记录 + 空白全关；1ms 采样脉冲计数（32 位）；`io_test` 全部通过 |
| AI | **通信和换算验证，数值准确度未验证** | b4e3133、41d8cd4、663d47a、7ccc555 | 电流/电压按 mode 换算；CS1237 等就绪 200ms、关中断保护、写后读回；`ai_test` 全部通过 |
| 串口 | **部分验证**（UART2 回环未测） | c194de5、7151d19 | board_uart + serial_port 重写，修复缓冲溢出和配置槽位覆盖；`serial_test` |
| UDP + e0 | **板上 + 上位机联调** | eab2ea8、ddf99ef | net_if 应用 network_cfg；udp_m 绑 INADDR_ANY、`udp_m_*` 前缀；udp_bll 修负长度、复位时序、空转；17 项联调 + 500 次单播 |
| 目录分层 | **板上验证** | c8f1668、bbc9ff9、538bb7f、0cce971 | 驱动进 board，mqtt/net_probe 进 net |
| **Modbus 从站 + TCP 服务** | **Modbus TCP 板上验证；RTU 帧层只验证编译** | 36f8b2a、cb60f01、f441172、d62e24a | 见 fix-log 第 12 节。PDU 核心 + 数据源回调 + 补 0x0F + RTU 站号过滤 + TCP MBAP 分帧；tcp_server 单任务 `SO_RCVTIMEO` 轮询（不用 select）；修复 `drv_eth.c` 等锁死循环；`RT_LWIP_TCP_PCB_NUM` 调到 8；接入 main |
| **串口业务线程** | **配置口板上验证；Modbus RTU 未上板** | 7331067、77f738e | 见 fix-log 10.5。单任务，业务口跑 Modbus RTU 从站（按站号过滤，广播不应答），配置口只处理 `#…*` 帧；静态缓冲，去掉 malloc |
| **Modbus TCP 主站、数据池上传** | **本机从站/broker 板上验证** | 见 0.1 | fix-log 第 18、20 节 |
| **CCM 内存优化、PBUF 池缩小** | **板上验证** | 2309825、0c48139 | fix-log 第 19、24 节 |
| **网络出口、掉电检测、RESTART_HOLD** | **板上验证；4G 真实 MQTT、真实 VIN 电压未验证** | db4bb52、479b910、b6cd1d1 | fix-log 第 21~23 节 |
| **空闲任务 + 软件看门狗** | **板上验证；长按 5 秒恢复默认未验证** | f88aee3、6b6b7bf | 见 fix-log 第 15 节。`base/soft_wdg`（任务注册、每圈上报、10 秒超时复位）+ `bll/idle_bll`（250ms 一圈，软件狗正常才喂硬件狗，运行灯 1Hz，长按 5 秒恢复默认，定时重启改用 `sys_time_get` 且要求 `enable_restart`）；udp、tcp_srv、serial 三个任务已接入上报 |

### 3.1 新板的硬件（来自 PIN_Define.xlsx）

- DI 8 路 PE7~PE14（有效低电平）；DO 4 路 PD11~PD14；AI 8 路（CD4051 选通 PB9/PE0/PE1，CS1237 SCK=PB3、DATA=PB4，RTD 选择 PA15）。
- `opt` 里的 32 是软件上限，通道数取 `min(option, 硬件)`。板子当前 opt 为 **8/4/8/1**。
- 板上当前状态（交接时）：`di_cfg` 已恢复默认（`pulse_mode = 0`、`anti_shake = 10`、下降沿），DO 输出全关，`state` 分区在 io_test 中被测试过、当前没有有效记录，所以下次开机会保持全关；调试 IP 192.168.1.30（Flash 里），默认配置 192.168.1.100。
- FAL 分区：opt 0x000000 8KB，cfg 0x002000 16KB，state 0x010000 64KB，log 0x020000 128KB，download 0x100000 512KB，backup 0x180000 512KB，other 0x200000 1MB。

### 3.2 板上命令

`cfg_test [commit]`、`cfg_init [wipe|corrupt]`、`cfg_opt [di do ai [serial]]`、`time_test [init|raw|stress|set Y M D h m s]`、`io_test [status|do ch v]`、`ai_test [status|reg n|sel ch|release]`、`ai_scan`、`pool_test`、`cfgtool_test [restore]`、`cfgtool_hex clr|add <hex>|run`、`serial_test [init|loop|port1|all]`、`net_probe`、`mqtt_test`、`cell_at`、`ext_flash_info`、`board_io`、`board_adc`、`board_wdt`、`board_led`、`board_key`、`board_lte`。

## 4. 板上验证状态

**已验证**：串口、外部 Flash（Winbond 8MB）、LED/按键、ADC 读数链路、片内 RTC、看门狗喂狗路径、以太网（静态 IP ping、长 ping、大包、插拔）、4G（注册、拿 IP、ping、net_probe）、config（cfg_test、wipe/corrupt/重启、opt 持久化）、时间（DS1302 1000 次突发读、闰日、复位同步）、main 开机流程、IO（边界、DO 保持、空白全关、脉冲）、AI（CS1237 通信、通道选通、电流/电压换算）、UDP 配置通道（广播搜索、连接、分块读写、提交、改 IP、恢复默认、500 次单播）、目录分层后行为不变、**Modbus TCP（本次：37 项功能测试 + 连续 8 轮 + 300 次快速连接压测，含粘包/拆包/异常码/连接数上限/非法协议标识关闭连接）**、**配置口串口帧（本次：广播/连接/读配置/坏 CRC 不应答/Modbus 帧不应答/截断帧不应答，共 6 项 + 400 次连续连接）**、**空闲任务和软件看门狗（f88aee3：任务列表、三个任务注册并每圈上报、udp 超时触发复位、定时重启、运行灯 1Hz、WDI 引脚翻转）**。

**未验证**：DS1302 备用电池断电保持；AI 数值准确度（本次 TCP 测试读到 AI0、AI1 满量程码 40160，其余 0，与接线有关，未核对）、拔掉 CS1237 的报错、通道与端子对应；UART2 回环、**Modbus RTU 从站上板（UART2 未接电脑，本次只验证编译）**、超长帧丢弃、上位机串口配置口；coreMQTT 实际连 broker；`board_wdt 0` 后 1.6s 复位（物理 WDI 状态未复核）；上位机 WPF 界面按钮本身。

## 5. 待确认 / 待决定

范围决定（用户，2026-12-03，详见 memory `scope-decisions-1203`；2026-12-04 补充：条件控制第一版关闭线程、NTP 校时做、APN 做、应答延时做、透传枚举已删）：
- **不做**：（透传枚举已删除）、主站的字符串/WORD_BIT/8 位点位和多槽下行（主站只做简单的 Modbus 主站）、PT100 温度通道（第一版）、浮点点位变化阈值。
- **最后做**：上位机（含 NTP 校时：上位机校完时间后手动下发一次，固件不做 NTP）、Bootloader、AI 数值板上测试。
- **AI 上传键名**统一大写（`AI0`，与 `DI0`、`DO0` 一致），已是现状。
- **调试阶段改配置结构不用递增 `CFG_VER`**（推翻第 18 节旧约定）；大小断言仍要同步；长度对不上时板上配置会回默认，调试 IP 要重写。

仍待处理：

1. **Modbus 寄存器布局（2026-12-04 上位机已同步，待实机联调）**：线圈 0~31 = DO；离散输入 0~31 = DI；输入寄存器每路 2 个、合成 32 位值、高字在前：AI 0~63（有符号，×1000）、温度 64~127（暂无数据，读 0）、脉冲 128~191（无符号），共 192 个。上位机按模块改完：`ModbusBLL` 三次读 64 个（单次上限 125）、RTU/TCP 都支持 int32/uint32、TCP 轮询断线重连；`ModbusTcp` 按 MBAP 长度精确读并识别异常应答；`IOStatusViewModel` 按 32 位显示；地址表、`RESTART_HOLD` 文字、系统页「同步时间」按钮都已改。`ConfigData` 的 `ConfigBlob` 是 6824 字节，与固件断言一致。**还没做**：Modbus TCP 主站真实联调（需要一台对端从站）、界面按钮实机操作；条件控制页按用户决定不做。
2. **按键切换配置口/控制台（已实现并上板验证，2026-12-04，第 34 节）**：短按切换，长按 5 秒恢复默认。正式版如果想让 UART1 开机就是配置口，把 `CFG_PORT_SHARE_CONSOLE` 改成 0，短按仍能临时打开控制台。
3. **以太网驱动死循环（已修复，f441172）**：修复前没有稳定复现，只证明修复后未再出现。
4. **AI 前端**：电流型还是电压型、有没有标准信号源，最后板上测试时核对；PT100 不做。
5. **掉电检测（479b910）**：VIN 端子没接电源，÷11 换算和 7V/9V 阈值只按原理图推算，**接上 9~36V 后要用 `power_test` 的 `VIN now` 和万用表核对**；只做检测和日志，不触发动作（储能小、250ms 一圈来不及做 Flash 操作）。
6. 4G：`AT+QICLOSE` 300ms 超时警告；专用卡 APN 要接 `apn_cfg`（还没接）；4G 上真实 MQTT 没验证（需要外网 broker，没有连第三方服务器）；4G 上连不通的地址 connect 阻塞约 18 秒，已用 `soft_wdg_allow` 放宽看门狗（mqtt 45 秒、主站 30 秒），上限没量过。
7. **网络出口（db4bb52）**：出厂默认 `AUTO_CELLULAR_FIRST`（4G 优先），局域网调试要把 `system_cfg.netdev_default` 配成 `ETH_CH`；已建立的连接不迁移、优先网卡恢复后不主动切回。4G 不可用时回退 e0 没验证。
8. 以太网 MAC 固定 100M 全双工；DHCP 未在有 DHCP 的网络验证。
9. `hashmap.h` 末尾多余 token 警告保留；`hexstr_to_int` 的 `FFFFFFFF` 与 -1 同值。
10. 当前 Keil 编译 0 错误、13 个警告（既有类别：hashmap.h 多余 token、socklen_t 重复定义、cwchar；其中 2 个 socklen_t 是新增的 `net_egress.c`、`net_egress_test.c`）。
11. **UART2 单向不通（2026-12-03 实测，2026-12-04 在 COM3 上复测，硬件问题，未解决）**：USB-485 转换器（现在是 **COM3**）接板子 RS485 的 A/B 端子。**电脑 → 板子通**：写线圈帧能执行（`io_test status` 看到 DO0 跟随变化），CRC 和 A/B 极性都对。**板子 → 电脑不通**：读请求不应答，写线圈的应答也收不到；但 2026-12-04 用临时计数确认板子确实把 6 字节应答交给了 `board_uart_write`（写进去了），驱动侧 uart2 配置、回调、USART2 寄存器（`SR=0x90`、`CR1=0x202C`）都正常。结论同 12-03：**板子的 RS485 发送器发送时没有驱动总线，固件没有问题**（详见 fix-log 第 35 节）。原理图（只看了文字，没渲染）：PD5 → Pi122U31 隔离 → MAX3485(U26) 的 DI（第 4 脚），DE/RE（第 2、3 脚）并在一起由 Q12(MMBT3904，基极经 R158 1k 接 TXD，集电极经 R157 4.7k 上拉)控制；总线偏置 R149~R152 4.7k；RS232 的 SP3232(U27) 是 DNP。**待用户在板子发送期间以 GND_ISO 为参考量 U26 第 8 脚（VCC，应约 3.3V）、第 4 脚 DI（应随发送跳变）、第 2/3 脚 DE/RE（应约 3.3V）**，据此判断是隔离芯片 TX 通道、Q12 电路还是 MAX3485/A-B 连接的问题；或者把 CH340 直接接到 PD5/PD6+GND 绕过这块电路，在固件层把 RTU 从站和串口主站测完。RTU 从站和串口主站的固件逻辑已经在控制台串口上验证完（见 0.1），UART2 的 RS485 硬件问题不挡固件，只是 UART2 上没有验证。测试脚本见 0.1。

## 6. 下一步计划（按顺序）

1. **UART2 的 RS485 硬件排查后补 UART2 上的 RTU 从站和串口主站验证**（固件已在控制台串口上验证过，见 0.1）。原计划：**UART2 接通后补 Modbus RTU 上板测试**（`mb_slave` RTU 帧层、站号过滤、超长帧丢弃），再做**串口主站**（`mb_master` 逻辑层已有，要写串口收发任务，参考 `bll/mb_master_bll.c`；串口业务线程现在只处理 `SLAVE_MODE`）。
2. 其余固件：按键切换配置口/控制台（用户决定后再做）、收缩栈、测试缓冲用宏关闭、`RT_LWIP_PBUF_POOL_BUFSIZE` 小缓冲（要动不入库的 `rt-thread/`，做成补丁）。
3. **最后**：Bootloader（boot 64KB、app 从 0x08010000、升级镜像存 download 分区；上位机串口分支补 DateSend、块改 1024 字节并加应答重发；配置 A/B 双份，`cfg_header_t.seq` 已预留）、AI 数值板上测试、Modbus TCP 主站实机联调。上位机同步 2026-12-04 已完成（见第 5 节第 1 条），条件控制页不做。
4. 遗留：硬件看门狗上线前恢复 WDI 物理连接；开发期可物理断开。

## 7. 旧代码的已知问题

完整清单和修改情况见 **docs/fix-log.md**。已修复：config、config_tool、时间、data_pool、IO、AI、串口、UDP、目录分层、Modbus 从站和 TCP 服务、串口业务线程、空闲任务、MQTT 上云、条件控制、Modbus TCP 主站、CCM 内存优化、数据池上传、RESTART_HOLD、网络出口、掉电检测、PBUF 池（fix-log 第 1~24 节）。尚未处理的：`proto_data` 相关已被数据池取代；串口主站（`protocol/` 里旧的 `mb_rtu_master`）未迁移。
