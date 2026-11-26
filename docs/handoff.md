# 会话交接文档

日期 2026-11-26。新会话先读本文件，再按需看另外两份文档：

- **docs/fix-log.md**：问题 → 修改 → 验证的完整台账，**之后每改一项都必须在那里补一条**（这是用户的硬性要求）。
- **docs/porting-notes.md**：设计决策、环境、各模块的详细记录。

## 0. 工作区状态（交接时）

- 固件仓库 `D:/code/rtu/project`（git，分支 master）。
- **本次会话已完成并提交**：
  - 36f8b2a、cb60f01、f441172、d62e24a：Modbus 从站 + TCP 服务重写，含以太网驱动死循环修复，Modbus TCP 已上板验证。
  - 7331067、77f738e：串口业务线程重写并接入 main（Modbus RTU 从站 + 上位机配置口），配置口已上板验证，Modbus RTU 未上板（UART2 没接线）。
  - f88aee3、6b6b7bf：空闲任务 `bll/idle_bll`、软件看门狗 `base/soft_wdg`、按键长按 5 秒恢复默认、定时重启（改用 `sys_time_get`），已上板验证，**长按 5 秒恢复默认未验证**（需要手按，且会写 Flash）。详见 fix-log 第 15 节。
- **工作区没有未提交的代码改动**，本文件 `docs/handoff.md` 已单独提交（文档提交，不含代码）。
- `applications/base/serial_port.h`：`CFG_PORT_SHARE_CONSOLE` 现在是 1；测试时临时改 0 的话，**不要提交成 0**。
- 生成文件不入库：`project.uvoptx`、`project.uvprojx`、`rtthread.bin`、`JLinkLog.txt`、`*.bak`、`build/`、`rt-thread/`、`packages/`。
- 上位机 `D:/code/rtu/Tool` 是独立 git 仓库，**本次会话没有改上位机**（上次的 `ConfigLink.cs` 等未提交改动仍在，是否提交由用户决定）。Modbus 上位机寄存器布局同步（`ModbusBLL.FillRegList` / `IOStatusViewModel`）仍**未做**，等用户安排。
- 备份分支 `backup-1123`（指向 89ea233）：保存被撤销的 map_port 重写和 data_pool 原样导入，确定不要了可删。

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
- **控制台串口 COM6，115200**（UART1，CH340）。端口号会随 USB 重插变化。`CFG_PORT_SHARE_CONSOLE = 1` 时 UART1 留给控制台，上位机配置口暂时不能用串口，走 UDP。
- **网络**：板子用网线直连电脑的以太网口。电脑以太网口有 192.168.1.208（另外还有 192.168.0.208、192.168.8.208），无线网卡 192.168.1.162 也在同一网段，路由度量相同——发往板子的包可能从无线出去，测试时要以太网地址作源地址（`ping -S 192.168.1.208`；Python 测试脚本要 `sock.bind(('192.168.1.208', 0))`）。板子**当前调试 IP 192.168.1.30**（通过上位机协议写进 Flash），默认配置仍是 192.168.1.100。
- 构建：新增/删除源文件后 `scons --target=mdk5` → `python -I remove_c99.py project.uvprojx` → `UV4.exe -r project.uvprojx -j0 -o 日志`；只改已有文件直接 `UV4.exe -r`。**生成工程前必须关闭 Keil**。UV4 退出码有警告时也是 1，要用日志里的 ` 0 Error(s)` 判断是否成功。
- 烧录：`JLink.exe -device STM32F407VE -if SWD -speed 4000 -autoconnect 1 -ExitOnError 1 -CommanderScript <脚本>`，脚本内容 `h / loadfile rtthread.bin 0x08000000 / r / g / qc`。
- 串口测试：PowerShell `System.IO.Ports.SerialPort`（环境里**没有 pyserial**）。看外设状态用 J-Link `mem32`。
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

1. **Modbus 寄存器布局（已确认并实现，上位机未同步）**：固件侧已按「常规设计」实现——线圈 0~31 = DO；离散输入 0~31 = DI；输入寄存器每路 2 个、合成 32 位值、高字在前：AI 0~63（有符号，×1000）、温度 64~127（暂无数据，读 0）、脉冲 128~191（无符号），共 192 个。上位机 `ModbusBLL.FillRegList` / `IOStatusViewModel` 仍按旧布局（AI 0~31 单寄存器、温度 0x20~0x2F、脉冲 0x30~0x4F），**要同步改**，并且读 192 个寄存器要分两次（协议单次最多 125）。上位机本次没动。
2. **TCP select 前置条件（已解决）**：最终没开 `RT_USING_POSIX_SELECT`，改用单任务 `SO_RCVTIMEO` 轮询。板上发现 `ioctlsocket` 的 `FIONBIO`、`F_SETFL` 都返回 ENOSYS（errno 45），根因未验证（怀疑 libc 与 lwip 的 `_IOW` 展开、`O_NONBLOCK` 取值不同，仅是推断）。见 fix-log 12.5。
3. **以太网驱动死循环（已修复，f441172）**：`drv_eth.c` 的 `while (EthHandle.Lock == HAL_LOCKED);` 被 armclang 编译成死循环（Lock 非 volatile，读取提到循环外），TCP 测试时网络栈整体卡死。改成 volatile 读取 + `rt_thread_mdelay(1)`。**局限：修复前没有稳定复现，只证明修复后未再出现；持锁线程的推断未验证。**
4. **按键切换配置口/控制台（方案已定，未实现）**：正式版 UART1 默认是配置口、控制台关闭；3 秒内连按 3 次临时打开控制台（运行灯快闪，10 分钟无输入或再连按 3 次自动回配置口，不保存）；长按 5 秒松手恢复默认并重启（到 5 秒运行灯常亮提示）。调试版保留 `CFG_PORT_SHARE_CONSOLE = 1`。实现时控制台和 shell 都要切到空设备，避免日志混进配置帧。空闲任务（idle_bll，f88aee3）已提交，按键扫描和运行灯都在里面，**这一项拆成单独的一步，用户确认新增的 RT-Thread 控制台设备调用后再做**。
5. **DO 的 `RESTART_HOLD`**：含义未确认，目前行为同 `NONE_HOLD`（上电全关）。
6. **AI 前端**：板上贴的是电流型还是电压型？有没有标准信号源可以核对量程和接线？PT100 温度通道还没做。
7. **ADC_VIN 分压比和掉电阈值**未知（旧代码 raw<200），内部 ADC 迁移时再定。
8. 4G：`AT+QICLOSE` 300ms 超时警告；EG800Z 需实测注册检查；专用卡 APN 要接 `apn_cfg`。
9. 网络出口策略（已定，暂不做）：默认网卡固定 e0，只在创建 MQTT 等上行连接时临时切到所选出口并互斥保护，需关 `NETDEV_USING_AUTO_DEFAULT`。
10. 以太网 MAC 固定 100M 全双工；DHCP 未在有 DHCP 的网络验证。
11. `hashmap.h` 末尾多余 token 警告保留；`hexstr_to_int` 的 `FFFFFFFF` 与 -1 同值，迁移调用点时要区分。
12. 当前 Keil 编译 0 错误、11 个警告（既有类别：hashmap.h 多余 token、socklen_t 重复定义、cwchar）。

## 6. 下一步计划（按顺序）

1. **UART2 接线后补 Modbus RTU 上板测试**（串口业务线程已提交 7331067；UART2 跑 RTU 从站，站号取 `mb_serial_cfg[].slave.addr`；超长帧丢弃一并测）。
2. **按键切换配置口/控制台**（空闲任务已提交 f88aee3，按键扫描和运行灯都在 `bll/idle_bll.c`）：方案见第 5 节第 4 条。**需要用户确认后才做**：会新增 RT-Thread 控制台设备调用（把 `rt_console` 和 shell 的输入输出切到空设备），建议收进 `sys/` 的新封装，业务层不出现 RT-Thread。另有一项待人手验证：长按 5 秒恢复默认（会写 Flash、清掉调试 IP 192.168.1.30）。
3. **上云已完成（923d8b2、934f26e）**：`net/mqtt/mqtt_client`、`iot_cloud/things_cloud`、`bll/mqtt_bll`，周期上传和变化上传，DO 下行，断线退避重连，只用本机 broker 板上验证（见 fix-log 第 16 节）。**未做**：数据池上传（`pool_foreach`，等主站采集迁移后接入）、Modbus 主站点位下行（用 `things_set_ext_handler` 扩展点）、网络出口策略；AI 键名按大写 `AI0` 处理，待用户确认；真实云平台、4G、网线拔掉时 connect 的阻塞时间未验证。按键切换控制台和配置口：用户决定放后面，暂不做。
4. **最后：Modbus 主站采集**（`protocol/`：frame、reg_type、convert_data、link、protocol_poll、handle_write、mb_rtu_master、mb_tcp_master；`proto_data` 改用 data_pool，去掉 ch_key，修 `storage_proto_data` 的字符串越界）**和条件控制**（`bll/condition_control.c`）。
5. **Bootloader**：boot 64KB、app 从 0x08010000 开始、升级镜像存 download 分区；上位机串口分支补 DateSend、块改 1024 字节并加应答重发；配置 A/B 双份（`cfg_header_t.seq` 已预留）。
6. 遗留：硬件看门狗上线前恢复 WDI 物理连接；开发期可物理断开。

## 7. 旧代码的已知问题

完整清单和修改情况见 **docs/fix-log.md**。尚未处理的主要在：

- `base/eth.c` 的 `netdev_auto_change`、`bll/idle_bll.c` 的喂狗、`proto_data` 的字符串越界、`iot_cloud/mqtt.c`：第 13 节。
- Modbus 主站（`protocol/`）、条件控制（`bll/condition_control.c`）：最后一批迁移，未分析。
- 已修复的：config、config_tool、时间、data_pool、IO、AI、串口、UDP、目录分层、**Modbus 从站 + TCP 服务（含以太网驱动死循环）**，见 fix-log.md 第 1~12 节。
