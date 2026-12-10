# 问题与修改记录

用途：记录旧代码（`D:/code/rtu/rtu_s`，以及新工程里最初原样导入的版本）中发现的问题、改成了什么、怎么验证的。

**规则（之后每改一项都必须遵守）**

1. 每改一项，就在本文件对应模块下补一条，写清楚「问题 → 修改 → 验证」。
2. 「问题」写原来的代码哪里不对、后果是什么，尽量带文件名和函数名。
3. 「修改」写现在怎么写的；**改变行为的单独标「行为变化」**。
4. 「验证」写板上的测试项、命令、提交号；只验证了编译的直接写「只验证编译」。
5. 没修的先记「待修改」，修好后改成「已修改」并补提交号。
6. 提交号用 git 的短哈希。

## 快速索引（模块 → 提交）

| 模块 | 提交 | 状态 |
|---|---|---|
| 目录分层整理 | c8f1668、bbc9ff9、538bb7f、0cce971 | 已完成，板上验证 |
| sys 加固 | 8428c07、b81082d | 已完成，只验证编译 |
| common/third 修复 | fb9da2a、52cbd9f、09801f8、cacd2a4 | 已完成，只验证编译 |
| config 重写 | 6334fbd、141890e、77882f3、4fb2cd6、092b807 | 已完成，板上验证 |
| config_tool 重写 | cfc2f9e、e3d12ed | 已完成，板上验证加联调 |
| 时间接口（DS1302、片内 RTC） | f7d9a62、887c5e6、0b49519、c43f2b6、8fbeca5 | 已完成，板上验证 |
| main | da60511 | 已完成，板上验证 |
| data_pool | 52dfb50、77df83d、fc7e340 | 已完成，板上验证 |
| IO（DI/DO/脉冲/掉电保持） | ef5d290、ba1bd70、285d49a | 已完成，板上验证 |
| AI（CS1237） | b4e3133、41d8cd4、663d47a、7ccc555 | 已完成，换算自测板上通过（16 项 ALL PASS），数值准确度待硬件核对，见第 41 节 |
| 串口 | c194de5、7151d19 | UART2 的 RS485 发送方向已由硬件修好（拆 R150），RTU 从站 38 项板上通过（第 42 节）；串口 RTU 主站全部功能板上验证（第 43 节）；长应答分块发送已由 `tx_bufsz` 64→320 修好（第 44 节） |
| UDP 配置通道、e0 网络参数 | eab2ea8、ddf99ef | 已完成，上位机联调 |
| Modbus 从站、TCP 服务 | 4d0e5d1（原样导入）、36f8b2a、cb60f01、f441172 | 已重写，Modbus TCP 板上验证通过；RTU 帧层只验证编译，待串口业务线程接入，见第 12 节 |
| 串口业务线程 | 7331067 | 已完成，配置口板上验证；Modbus RTU 未上板，见 10.5 节 |
| MQTT 上云 | 923d8b2 | 已完成，本机 broker 板上验证；真实云平台、4G 未验证，见第 16 节 |
| 条件控制 | e0a38bf | 已完成，大于阈值和定时规则板上验证；小于阈值、跟随、取反 DI 未验证，见第 17 节 |
| 空闲任务、软件看门狗、按键、定时重启 | f88aee3 | 已完成，板上验证；长按 5 秒恢复默认未验证，见第 15 节 |
| 内存优化（CCM） | 2309825 | 已完成，板上验证；PBUF 池、栈大小调整未做，见第 19 节 |
| 数据池上传 | 8981986 | 已完成，本机 broker 板上验证，见第 20 节 |
| DO 的 RESTART_HOLD | b6cd1d1 | 已完成，板上验证（软复位），见第 21 节 |
| 网络出口策略 | db4bb52 | 已完成，板上验证；4G 上真实 MQTT 未验证，见第 22 节 |
| 掉电检测 | 479b910 | 已完成，判定逻辑板上验证；VIN 没接电源，换算和阈值未用真实电压核对，见第 23 节 |
| lwIP PBUF 池缩小 | 0c48139 | 已完成，板上压测，见第 24 节 |
| 控制台串口测 RTU 从站 | c004a16 | 38 项全过（控制台串口上）；UART2 的 RS485 硬件不通，见第 25 节；UART2 已修好，见第 42 节 |
| 串口 Modbus 主站 | b89b5e1 | 控制台串口加模拟从站板上验证；UART2 未验证，见第 26 节 |
| 删除透传枚举 | 5ec3c6b | 已完成，cfg_test 验证，见第 27 节 |
| 从站应答延时 | f7c67e4 | 已完成，控制台串口测试版验证，见第 28 节 |
| 4G 专用卡 APN | 244b3b8 | 已完成，命令生效验证；真正的专网卡未验证，见第 29 节 |
| NTP 校时 | 77ade5c | 已完成，4G 和以太网公网验证，见第 30 节 |
| 条件控制剩余项验证、第一版关闭线程 | 7a6127b | 已完成，见第 31 节 |
| UART2 的 RS485 发送方向 | 无（硬件改：拆 R150） | 已完成，RTU 从站 38 项板上通过，见第 42 节 |
| 串口 RTU 主站上板验证 | 无（无代码改动） | 已完成：轮询、四种读功能码、三种写、非法下行、异常码、超时、坏 CRC、站号错位全部验证，见第 43 节 |
| 串口长应答分块发送 | 见第 44 节 | 已修改：`tx_bufsz` 64 → 320，分块来自板子侧的问题消除，38 项无回归，见第 44 节 |
| Bootloader 第一步（独立工程 + 跳转） | 见第 45 节 | 已完成：boot 12 KB 在 0x08000000，app 挪到 0x08010000，RTU 38 项板上通过，见第 45 节 |

---

## 1. 目录分层整理（2026-11-25）

**问题**

- 同样是"操作引脚的驱动"，`ds1302`、`cs1237` 放在 `applications/base/`，而 `board_io`、`board_ai` 放在 `board/ports/`，规则不一致。
- `mqtt`（coreMQTT 的 SAL 传输层）和 `net_probe` 放在 `board/ports/`，但它们建立在 socket 之上，不碰硬件。
- 副产物：`board_ai.h` 缺 `<stdint.h>`、`ai.c` 引用了搬走的 `AI_SETTLE_MS`，整理时暴露出来，已修。

**修改**

- 规则：`board/ports/` 放一切碰引脚、寄存器、芯片的代码（含外部芯片驱动）；`applications/sys/` 封装操作系统；`applications/base/` 只放不依赖硬件和系统的纯逻辑；`applications/net/` 放建立在 socket 之上的协议和网络工具；业务层不出现具体芯片名。
- 搬迁：`ds1302`、`hw_rtc` → `board/ports/board_rtc/`，新增统一接口 `board_rtc.h`（`board_rtc_*` 片内、`board_ext_rtc_*` 外部，芯片返回码在板级层映射）；`cs1237` → `board/ports/board_ai/`，`board_ai` 提供 `board_ai_init/sample`；`mqtt`、`net_probe` → `applications/net/`；后续 `udp_m` → `applications/net/udp/`、`tcp_server` → `applications/net/tcp/`（导入未编译）。
- 接口改造：`sys_time` 只调 `board_rtc`；`ai` 只调 `board_ai`；选通后 500ms 的稳定时间从逻辑层移到板级层；`ai_hold` 的等待上限改成逻辑层自己的常量。
- 一律用 `git mv` 移动，历史可追溯。

**验证**：每次搬迁后 Keil 编译 0 错误，并上板：时间一致、`time_test stress` 1000 次无异常、`io_test` 和 `ai_test` 全过、`net_probe ec800` 经 4G 解析并连接成功。

**提交**：c8f1668（时钟）、bbc9ff9（ADC）、538bb7f（网络）、0cce971（文档）。

**登记不删**：`board/ports/` 里没被使用的 BSP 遗留 `drv_filesystem.c`、`ef_fal_port.c`、`soft_spi_flash_init.c`、根目录 `spi_flash_init.c`、`fal/`、`pm/`。由 BSP 的 Kconfig 选项控制，当前都没开、工程也没引用；不删是因为有人在 menuconfig 里打开对应选项会找不到文件。

---

## 2. 系统层 applications/sys

### 2.1 event / mutex / msg_queue 句柄越界与未判空（b81082d）

**问题**

- `event.c`、`mutex.c`、`msg_queue.c` 只判了上界 `arg >= MAX`。`arg` 为负时 `event[arg]`、`mutex[arg]`、`mq[arg]` 越界读写。
- 创建失败或删除之后句柄是 `NULL`，后续 `send`/`take`/`recv` 直接解引用。
- 对象名用 `sprintf` 生成，没有长度保护。

**修改**：三处都改成判 `arg < 0 || arg >= MAX || 句柄 == RT_NULL`；`snprintf` 生成名字；删除后把句柄置 `NULL`；`mutex.c` 补上自己的头文件包含。

**验证**：只验证编译。这些接口当时还没有调用方。

### 2.2 log 缓冲溢出（b81082d）

**问题**

- `log_fun()` 用 `vsprintf` 往 256 字节的栈缓冲写，日志内容超过 256 字节会写穿栈。
- `log.h` 声明了 `init_syslog()`，但没有实现。
- `LOG` 宏用旧式 `args...` 写法。

**修改**：`vsnprintf` 截断；删掉没实现的 `init_syslog`；`LOG` 宏改成 `__VA_ARGS__`。

**验证**：只验证编译。

**待修改（已知限制）**：`last_log` 是静态缓冲且无锁，多个线程同时打日志可能互相覆盖、重复抑制失效。中断上下文里不应调用 `LOG`（旧脉冲计数代码在中断里调用过，新实现已经不再这样用）。

### 2.3 新增的系统封装

**问题**：业务层直接调用 `rt_thread_create`、`rt_tick_get`、`rt_hw_cpu_reset`、RTC 设备，换系统或换芯片时改动面大。

**修改（新增的 RT-Thread 用法，都隔离在 `sys/` 一个文件里）**

- `sys/task.c` 的 `task_create`（ef5d290）：业务层建线程都走它。
- `sys/sys_tick.c` 的 `sys_tick_ms`（77df83d）：开机毫秒计数，`rt_tick_get`，32 位回绕只用于相减。
- `sys/sys_reset.c` 的 `sys_reset`（7151d19）：`rt_hw_cpu_reset`。
- `sys/sys_time.c`：业务时间接口，见第 4 节。

**验证**：`task_create` 被 io、ai、udp 三个任务使用；`sys_tick_ms` 被 data_pool 使用；`sys_reset` 被 udp_bll 的重启路径使用并在板上验证（改 IP、恢复默认后设备复位）。

---

## 3. common 和 third

### 3.1 map_port（09801f8）

**问题**

- `init_map(map_t *map)` 里写的是 `map = hashmap_new();`，只改了形参，调用者的 map 永远未初始化，后续用它是野指针。
- `put_data_to_map` 调用 `hashmap_get(*map, key, data)`，把业务数据指针当成输出参数。`hashmap_get` **未命中时也会写 `*arg = NULL`**（`hashmap.c` 里明确有这一行），于是往调用者对象的前 4 字节写 NULL——比如 `data_t` 的 `status` 字段被清零；命中时则写入旧指针并返回 -2，同样破坏对象。
- 容量检查用 `len > MAX_MAP_NUM`，512 上限实际允许插入 513 条。
- `hashmap_put` 的返回值被忽略，内存不足也返回成功。
- 不判 `*map == NULL`。

**修改**：`*map = hashmap_new()`；查重和取值用局部 `any_t old`；判 `*map`；`>=`；检查 `hashmap_put` 返回值（失败 -4）。

**验证**：只验证编译。

**后续决定**：rtu_s 里 `map_port` 的这三个函数没有任何调用点（已全仓 grep 确认），`data_pool` 不使用它，直接用 hashmap 并自己查重、自己管 key。`hashmap.c` 不改。

### 3.2 str（09801f8）

**问题**

- `substring()` 不判 `src`/`dst` 空指针，`start` 超过字符串长度时越界读。
- `hexstr_to_int()` 参数是 `char *`，NULL、空串、超长、非十六进制字符都没有处理，会越界或返回垃圾。

**修改**：`substring` 判空，`start > strlen` 时输出空串；`hexstr_to_int(const char *)` 对 NULL、空串、超过 8 位、非十六进制返回 -1。

**注意（待处理）**：8 位十六进制超过 `0x7FFFFFFF` 会返回负数，`FFFFFFFF` 和错误值 -1 相同。迁移调用点时必须区分。

**验证**：只验证编译。

### 3.3 crc（09801f8）

**问题**：`calculate_crc` 参数不是 const；`crc32_init()` 没有写 `(void)`；`test_crc32` 在头文件里没有声明；`crc32_update` 单次最多 65535 字节没有说明。

**修改**：参数改 `const`；`(void)`；补声明；加注释说明。

**验证**：只验证编译。CRC16 的正确性后来在 config 工具联调中验证（上位机 C# 的 `Common.Crc16` 和固件 `calculate_crc` 互认）。

### 3.4 cJSON 1.7.18 → 1.7.19（cacd2a4，用户自己的提交）

**问题**

- 旧版 `cJSON_SetNumberHelper` 不判空；打印数组和对象时没有嵌套深度限制，深嵌套会消耗栈。
- `cJSON.c` 使用 `NAN`，armclang 在当前浮点选项下报警告。

**修改**：上游 1.7.19 补了判空和嵌套深度检查；`third/SConscript` 加 `LOCAL_CCFLAGS = ' -Wno-nan-infinity-disabled'`。

**验证**：编译无新增警告。

### 3.5 hashmap 库本身（未改，已知）

**问题**：`hashmap_put` 遇到已存在的 key 会覆盖同一槽位并让 `size++`；rehash 中途内存不足会留下半张表且不回滚；`hashmap_free` 不释放 key 和 value；`hashmap.h` 末尾 `#endif __HASHMAP_H__` 有多余 token 警告。

**修改**：不改库。`data_pool` 在锁内自己查重，key 存在点位结构里，点位长期有效。

**验证**：`pool_test` 覆盖重复 key、满、释放等场景。

---

## 4. config（配置存储）

### 4.1 12 个固定 512 字节槽（141890e）

**问题**：旧设计把配置分成 12 个 512 字节的槽，但代码每次都是整区擦除再全量重写，槽位没有带来任何收益；偏移写死；`mb_serial_cfg` 是 1940 字节 ×2，只能靠"它是最后一槽"的特例才没写坏。

**修改**：整块 `config_blob_t`（4868 字节）加头部 `cfg_header_t{magic, ver, len, seq, crc}`，存在 `cfg` 分区（16KB）。写入顺序是擦除 → 写负载 → 最后写头部（头部是提交标记），写后读回校验 CRC。`seq` 预留给以后的 A/B 双份。

**行为变化**：存储格式与旧固件不兼容，旧格式不做迁移（按没有现场设备处理）。

**验证**：`cfg_test` 全部 PASS（含 CRC 损坏、头部损坏、空白分区、长度和版本不符）；`cfg_init wipe` 和 `cfg_init corrupt` 后恢复默认并重启保持。

### 4.2 opt 分区擦除越界（141890e）

**问题**：旧 `config_mem.c` 的 `storage_option()` 在 8KB 的 `opt` 分区上执行 `fal_partition_erase(opt, 0, 16 * 1024)`。FAL 在 `addr + size > part->len` 时直接返回 -1 且不擦除。空白 Flash 上首次写入碰巧成功；只要 opt 区有旧数据，NOR Flash 只能把 1 写成 0，写入失败，`first_run_flag` 读不回来，于是每次开机都恢复默认并重写 cfg，用户配置被冲掉。

**修改**：存储层按分区实际大小只擦需要的扇区：`(len + 扇区 - 1) / 扇区 * 扇区`，且不超过分区长度。

**验证**：`cfg_init wipe` 后重启仍保持；`cfg_opt` 设置后重启保持。

### 4.3 fal_partition_find 未判空（141890e）

**问题**：旧代码不判 `fal_partition_find` 的返回值。FAL 内部用 `RT_ASSERT(part)`，分区找不到直接死机。

**修改**：存储层判空返回 `CFG_STORE_ERR_PART`，`config_init` 据此恢复默认并写回。

**验证**：`cfg_test` 里的 "missing partition" 一项。

### 4.4 无校验、无版本、断电不安全（141890e）

**问题**：旧代码只靠 `first_run_flag` 判断首次运行；擦除后断电，魔数仍然有效，cfg 区全空却被当成有效配置；配置结构变化没有任何检测。

**修改**：头部带 `ver`、`len`、`crc`；读取时校验魔法字、版本、长度、CRC，任何一项不符都恢复默认并写回。结构体大小用 `CFG_STATIC_ASSERT` 锁住（`config_blob_t` 4868、`option_t` 9），改大小编译失败，提醒同时递增 `CFG_VER` 和改上位机。

**验证**：`cfg_test` 的版本、长度、CRC、空白分区各项；`cfg_init corrupt` 报 -5 并恢复默认。

### 4.5 default_config 不清零（141890e）

**问题**：`default_config()` 只给部分字段赋值。运行时执行"恢复默认"后，`apn_cfg`、`network_cfg.mac`、`registers[].bit_pos`、`str_size`、串口 `interface` 等残留旧值。

**修改**：`config_default()` 先 `memset` 整个 `config_blob_t`。

**验证**：`cfg_test` 的 "default config is valid"；`cfg_init corrupt` 后各字段为默认值。

### 4.6 默认值的笔误（141890e）

**问题**：`config.c:40` 写着 `di_cfg.anti_shake_time = FALLING;`，把 10 覆盖成 1，而 `edge_trigger` 一直是 0（RISING）。

**修改**：`di_cfg.edge_trigger = FALLING`，`anti_shake_time = 10`。

**行为变化**：默认防抖 10ms、下降沿触发。用户已确认。

**验证**：`cfg_test` 的 "default edge is FALLING"；板上实测默认 `edge=1 shake=10`。

### 4.7 option 持久化没有意义（141890e）

**问题**：`init_machine_info()` 每次开机都用常量覆盖 `option`（serial_num=1、di_num=8 等），opt 分区里存的值实际上没用，只剩 `first_run_flag` 一个魔数。

**修改**：`option_t` 存在 `opt` 分区，用同一套头部和 CRC；去掉 `first_run_flag`；`cfg_opt <di> <do> <ai> [serial]` 设置，重启生效；`config_init` 分别加载 opt 和 cfg，各自无效各自恢复默认。

**验证**：`cfg_opt` 设置 16/8/12/1 后重启保持；之后又按硬件改回 8/4/8。

### 4.8 没有取值校验（141890e）

**问题**：字符串没有强制补结束符；`upload_cycle = 0` 会让 MQTT 任务的 `cnt % (upload_cycle * 10)` 除零；地址、时间、端口都可能越界。

**修改**：`config_validate()` 统一做字符串补 0、bool 归一化、范围检查（波特率 1200~921600、数据位 5~8、停止位 1~2、从站地址 1~247、`upload_cycle` 1~86400、时间字段范围等）。`COMMIT` 和开机加载共用。

**验证**：`cfg_test` 的非法值各项；`cfgtool_test` 里写 `upload_cycle = 0` 提交被拒并返回 MQTT 段号。

### 4.9 上位机分 4 包写，可能半新半旧（141890e）

**问题**：旧上位机把配置分成 1~4 包直接写全局变量，只有第 4 包才写 Flash。中途失败或第 4 包没到，运行中的配置处于半新半旧状态；写入失败仍然回复成功。

**修改**：上位机读写的是暂存区（`config_blob_read/write/commit`）；`COMMIT` 先校验再写 Flash，成功才算提交。配置重启后生效，不改运行中的配置，所以**不需要锁**，也没有改 `sys/`。

**验证**：`cfg_test commit`；`cfgtool_test` 的提交和拒绝路径；UDP 联调里的写、提交、重启。

### 4.10 CFG_ERR_NOT_READY 加过又删掉（4fb2cd6 → 092b807）

**问题与过程**：初版加了"`config_init` 未执行时拒绝暂存区访问"和 `config_is_ready()`。用户指出 `main` 总是先执行 `config_init`，这个保护没有必要，于是删掉（092b807），包括 `cfg_test` 里"没初始化就先跑一次"的代码。

**当前状态**：没有 `CFG_ERR_NOT_READY`，也没有 `config_is_ready`。

**验证**：`cfg_test` 全部 PASS。

### 4.11 结构体大小变化会悄悄破坏上位机

**问题**：固件结构体改一个字段，上位机的 Marshal 布局就错位，但两边都能编译。

**修改**：`CFG_STATIC_ASSERT` 锁住 `sizeof(config_blob_t) == 4868` 和 `sizeof(option_t) == 9`；`CONNECT` 应答带 `cfg_ver`、`cfg_len`，上位机启动先比较。

**验证**：联调里 `cfgVer=1 cfgLen=4868` 一致；故意改大小会编译失败（设计上）。

**板上命令**：`cfg_test [commit]`（破坏性测试只用 `other` 分区）、`cfg_init [wipe|corrupt]`、`cfg_opt`。

---

## 5. config_tool（上位机配置协议）

### 5.1 旧协议和解析漏洞（cfc2f9e）

**问题**

- 4 个固定包，只有第 4 包写 Flash，中途失败会产生半新半旧；写配置解析失败仍回复成功。
- 长度检查漏洞：`buf[len-1]`、`len-3` 在 `len < 3` 时下溢；`parse_pack_N` 用 `len < sizeof(pack)` 比较，没有计入 6 字节包头和 3 字节包尾，会多读 9 字节；`upgrade_info.len` 是 `int`，负数能通过 `! = 0 && <= 2048` 后进 `memcpy`。
- `upgrade_cnt++` 写在比较表达式里，一次错误后计数永久错位。
- 广播和连接应答没有清零，栈上垃圾随包发出。
- 临时缓冲 `malloc` 不判空。
- **升级包写到外部 Flash 地址 0**，而新分区表 0~0x40000 是 `opt`/`cfg`/`state`/`log`，接上旧 spi_flash 后收到升级包就会覆盖配置。

**修改**

- 改成整块按偏移读写：`READ(2)` 请求 `{offset, len}`、应答 `{offset, len}` + 数据；`WRITE(3)` 只写暂存区；新增 `COMMIT(8)` 校验并写 Flash；每帧最多 512 字节（整块 4868 字节 10 帧，单帧约 525 字节，不会 IP 分片）。
- 失败应答 `STATUS = 0xFF`，错误码放在原来恒为 0 的第 4、5 字节：长度不符、越界、写 Flash 失败、命令不支持、应答缓冲不够、时间非法、校验失败（低字节是 `config_validate` 的段号）。
- `CONNECT` 应答增加 `cfg_ver`、`cfg_len`。
- 校时包改成 `{year u16, month, day, hour, minute, second, reserved}` 共 8 字节，调用 `sys_time_set`（旧包只有时分秒，直接写 DS1302）。
- `handle_config_tool(buf, len, out, out_size, local_ip)`：不依赖网络层和 RT-Thread；`local_ip` 只用于广播应答；检查 `len` 下溢、数据长度与声明不符、`offset + len` 溢出；没有 `malloc`；应答先清零。
- `UPGRADE` 一律返回"不支持"，等 Bootloader 批改走 `download` 分区。
- `config_blob_commit` 的校验错误加偏移 `CFG_COMMIT_ERR_VALIDATE(-200) + 段号`，和存储错误码区分（两个范围原来重叠）。

**验证**：`cfgtool_test` 全部通过、`cfgtool_hex` 控制台桥联调 19 项、UDP 真实上位机联调 17 项；坏的 CRC 帧无应答、越界请求回对应错误码。

**遗留**：升级路径（Bootloader 批）。

### 5.2 控制台桥 cfgtool_hex（e3d12ed）

**问题**：串口和 UDP 的传输层还没迁移，控制台一行最多 80 个字符（`FINSH_CMD_SIZE`），没法把 525 字节的帧整行贴进去。

**修改**：`cfgtool_hex clr | add <hex> | run` 分段输入并打印应答的十六进制。只用于联调。

---

## 6. 时间接口（DS1302、片内 RTC、sys_time）

### 6.1 DS1302 驱动（887c5e6）

**问题**

- `ds1302_get_time()`、`ds1302_get_date()` 返回的 `struct tm` 没有初始化，没填的字段是栈垃圾。
- `tm_year` 返回 2000+年、`tm_mon` 返回 1~12，不符合标准库约定（年份减 1900、月份 0~11）。
- 时间和日期分两次读，跨秒或跨日会拼错。
- 秒寄存器 bit7 是时钟停止位，直接减掉，没有判断；首次上电或电池耗尽时时间不可信。
- BCD 非法值没有检查。
- 12 小时制没有处理。
- `set_date` 的年份偏移由调用者负责；时间和日期分两次写。
- 每次设置时间都打调试日志。

**修改**

- 突发读写（读 0xBF、写 0xBE），一次读/写完整时间，保证秒、分、时、日期一致。
- `ds1302_get()` / `ds1302_set()` 返回错误码，`struct tm` 全部初始化，`tm_year` 减 1900、`tm_mon` 0~11，`tm_wday`、`tm_yday` 由日期推算。
- 判断停止位（`DS1302_ERR_HALTED`）、BCD 合法性和范围、12 小时制。
- `set` 内部处理 2000 年偏移，一次突发写；去掉调试日志。
- 引脚 PA4/PA5/PA6 和微秒延时直接用 `rt_pin_*`、`rt_hw_us_delay`（用户决定不加 port 层）。

**验证**：突发读 1000 次无异常；闰日 2024-02-29 到 03-01 正确；复位后同步一致。**未验证**：备用电池断电保持。

### 6.2 片内 RTC 的时区换算（8fbeca5）

**问题**：最初用 RT-Thread 的 `set_date`/`set_time` 写、`time()` + 手工整数换算读。`time()`、`mktime`、`localtime_r` 会按配置的时区（`RT_LIBC_TZ_DEFAULT_HOUR 8`）折算，片内时间比 DS1302 少 8 小时。

**修改**：改用 `get_timestamp`/`set_timestamp` 存取原始秒数，`gmtime_r`/`timegm` 只做日历换算。整个系统只有一个设备本地时间，不做时区转换。

**验证**：片内和 DS1302 一致（2026-11-24 21:30 等多次）。

### 6.3 片内 RTC 硬件没有初始化（8fbeca5）

**问题**：切换到 `get_timestamp` 之后，时间固定在 2000-04-23 01:00:38 不走。J-Link 读到 `RCC_BDCR = 0`，RTC 硬件根本没启动。原因：RT-Thread 的 RTC 硬件（LSE、RTC 时钟）要等 rtc 设备被 `rt_device_open` 才初始化，`time()` 会顺带打开设备，`get_timestamp`/`set_timestamp` 不会。

**修改**：`hw_rtc_init()` 显式 `rt_device_open`，`hw_rtc_get/set` 内部自动调用，`sys_time_init` 也调用。

**验证**：J-Link 读 `RCC_BDCR` 非 0，片内时间正常走时。

### 6.4 复位后片内 RTC 不保持时间（8fbeca5）

**问题**：复位后从 2000-01-01 开始走。BKP 标志丢失，驱动认为没配置过。

**修改**：`main` 开机调用 `sys_time_init()`，从 DS1302 同步（DS1302 无效时保留片内时间并打日志）。

**验证**：设置时间后复位，`sys_time_init` 后两边一致。

### 6.5 sys_time_get 写得过于复杂（8fbeca5）

**问题**：为了不在 `sys_time.c` 引入 RT-Thread 头文件，曾手写约 25 行日期换算。

**修改**：换算移到板级层的 `hw_rtc`（用 `gmtime_r`），`sys_time_get` 只剩判空、取时间、检查年份。

**验证**：`time_test` 全部命令。

### 6.6 ext_rtc 抽象加过又删掉（0b49519 → 8fbeca5）

**问题与过程**：初版加了 `ext_rtc` 一层薄抽象；用户认为多余，要求去掉，`sys_time` 直接调 `ds1302`。分层整理时再改为调 `board_rtc` 的统一接口。

**当前状态**：没有 `ext_rtc`。业务层只出现 `sys_time_get/set` 和 `board_rtc_*`。

---

## 7. data_pool

### 7.1 旧实现的缺陷（fc7e340）

**问题**

- `get_data_from_pool()` 先 `memcpy` 后判查找结果；key 不存在时 `hashmap_get` 把 item 置 NULL，从 NULL 拷贝 → 硬故障。
- `destory_data_from_pool()` 对未初始化的 `data` 指针 `free`。
- `insert_data_to_pool()` 的查重和插入不在同一临界区；重复 key 时 `hashmap_put` 会 `size++`；失败永远返回 0。
- `set_data_to_pool()` 里 `data->type = item->type` 是对调用者临时结构的赋值，没有作用。
- `strcpy` 无长度限制。
- `len > MAX_POOL_NUM` 差一。
- `ch_key` 用 `malloc(32)` 加 `%llx` 拼 key，64 位 `device_id` 加 `addr` 最长 42 字符，会越界。

**修改**

- 重写为「按需分配的点位 + 惰性 hashmap 索引」：每个点注册时单独 `malloc` 一次，开机后不释放；没有注册就不占内存；hashmap 只在第一次注册时创建。不改 `third/hashmap.c`。
- key 存在点位结构里（hashmap 只借用指针），**去掉 `ch_key`**。key 用 48 字节缓冲，超长拒绝注册而不是截断。轮询线程注册后拿句柄直接用，不再查找。
- 注册、写入、读取都在 `DATA_POOL_MUTEX` 内，临界区只 `memcpy`；`pool_foreach` 在锁内拷快照、锁外执行回调。
- 时间戳用 `sys_tick_ms()`（不受校时影响，不会失败，没有开机未同步的特例），过期阈值固定 `POOL_EXPIRE_SEC 120`；过期、无效分开返回（`POOL_EXPIRED` / `POOL_INVALID`）。
- `data_t` 去掉 `time_t time` 字段。
- 按设备上传用 `pool_foreach(ch, dev_id, ...)`。

**行为变化**：过期数据不再上传；读失败的通道保留上一次的值并标成无效。

**验证**：`pool_test` 全部通过（注册、重复、超长、过期边界、字符串截断、遍历过滤、释放后重注册）；连续三次运行堆占用不变（30584）。

### 7.2 待修改（protocol 迁移时）

**问题**：`storage_proto_data()` 把 `proto_data->num` 字节（最大 128）拷进 `data.s_data.str`（只有 10 字节），越界写。

**修改**：迁移 protocol 时按点位类型和缓冲区长度截断。

**状态**：待修改。

---

## 8. IO（DI/DO/脉冲/掉电保持）

### 8.1 越界通道会碰到 PA0（285d49a、ba1bd70）

**问题**

- `io.c` 的 `di_port[MAX_DI_NUM]`、`do_port[MAX_DO_NUM]` 只填了 8/4 个，其余补 0。`GET_PIN(A, 0)` 就是 0，于是没填的元素全指向 **PA0——4G 模块电源脚**。
- `di_num > 8` 时 `init_io` 会把 PA0 配成上拉输入；`digital_action`/`read_digital` 对 `ch >= 4` 的 DO 会读写 PA0。
- `digital_action` 完全没有通道检查。

**修改**：板级 `board_io` 用定长引脚表；业务层通道数取 `min(option, 硬件)`；所有读写做边界检查，越界返回错误、不碰引脚。

**验证**：`io_test` 的越界项（包括 PA0 回归检查）；J-Link 读 GPIOA 确认 PA0 不变。

### 8.2 空白 Flash 会让 DO 上电全开（285d49a）

**问题**：旧 `init_io` 从 Flash 读 DO 状态，判断 `if(do_status[i])` 置高。空白 Flash 读出 `0xFF`，于是第一次上电、擦除分区后 **4 路 DO 全部输出**；默认输出模式恰好是 `HOLD`。

**修改**

- DO 状态改成 16 字节记录 `{magic, seq, bits, crc}` 追加写进 `state` 分区：一个 4KB 扇区放 256 条，写满才擦下一个扇区，磨损摊平。
- 开机扫描最后一条 CRC 有效的记录恢复；**没有有效记录就全部关断**，并打日志。
- 恢复前先把脚拉低再配输出（板级 `INIT_BOARD_EXPORT`）。
- 输出稳定 500ms 才写一条，短时间多次变化合并。

**行为变化**：空白 Flash 从"全开"改为"全关"。用户已确认。

**验证**：`io_test` 的存储测试（残缺记录、损坏记录、扇区绕圈）；擦空 `state` 分区重启输出全关；DO0/DO2 置位后 ODR=0x2800，重启恢复。

**待修改（已知限制）**：擦新扇区的那几十毫秒 io 任务会暂停，这段时间的脉冲可能漏计。`RESTART_HOLD` 没有实现，行为同 `NONE_HOLD`（含义待用户确认）。SPI Flash 总线在多线程下是否有锁没有核实（DO 记录写和配置提交可能同时访问）。

### 8.3 脉冲计数（285d49a）

**问题**：旧实现每路 DI 挂引脚中断加一个定时器做去抖，中断回调里调用 `LOG`（内部是 printf）；`anti_shake_time = 0` 时定时器周期为 0。

**修改**：改成 1ms 采样的去抖纯逻辑（`pulse.c`），没有中断和定时器；边沿指引脚原始电平（与旧代码一致）；去抖时间取 `di_cfg.anti_shake_time`；**计数改成 32 位**（用户决定）。

**验证**：`io_test` 的去抖逻辑（含 32 位 tick 回绕、毛刺、抖动）；板上用 J-Link 驱动 PE7，5 个 60ms 脉冲计 5；50ms 去抖下 20 个毛刺计 0。10ms 去抖下 J-Link 的 USB 延迟偶尔超过 10ms，所以毛刺测试要用 50ms。

### 8.4 不迁移的 base 文件

**问题**：`gpio.c`、`misc.c`、`watchdog.c` 与新板级层重复。

**修改**：不迁移。LED、按键、电源脚、硬件看门狗用板级层；`indicator` 保留灯的含义（运行灯 LED0、串口灯 LED1、条件灯 LED3）。`misc.c` 的 `timed_restart` 改用 `sys_time_get`，随 idle 批迁移。

**验证**：`io_test`、心跳灯；定时重启未迁移，未验证。

---

## 9. AI（CS1237）

### 9.1 换算没有生效（663d47a）

**问题**：旧 `io.c` 里电流、电压两个公式被注释掉，实际输出的是 CS1237 输入端的 0~1.65V 原始伏特数，`ai_cfg.mode` 完全不起作用；电流公式分母还有笔误（`83388608`）。

**修改**：按 `ai_cfg.mode` 换算：电流型 `码值 × 40.16 / 8388607`（mA，10V / 249Ω），电压型 `码值 × 10 / 8388607`（V）；校准斜率和偏移作用在换算后的 mA/V 上（旧代码作用在原始值上，和上位机显示单位对不上）。

**行为变化**：`read_analog` 返回的工程值从伏特变为 mA 或 V。

**验证**：`ai_test` 换算 9 项；通过上位机协议切换 `mode` 并提交，同一个饱和码值电流型 40.160 mA、电压型 10.000 V。

### 9.2 读超时被当成 0（663d47a）

**问题**：旧 `io.c` 读 CS1237 超时（-1）时直接把该路置 0。

**修改**：读超时的通道保留上一次的值并标成无效，`read_analog` 返回 -3，Modbus 寄存器不更新。

**验证**：`ai_test` 的无效状态；板上无信号时通道 2~7 保持无效。

### 9.3 CS1237 驱动（7ccc555，位序列不变）

**问题**

- `cs1237_read_reg()` 只等 200µs 看数据就绪，没就绪就返回 0，而 **0 也是合法的寄存器值**。板上实测 20 次只有 8 次读到 `0x40`，12 次返回 0。
- `cs1237_read_reg()` 用 0 表示"没就绪"和"值就是 0"两种含义；`c1237_read_adc()` 返回 -1 与合法的负码值混淆；函数名拼写错误。
- `cs1237_write_reg()` 最长忙等 2 秒、`c1237_read_adc()` 最长忙等 110ms，全部空转 CPU。
- 时钟脉冲没有保护：SCLK 高电平超过约 100µs 芯片会掉电（凭记忆，未核对数据手册），被中断或线程切换打断就可能触发。
- `cs1237_init()` 写配置不检查结果，芯片不在也看不出来。

**修改**

- 等就绪改成等 200ms 并让出 CPU（`delay_ms`），初始化等 3000ms（板上实测上电后第一次就绪约 308ms）。
- 接口统一返回 0 / -1（超时）/ -2（参数错误），数据走指针；`read_adc` 做 24 位符号扩展；`c1237_read_adc` 改名为 `cs1237_read_adc`。
- 每个时钟脉冲高电平期间关中断（`rt_hw_interrupt_disable/enable`）。
- `cs1237_init()` 写后读回比较，读回不一致或超时则 `init_ai` 不启动任务。
- 新增 `cs1237_first_ready_ms()`、`cs1237_init_ms()` 诊断接口。

**板上实测数据**：写配置后约 100ms 第一次就绪；转换周期 100ms；就绪后不读，DOUT 一直保持低电平（600ms 以上）；上电后第一次就绪约 308ms。

**行为变化**：读寄存器和读数据不再有"0 表示失败"的歧义。

**验证**：100 次读寄存器全部成功；开机初始化通过（首次就绪 308ms、初始化 616ms）；`ai_test` 连续三次全过。

**待修改（已知限制）**：SCLK 高电平掉电门槛是凭记忆，需核对数据手册；选通后 500ms 不能缩短（浮空输入下满量程到零的台阶 300ms 时仍差 6.6 万码，400ms 才稳）。

### 9.4 采集任务和诊断互相覆盖通道选通（663d47a）

**问题**：`ai_test sel`、`ai_scan` 和采集任务同时操作 CD4051 地址线，读到的是别人的通道。

**修改**：新增 `ai_hold(1/0)`，诊断命令先暂停任务再改选通；`ai_hold` 在任务没启动时不等待。

**验证**：暂停后扫两遍，两遍一致；J-Link 读 GPIO 寄存器核对 8 个通道地址线。

**未验证**：数值准确度（没有标准信号源，不知道板上贴的是电流型还是电压型前端）、拔掉 CS1237 时 init 是否报错、通道号与接线端子的对应。通道 0、1 浮空时稳定饱和，通道 2~7 约 -700 码，原因未知。

---

## 10. 串口

### 10.1 接收缓冲溢出（7151d19）

**问题**：旧 `serial_port_recv()` 每次 `rt_device_read(..., 2048)`，写进的是 `malloc(256)` 的业务口接收缓冲，循环还会累加，超过 256 字节就是堆溢出。

**修改**：按剩余空间读；缓冲满了把后面的数据读走丢掉，标记超长帧、计数并返回错误；业务口 256 字节、上位机口 1300 字节。

**验证**：`serial_test init` 和 `port1` 通过。**未验证**：超长帧丢帧（需要短接 TX/RX）、UART2 回环。

### 10.2 配置口的槽位被覆盖（7151d19）

**问题**：旧 `init_serial_port()` 把 `serial_port_cfg[option.serial_num]` 改成 230400。`serial_num = 1` 时这个槽位是第二路业务口的配置；`serial_num = 2` 时下标越界，写到 `network_cfg` 里。

**修改**：上位机配置口用固定参数（115200 8N1），编号 `SERIAL_PORT_CONFIG = MAX_SERIAL_PORT_NUM`，**不进 `serial_port_cfg[]`**。

**验证**：`serial_test` 显示端口编号和就绪状态；配置数组未被修改。

### 10.3 串口名未初始化（7151d19）

**问题**：旧代码里 `cnt` 既不是 0 也不是配置口时，`serial_name` 没有赋值，`rt_device_find` 用未初始化字符串。

**修改**：板级 `board_uart` 用定长的设备名表（0=uart2、1=预留空、2=uart1），预留端口直接返回"板子上没有这个端口"。

**验证**：`serial_test` 里预留端口被跳过。

### 10.4 其他

**问题**：每次循环 `malloc`；`deinit` 只释放、不置空；UART5 分支；帧间隔靠固定延时。

**修改**：静态缓冲；去掉 `deinit`；删除 UART5 分支；帧间隔按波特率约 3.5 个字符时间（下限 2ms）；不用 RT-Thread，设备访问全部走 `board_uart`；`CFG_PORT_SHARE_CONSOLE = 1` 时调试期 UART1 留给控制台。

**验证**：`serial_test`；编译 0 错误。

**待确定**：正式版配置口和控制台的按键切换（3 秒内连按 3 次临时打开控制台、10 分钟自动回配置口、不保存；长按 5 秒松手恢复默认并重启）。方案已定，**未实现**。

### 10.5 串口业务线程 serial_port_bll 重写（已修改，配置口板上验证，Modbus RTU 未上板，提交 7331067）

**问题（旧 `serial_port_bll.c`，原样导入的版本）**

- 配置口下标用 `cnt == option.serial_num` 判断，新的 `serial_port` 里配置口编号是 `SERIAL_PORT_CONFIG`（等于 `MAX_SERIAL_PORT_NUM`）；`serial_num` 等于上限时 `mb_serial_cfg[cnt]` 越界。
- `handle_config_tool` 的签名已变（要传应答缓冲大小和本机 IP）；每帧 `malloc(2096)` 不判空；配置口没有发送缓冲，帧不是 `#…*` 时落到 Modbus 分支，会向空指针或已释放的内存写应答。
- RESTART、RESTORE_DEFAULT 不看是否执行成功，直接 `rt_hw_cpu_reset`。
- 没有调用 `init_serial_port`，也不判断端口是否就绪。
- Modbus RTU 完全不检查站号。
- 主站模式线程传的是循环变量 `cnt` 的地址（栈地址传参）；透传模式没有处理；`deinit` 没有调用者，且用 `rt_thread_delete` 强杀线程。

**修改**

- 一个任务（`task_create`，栈 2048，优先级 10），业务层不出现 RT-Thread。`init_serial_port_bll()` 先调 `init_serial_port()`，只给就绪且需要处理的端口建事件；没有需要处理的端口就不建任务，免得空转。
- 业务口：只处理 `SLAVE_MODE`，用 `mb_rtu_handle(mb_slave_bll_ops(), mb_serial_cfg[id].slave.addr, ...)`，按站号过滤，广播地址执行但不应答，CRC 不对不应答。站号不在 1~247 的端口跳过并记日志。主站、透传模式暂不处理，只记日志（主站属于最后一批移植）。
- 配置口：整帧是 `#…*` 才交给 `handle_config_tool(..., NULL)`，应答缓冲是静态数组；只有应答 `STATUS == 0` 的 RESTART、RESTORE_DEFAULT 才在发完应答后等 200ms 再 `sys_reset`（与 udp_bll 一致）。
- 静态缓冲，去掉 `malloc` 和 `deinit`。
- 行为变化：Modbus RTU 现在按站号过滤；暂不实现 `slave.response_delay`（旧代码也没有用）。`CFG_PORT_SHARE_CONSOLE = 1` 时配置口不打开，任务自然跳过它。
- `main` 在 `init_tcp_server_bll` 之后调用 `init_serial_port_bll()`。

**验证**

- 编译：Keil 0 错误。
- 板上（配置口）：临时把 `CFG_PORT_SHARE_CONSOLE` 改成 0，从 COM6 发配置帧，共 6 项：广播搜索、连接、读配置、坏 CRC 不应答、Modbus 帧不应答、截断帧不应答，全部符合预期；另做 400 次连续连接，无异常。测完 `CFG_PORT_SHARE_CONSOLE` 已恢复成 1，该临时改动没有提交。
- 未验证：Modbus RTU 从站上板。UART2 没有接电脑，目前只验证了编译，留待接线后补测（站号取 `mb_serial_cfg[].slave.addr`）；超长帧丢弃也未测。

---

## 11. UDP 配置通道和 e0 网络参数（ddf99ef）

### 11.1 负返回值被当成超大长度

**问题**：`udp_bll.c` 用 `uint16_t len = handle_config_tool(...)` 再接 `if(len <= 0)`。函数返回负数时变成 65535，随后从 2096 字节的缓冲里发出 65535 字节，**把内存内容发到网络上**。新的 `handle_config_tool` 遇到坏帧、CRC 错都返回负数，这个问题会频繁触发。

**修改**：用 `int` 接收，负值表示这一帧不需要应答；静态收发缓冲。

**验证**：UDP 联调里坏 CRC 帧无应答、越界请求回错误码，设备不死。

### 11.2 发完应答立刻复位

**问题**：`RESTART`、`RESTORE_DEFAULT` 在 `sendto` 之后马上 `rt_hw_cpu_reset()`，应答可能还没发出网口。

**修改**：只有命令执行成功（应答 `STATUS == 0`）才复位，发完应答等 200ms，再通过 `sys_reset` 复位。

**验证**：改 IP 后设备在新地址回来；恢复默认后设备自动复位回默认 IP。

### 11.3 接收出错空转

**问题**：`recvfrom` 失败就 `continue`，网卡掉线或 socket 失效时空转占满 CPU。

**修改**：接收带超时，超时和出错分开；出错关闭 socket，等 2 秒再重开。

**验证**：500 次单播请求全部应答，设备稳定。

### 11.4 绑定方式

**问题**：socket 只绑开机时 e0 的 IP，DHCP 没完成或 IP 变化后就收不到包；绑定具体 IP 时可能收不到 255.255.255.255 广播。

**修改**：绑定 `INADDR_ANY` 并打开广播。

**验证**：20 次广播全部应答。

### 11.5 每包 malloc

**问题**：每收一包 `malloc(2096)` 且不判空。

**修改**：静态缓冲。

**验证**：500 次请求后堆占用不变（36944）。

### 11.6 配置里的网络参数没有生效

**问题**：旧代码由 `base/eth.c` 的 `init_eth()` 把 `network_cfg`（静态 IP、掩码、网关、DNS、DHCP）设到 e0 上。这个文件按计划没有迁移，所以 e0 一直用编译时的 DHCP 设置，上位机改了 IP 重启也不生效。

**修改**：新增 `applications/net/net_if.c`，开机把 `network_cfg` 应用到 e0：`auto_ip` 打开 DHCP，否则关闭 DHCP 后设静态四项；四项先全部解析，任何一项不合法都不改 e0。

**验证**：`ifconfig` 显示 `DHCP_DISABLE`、192.168.1.100、网关 192.168.1.1；改 IP 提交并复位后新地址可达。

**注意**：直连电脑、没有 DHCP 服务器时，打开 DHCP 的板子没有 IP，所以现场默认配置用静态 IP。

**未验证**：上位机 WPF 界面本身（没人点按钮）、串口配置通道、4G 方向不会收到配置包（未实测）。

---

## 12. Modbus 从站和 TCP 服务（4d0e5d1 原样导入；已重写，只验证编译）

九个文件与 rtu_s 逐个 `cmp` 一致，暂不参与编译。下面是已分析的旧代码问题，重写时逐条处理（本节的条目修好后请改成「已修改」并补提交号）。

### 12.1 mb_slave.c

1. **地址越界读写。** 范围检查用寄存器地址，访问内存时又换成字节偏移 `holding_registers[addr * 2 - start]`，只有起始地址为 0 才碰巧正确；检查只看 `quantity`，不看请求帧实际长度。
2. **读离散输入用错起始地址**：`mb_data` 里减的是 `start_input_registers_addr`，不是 `start_discrete_inputs_addr`。
3. **写多个寄存器没有长度检查**：`memcpy(data, buffer + 7, quantity * 2)`，`data` 只有 256 字节，`quantity` 来自请求；也没有核对帧里的字节数字段。
4. **读线圈、离散输入的缓冲只有 32 字节**，请求数量没有按协议限制（读位最多 2000、读寄存器最多 125）。
5. `data[index] |= ...` 依赖缓冲预先清零。
6. **每个功能码没有各自的最小长度检查**（RTU 只判 `length < 8`）。
7. **TCP 把一个 `recv` 当成一个请求**，粘包、拆包都会因为长度字段不匹配被丢弃。
8. **站号（从站地址）完全不检查**，总线上任何站号的请求都应答，多个从站会同时回话；广播地址也没有区分。
9. 写线圈、写寄存器只写内存，由 `mb_slave_bll` 每 200ms 同步一次，DO 写入延迟最多 200ms；保持寄存器写进去没人用。
10. **写多个线圈（0x0F）被注释掉**。
11. 异常码靠 -1/-2/-3 约定，和 `mb_data` 的 -1 混用。
12. **`init_mb_slave_bll` 的 `mb_table_t table` 是未初始化的局部变量**，只填了线圈、离散输入、输入寄存器三项，`start_holding_registers_addr` 和 `holding_registers_num` 是栈上垃圾。`init_modbus_slave` 用它 `malloc`/`memset`，可能分配巨大内存失败后对 NULL 操作，直接硬故障。
13. `init_modbus_slave` 的 `malloc` 不判空；`mb_table` 是全局可改的结构，并且位置混在协议核心里。

### 12.2 mb_slave_bll.c

14. `read_pulse(i, &value)` 的类型不对（新接口是 `uint32_t *`），并且只取低 16 位写寄存器——**用户已决定脉冲改成 32 位**。
15. 输入寄存器下标写死 `0x30 + i`，温度 32~47 没有实现。
16. `last_do_status` 局部数组未初始化，靠 `cnt != 0` 绕开第一轮。
17. 整张表每 200ms 由另一个线程同步，DO 写入最多延迟 200ms。

### 12.3 tcp_server.c / tcp_server_bll.c

18. **每个连接开一个线程，参数是栈上局部变量的地址**，`rt_thread_create` 之后立刻离开作用域，能读到正确参数只是运气。
19. `handle_accept_tcp_server` 的参数其实是监听 socket，不是连接 socket；`exist` 从未置 true，**连接数上限根本不生效**，3 个以外的连接照样接入。
20. 每个连接 `malloc` 两个 256 字节缓冲；`into`/`leave` 回调里 `tid` 比较和 `exist` 清理是空的。
21. 只绑 e0 开机时的 IP。
22. `recv` 出错的 `continue;;` 对 `EAGAIN` 空转。
23. `delay_ms(5000)` 重试；`netdev_get_by_name` 失败就直接退出，线程不再复活。

### 12.4 已确认的重写设计（已实现，寄存器布局有调整，见 12.5）

- 协议核心重写成 PDU 处理函数（`mb_slave_pdu`），RTU 和 TCP 只负责各自的帧头尾；长度、范围、字节数检查只写一遍，严格按协议限制。
- 用数据源回调替代 `mb_memory` 数组：读请求直接取最新值，写线圈直接驱动 DO（不再 200ms 同步）。
- 补 0x0F 写多个线圈；RTU 按 `mb_serial_cfg[].slave.addr` 过滤站号，广播地址执行但不应答。
- 返回码用枚举区分"帧不合法不应答"和"回异常码"。
- **寄存器布局（已确认）**：线圈 0~31 = DO；离散输入 0~31 = DI；输入寄存器：AI 0~15（每路 2 个寄存器，32 位有符号，单位×1000，高字在前），温度 16~31（每路 2 个，暂无数据返回 0），脉冲 32~63（每路 2 个，32 位无符号）。上位机的 `ModbusBLL.FillRegList` / `IOStatusViewModel` 目前按旧布局（AI 0~31 单寄存器、温度 0x20~0x2F、脉冲 0x30~0x4F），要同步修改。
- TCP 改成 `select` 单任务、按 MBAP 长度字段分帧（处理粘包拆包），最多 3 个连接，超出关闭新连接；绑定 `INADDR_ANY`。
  **前置条件**：当前 `.config` 没有开 `RT_USING_POSIX_SELECT`，`select.c` 不在工程里，必须先打开该选项并重新生成工程（`RT_USING_POSIX_SELECT` 会自动选上 `RT_USING_POSIX_POLL`）。或者改为每连接一个线程并正确管理状态。
- 串口从站部分放到串口业务线程重写时做。

### 12.5 重写记录（提交 36f8b2a、cb60f01；Modbus TCP 已上板验证，RTU 帧层只验证编译）

编译结果：Keil 0 错误、11 个警告（与之前相同的既有类别，新增代码没有新警告）；Program Size：Code=267586 RO-data=47262 RW-data=1060 ZI-data=67964。

**已修改（对应 12.1~12.3 的条目）**

- 1~6、11~13：`mb_slave.c` 重写成 `mb_slave_pdu()`，只处理 PDU。每个功能码先查长度和字节数字段，再查数量上限（读位 2000、读寄存器 125、写寄存器 123、写线圈 1968），最后查地址范围；范围统一用寄存器地址，并用 32 位运算防溢出。删除全局 `mb_table`、`mb_memory` 和 `malloc`，未初始化的 `mb_table` 不复存在。应答直接按位填写，不再依赖缓冲预先清零。异常直接写成异常 PDU，不再用 -1/-2/-3 约定。
- 7：TCP 按 MBAP 长度字段分帧（`mb_tcp_frame_len`），粘包和拆包都能处理；协议标识非 0 或长度字段超出范围时关闭连接。
- 8：`mb_rtu_handle` 按传入的站号过滤，广播地址 0 的请求执行但不应答，CRC 不对不应答。串口业务线程还没有接入，站号取自 `mb_serial_cfg[].slave.addr` 的部分留到串口业务线程重写时做。
- 9、14~17：删除 200ms 同步线程和 `mb_memory` 数据副本，读请求直接调用 `read_digital`、`read_analog`、`read_pulse`，写线圈直接调用 `write_digital`，没有延迟；`last_do_status` 随之删除，脉冲改为 32 位。
- 10：补 0x0F 写多个线圈，先检查完所有条件再写，不会写一半。
- 18~23：`tcp_server.c` 重写成单任务超时轮询（`SO_RCVTIMEO`，监听 5ms、连接 2ms，见 12.5 末尾的非阻塞说明），不用 select，不需要打开 DFS 和 POSIX。连接用静态表管理，上限 3 个，超出直接关闭新连接，不再有栈地址传参的问题；缓冲静态分配（每连接 512 字节）；绑定 INADDR_ANY；监听失败每 2 秒重试，不再因找不到 e0 而退出；`recv` 返回 EAGAIN 时正常等待。

**行为变化**

- 输入寄存器布局：与 12.4 和交接文档里「槽位号」的写法不同，按用户确认的常规设计，每路一个 32 位值占 2 个寄存器、高字在前：AI 0~63（有符号，×1000）、温度 64~127（暂无数据，读 0）、脉冲 128~191（无符号），共 192 个寄存器。上位机要按新布局同步修改。
- 读 DI、DO 超出硬件通道数返回 0；写 DO 超出硬件通道数回非法数据地址（`coil_write_num`，批量写不会写一半）。
- AI 通道最近一次采样失败（`read_analog` 返回负数）回异常码 0x04，不返回假数据。
- 保持寄存器（0x03、0x06、0x10）没有数据，请求合法也回非法数据地址。
- TCP 单元标识不做限制，应答原样带回。
- 单次读输入寄存器上限是协议规定的 125，读全部 192 个要分批。

**风险与待办**

- **已修改**：lwip 的 `RT_LWIP_TCP_PCB_NUM` 原来只有 4，3 个 Modbus 连接加关闭后的 TIME_WAIT 就接近上限，之后上云的 MQTT 还要占一个。按用户决定调到 8（`.config` 的 `CONFIG_RT_LWIP_TCP_PCB_NUM` 和 `rtconfig.h` 同步改；`RT_MEMP_NUM_NETCONN` 保持 8，不超过 PCB 总数，满足 lwip 的自检）。行为变化：TCP 连接数上限变大，会多占一些 RAM，具体数值以编译后的 Program Size 为准。
- **已修改**：`main` 在 `init_udp_bll` 之后调用 `init_tcp_server_bll()`，Modbus TCP 从站随开机启动（端口取 `mb_tcp_cfg.port`）。
- **板上验证（Keil 0 错误，Code=272352）**：自写脚本从电脑发 Modbus TCP 请求，37 项全部通过（01/02/04 读、05/0F 写并读回、异常码 01/02/03、写 DO4 回非法地址、0F 跨硬件通道不写一半、保持寄存器回 02、粘包、拆包、非法协议标识关闭连接、第 4 个连接被关闭、释放后可重连）；连续 8 轮每轮 37 项全过；300 次快速「连接、请求、断开」0 失败。**未验证**：AI 数值准确度（板上 AI0、AI1 读到 40160 即满量程码，其余为 0，与接线有关，未核对）、长时间运行、MQTT 并存时的 PCB 占用。
- `init_tcp_server_bll` 还没有接入 `main`（要在 init_io、init_ai 之后调用），所以没有上板测试。
- 非阻塞 socket 在板上不可用：`ioctlsocket` 的 `FIONBIO` 和 `F_SETFL` 都返回 -1、errno 45（ENOSYS，`ERROR_BASE_NO` 为 7，7+38），监听 socket 一直是阻塞的，服务任务卡在 `accept`，同一连接第二个请求起无应答。根因没有验证（怀疑 libc 与 lwip 的 `_IOW` 展开、`O_NONBLOCK` 取值不同，仅是推断）。**已改**：改用 `SO_RCVTIMEO` 做超时轮询（监听 5ms、连接 2ms，超时返回 EAGAIN，udp_m 已用同一办法），板上冒烟和前 30 项功能测试通过。注意 libc 的 `ERROR_BASE_NO` 为 7，EAGAIN 是 18、ECONNRESET 是 111。

### 12.6 以太网驱动死循环（BSP 原有问题，提交 f441172）

**问题**：`libraries/HAL_Drivers/drivers/drv_eth.c` 的 `rt_stm32_eth_tx` 里 `while (EthHandle.Lock == HAL_LOCKED);`。头文件 `stm32f4xx_hal_eth_legacy.h` 中 `Lock` 不是 volatile，armclang 把读取提到循环外，反汇编为读一次 `EthHandle+0x45`、等于 1 就进入 `B 0x08032d08`（跳回自己）；空转又不让出 CPU。板上 TCP 测试中网络栈整体卡死：J-Link 三次暂停 PC 都在 0x08032d08，此时 `Lock` 实际为 0、`State` 为 1，ping 也不通。触发靠时序，UDP 联调的 500 次单播没有碰上。

**修改**：改为通过 volatile 指针每次重新读取 `Lock`，被占用时 `rt_thread_mdelay(1)` 让出 CPU。行为变化：锁被占用时由空转改为每 1ms 睡眠重试，其余不变。谁持锁只是推断（接收线程在 `HAL_ETH_GetReceivedFrame_IT` 持锁时被发送线程抢占），未验证。

**验证**（板上，Keil 0 错误）：完整 Modbus TCP 测试 37 项全部通过；连续 8 轮完整测试每轮 37 项全过；300 次快速「建立连接、请求、断开」0 失败（3.7 秒）；连接数上限（第 4 个被关闭、释放后可重连）通过；压测后 ping 和连接测试正常。局限：修复前没有稳定复现过卡死，所以只能说明修复后未再出现，不能证明死锁已根除；持锁线程的推断仍未验证。
- RTU 帧的接入（串口业务线程）还没做。

---

## 13. 其他尚未迁移模块的已知问题（迁移时处理）

- `base/eth.c` 的 `netdev_auto_change()`：每次进函数都强制把 `system_cfg.netdev_default` 改成 4G 优先（上位机配的以太网优先永远不生效）；"以太网不是默认网卡"的判断写成 `!memcmp(...)`（条件写反，应为 `memcmp(...) != 0`）；用 `memcmp` 比较整个结构体判断同一网卡（应比较指针）；`netdev_get_by_name()` 不判空。网卡策略重写时参考，不照搬。
- `bll/idle_bll.c`：线程优先级 31，每 1 秒喂狗，对 1.6s 超时只有 0.6s 余量。迁移时改为各线程上报、全部正常才喂硬件狗，喂狗周期 300~500ms。
- `protocol/proto_data.c` 的 `storage_proto_data()`：见 7.2。
- `protocol/proto_data.c` 的 `ch_key`：`malloc(32)` 加 `%llx`，最长 42 字符，越界；已决定去掉，改为点位自带 key。
- `iot_cloud/mqtt.c`：基于旧的 mqttclient 库，新工程用 coreMQTT，需要重写。
- `bll/tcp_client_bll.c`、`base/tcp_client.c`：尚未迁移，未分析。
- `config_tool` 的升级路径：见 5.1 遗留。
- `base/cellular.c` 的两个问题（注册函数被注释、先赋值再判空）已在 e0/4G 阶段修掉。

---

## 14. 当前未验证项汇总

- DS1302 备用电池断电保持（需断电几分钟）。
- AI 数值准确度（没有标准信号源）；拔掉 CS1237 时 init 报错；通道号与接线端子对应。
- UART2 回环、超长帧丢弃、上位机串口配置口。
- 上位机 WPF 界面按钮（所有联调都是用上位机真实的通信类，但没有人点界面）。
- coreMQTT 实际连 broker。
- 串口配置口和按键切换（未实现）。
- Modbus 从站和 TCP 服务（未重写）。
- `board_wdt 0` 后约 1.6s 复位（当前物理 WDI 状态未复核）。

---

## 15. 空闲任务 idle_bll、软件看门狗、按键、定时重启（已修改，板上验证；长按 5 秒恢复默认未验证，提交 f88aee3）

**问题（旧 `bll/idle_bll.c`、`base/misc.c`、`base/watchdog.c`）**

- 软件看门狗没有生效：`DEFINED_SOFT_WDG_NUM` 为 0，`check_soft_wdg` 一个通道都不检查，全工程没有任何地方调用 `feed_soft_wdg`。
- 硬件狗喂狗被 `USE_HARD_WATCHDOG` 宏关掉，`feed_hd_wdg` 什么都不做；idle 线程优先级 31、每 1 秒一圈，对 1.6s 的硬件狗超时只有 0.6s 余量。
- 按键 `key_cnt` 只在按下时加 1、松开不清零：累计 6 次采样（不要求连续）就恢复默认；恢复默认不检查返回值，也不重启，新配置要等下次重启才生效。
- `timed_restart` 不判断 `system_cfg.enable_restart`；窗口 `sec ~ sec+3` 没有「只触发一次」的保护，开机落在窗口内会连续重启，秒数 ≥ 57 时窗口跨分钟没有处理（读代码的推断，未上板验证）；读的是 DS1302，不是统一的 `sys_time_get`。
- `netdev_auto_change` 每 20 圈调用一次：网络出口策略已定为暂不做，本次不迁移，见第 13 节。

**修改（用户已确认，已实现；与计划的差异见下方）**

- 新增 `base/soft_wdg.c/.h`（纯逻辑，用 `sys_tick_ms`）：任务注册得到 id，每圈上报；idle 任务检查各任务的上报间隔，默认超时 10 秒；超时记录是哪个任务，然后直接 `sys_reset`，不依赖硬件狗（开发期 WDI 是物理断开的）。
- 新增 `bll/idle_bll.c/.h`：一个任务（`task_create`），400ms 一圈。启动后先 `board_wdt_stop()` 并立刻 `board_wdt_feed()`，之后每圈只在软件狗全部正常时喂狗。`task_create` 失败时不停止硬件定时器的自动喂狗。
- `udp_bll`、`tcp_server_bll`（经 `tcp_server`）、`serial_port_bll` 的任务各加一次注册和每圈上报（已核对三个任务的主循环都有超时，没有无限期阻塞；串口任务没有可用端口时不建任务，也不注册）。
- 运行灯：idle 任务每 1 秒翻转一次 LED0（仍是 1Hz），`main` 的主循环不再闪灯。
- 定时重启：改用 `sys_time_get`，时间未设置时不触发；每秒判断，只在 `hh:mm:ss` 命中的那一秒触发；开机 60 秒内不触发。
- 长按 5 秒恢复默认：要求连续按住，中途松开清零；到 5 秒运行灯常亮提示，松手后调用 `config_restore_default`，成功才 `sys_reset`，失败记日志、不重启。
- **行为变化**：
  - 定时重启现在要求 `enable_restart` 为真。旧代码不看这个开关，只要时间命中就复位；新配置里 `enable_restart` 默认是 false，所以默认不再每天 0:00:00 重启。
  - 恢复默认由「累计按下 6 次采样」改为「连续按住 5 秒」，并且恢复成功后重启。
  - 硬件狗由应用接管，喂狗周期 400ms，且只在软件狗全部正常时才喂。
- 不做：`netdev_auto_change`；按键连按 3 次切换控制台和配置口（会新增 RT-Thread 控制台设备调用，需要用户另行确认，拆成下一步）。

**实现与计划的差异**：idle 任务一圈实际是 250ms（计划写的是 400ms），也是喂硬件狗的周期，对 1.6s 的超时余量约 1.35s；运行灯每 2 圈翻转一次，仍是 1Hz；长按判定为连续 20 圈（约 5 秒）。优先级 25，栈 2048。

**验证**（板上，Keil 0 错误、11 个警告，警告数与之前一致）

- `ps`：`idle_bll`（优先级 25）、`udp`、`tcp_srv`、`serial` 都在，栈使用率 9%~35%。
- 软件看门狗注册：J-Link 读 `item_cnt` 为 3；三个任务的 `last` 每秒增加约 1000，说明每圈都在上报。
- 软件看门狗超时复位：用 J-Link 把 `udp` 的 `last` 写成 0，串口日志出现 `task udp not responding, reset`，板子随后重启，开机日志和 502 端口监听正常。
- 定时重启：只在 RAM 里把 `enable_restart` 打开，重启时刻设成当前时间 + 66 秒（18:08:43），日志在这一秒打出 `timed restart at 18:08:43` 后重启；重启后配置恢复为默认（关闭），Flash 没有被改。
- 运行灯和硬件狗引脚：连续采样 PE2 周期约 1 秒翻转，PB1 在翻转。
- 按键空闲：`key_armed`、`key_hold_loops` 都是 0，`board_key` 为 released，没有误触发。

**未验证**

- 长按 5 秒恢复默认：J-Link 无法按下按键，需要人手按住 5 秒再松手；`restore_default` 会写 Flash，会清掉板上的调试 IP，所以没有用写变量的办法模拟。
- 硬件定时器确实被 `board_wdt_stop()` 停掉、WDI 由 idle 任务喂：只看到 PB1 在翻转，分不出是谁在翻；物理 WDI 当前是否连接也没有复核。
- 软件看门狗只验证了 `udp` 这一项；`tcp_srv`、`serial` 只验证了注册和上报，没有逐个让它们超时。
- `enable_restart` 关闭时不重启（读代码确认，板上没有单独测）；时间未设置时不触发（`SYS_TIME_ERR_UNSET`，没有测）。

---

## 16. MQTT 上云（net/mqtt 客户端、iot_cloud、mqtt_bll）（已修改，本机 broker 板上验证；真实云平台和 4G 未验证，提交 923d8b2）

**问题（旧 `bll/mqtt_bll.c`、`iot_cloud/mqtt.c`、`things_cloud.c`、`pack.c`）**

- `init_mqtt` 连接失败用 `goto CONNECT` 无限重试，线程卡在里面；连上以后没有断线检测，也不会重连。
- 组包用 `strcpy(buf, json_buf)` 写进 2048 字节缓冲，没有长度检查，数据多了会溢出；`malloc` 不判空；`free` 写在 `while(1)` 之后，永远执行不到。
- 下行解析：遍历节点后又按名字 `cJSON_GetObjectItem` 重查一次，多余；数字型下发只写 `double_data`、没设 `data.type`，而 `handle_down_command` 判断 DO 时读的是 `bool_data`。读代码推断：云端发数字 1 时 DO 不会动，只有 `true` 才有效（未上板验证）。
- 键名大小写不一致：上传是小写 `di0/do0/ai0`，下行认大写 `DO0`。
- 通道数用 `option.*_num`，没有取硬件实际通道数；AI 用 `sprintf` 写进字符串，没有长度限制，而 `data.h` 的字符串缓冲只有 10 字节。
- `CHANGE_UPLOAD` 是空函数，什么都不发；`init_mqtt_bll` 不检查 `publish_topic`，为空时每个周期都静默失败。
- 云端下发 DO 走 `digital_action`，会顺带点亮条件动作灯 LED3。
- 取数据靠 `ch_key` 三层循环，已决定去掉。

**修改（用户已确认，已实现；与计划的差异见下方）**

- 新增 `net/mqtt/mqtt_client.c/.h`（连接、重连、订阅、发布、`MQTT_ProcessLoop`，不依赖 config）、`iot_cloud/things_cloud.c/.h`（状态读取、变化判断、组包、下行解析，纯逻辑）、`bll/mqtt_bll.c/.h`（配置校验、上传调度，业务层不出现 RT-Thread）。与计划的差异：这次没有建 `pack.c`（它的 `pack_item` 是给数据池点位用的，随 Modbus 主站迁移再建）；组包用 `cJSON_PrintPreallocated` 直接写进静态缓冲，放不下就失败；`mqtt_bll` 在 `main` 里要先于 `init_idle_bll` 创建，这样软件看门狗先注册上它。
- 单任务，栈 4096，优先级 10；断线后关 socket，按 2 秒起步、30 秒封顶退避重连；每圈上报软件看门狗。
- 缓冲全部静态；组包超长时丢弃这一包并记日志，不再 `strcpy`；下行 payload 拷进静态缓冲并补 `\0`（coreMQTT 的 payload 不带结束符）。
- 启动前校验 `server`、`client_id`、`publish_topic` 非空；用户名、密码为空时不填；keepalive 60 秒；发布 QoS0，订阅 QoS1。
- 上传键名统一大写 `DI0`、`DO0`、`AI0`（AI 仍按字符串 `%.3f` 上传，行为不变）；通道数取 `io_di_count()`、`io_do_count()`、`ai_count()`。
- 下行：认大写 `DO0` 等键，布尔和数字都接受（非 0 为高）；DO 用 `write_digital`，不再点亮条件灯。其他键走扩展回调：Modbus 主站采集点位也要能控制，随主站迁移实现，现在记日志并忽略。
- 变化上传（`CHANGE_UPLOAD`）：DI、DO 变化立即发整包；AI 变化超过预置阈值发整包，阈值先写成编译期常量，之后做成配置；连上后先发一包。
- **行为变化**：
  - 键名由小写改为大写（上传和下行统一）。
  - 数字 1 现在能让 DO 动作。
  - 云端下发 DO 不再点亮条件灯。
  - `CHANGE_UPLOAD` 由空函数改为真正上传。
  - 连接失败和断线会退避重连，不再卡死线程。
- 不做：网络出口策略（先用默认网卡以太网跑通）；数据池上传（`pool_foreach`）随 Modbus 主站迁移接入，现在池里没有数据。
- **待确认**：AI 键名按大写 `AI0` 处理（用户只说了 DO、DI）；变化模式下不另加周期整包保活，若云端需要保活再加。

**验证**（板上，Keil 0 错误、11 个警告，警告数与之前一致）

测试环境：板子直连电脑，没有外网。用 Python 标准库写了一个最小 MQTT 3.1.1 broker（`D:/code/rtu/mqtt_tools/mini_broker.py`，在仓库之外，不入库）。板子复位后用 J-Link 停在 `init_mqtt_bll` 入口，只在 RAM 里写 `mqtt_cfg` 再放行，Flash 没有被改。

- 连接失败退避：主机名解析失败、连接被拒绝两种情况，都按 2、4、8 秒退避重试，线程没有卡死，软件看门狗没有复位。
- 连接、订阅、周期上传（5 秒）：broker 收到 `CONNECT`、`SUBSCRIBE`，之后每 5 秒一包上行。键名大写，DI 8 路、DO 4 路、AI 8 路，等于硬件实际通道数。
- 下行 DO：`true`、数字 `1`、数字 `0`、`false` 都生效，以上行包里的 DO 状态为准；旧代码里数字 1 不生效的问题已修掉。一包里带多个键（`DO2`、`DO3`）也能一起执行。
- 下行异常：`DO9` 越界记日志 `cloud set DO9 failed`；`FOO`、`DO0x` 记「ignored」；非法 JSON 记「not valid json」。都没有影响任务，之后的上行照常。
- 变化上传（`upload_mode = 1`）：连上先发一包；之后空闲的 14 秒内一包都没有；DO 变化后约 1 秒内多出一包，状态跟着变；两路 DO 同时变化只发一包。
- 断线重连：杀掉 broker，板子日志出现 `MQTTRecvFailed`、`mqtt disconnected, reconnect`，退避后重连成功，订阅和上行恢复，软件看门狗没有复位；重连后约 30 秒收到 `PINGREQ`。
- 测完所有 DO 都已回到关闭。

**未验证**

- 网线拔掉或 IP 不可达时，`getaddrinfo`、`connect` 会阻塞多久没有测。这次的失败都很快返回。如果阻塞超过软件看门狗的 10 秒，mqtt 任务会被复位。
- DI 变化触发上传（没有驱动输入）；AI 变化阈值（AI0、AI1 读到的是满量程 40.160，其余 0，与接线有关，没有标准信号源，阈值 0.1 也只是预置值）。
- 域名解析成功的情况（测试里只试了解析失败）；4G 路径；连真实的云平台，键名大写和上行格式是否被云端接受。
- 配置里 `enable` 为 false 时的开机路径没有单独抓日志；长时间运行的稳定性和内存没有测。
- AI 键名按大写 `AI0` 处理是我的理解，用户只说了 DO、DI，需要用户确认。

---

## 17. 条件控制 condition_control（已修改，板上验证；跟随、取反 DI 未验证，提交 e0a38bf）

本节只记条件控制。Modbus 主站（先做 TCP 主站，要新增配置字段）在条件控制提交之后单独记第 18 节。

**问题（旧 `bll/condition_control.c`）**

- 所有规则（大于阈值、小于阈值、跟随 DI、取反 DI、定时）每 100ms 都无条件执行一次 `digital_action`：
  - 目标值没变也会重复写 DO，条件动作灯 LED3 随之反复点亮，灯的含义失真。
  - 同一路 DO 被多条规则、云端下发或 Modbus 同时写时，后执行的覆盖先执行的；`follow`、`inverse` 启用后，该路 DO 的云端和 Modbus 控制 100ms 内就被覆盖。
  - Flash 不会被反复擦写：`io.c` 的 DO 保存是变化后稳定 `DO_SAVE_DELAY_MS` 才写一次，值不变不写（已核对 `do_hold_poll`）。
- 定时规则按 `时 == && 分 == && 秒 ==` 判断，命中的那一秒内每 100ms 执行一次，同一秒约 10 次。`action` 为翻转时，偶数次等于没动（读代码推断，未上板验证）。
- 定时规则读的是 DS1302（`ds1302_get_time`），不是统一的 `sys_time_get`；时间未设置时也会拿到无效时间去比较。
- 阈值比较没有回差，输入在阈值附近抖动时输出会跟着抖。
- 线程栈 1024，用 `rt_thread_create` 直接创建，没有接软件看门狗。
- 通道号没有判断硬件实际通道数，越界靠 `read_analog`、`read_digital`、`write_digital` 各自返回负数。

**修改（用户已确认，已实现；与计划的差异见下方）**

实现与计划的差异：任务栈 2048（计划没写具体值）；规则里的通道号越界检查放在 `channel_ok`，每条规则只记一次日志；翻转动作的边沿触发（见「待确认」）已按我的方案实现，等用户确认。

- 新增 `bll/condition_control.c/.h`，用 `task_create` 单任务，业务层不出现 RT-Thread；每圈 100ms，每圈上报软件看门狗。
- 执行方式按方案 (b)：只在 DO 当前值与目标值不同时才写；只在实际写成功时点亮条件灯（`digital_action`），每圈结束关灯（`indicator_cond(0)`）。
- 定时规则：用 `sys_time_get`，时间未设置时不触发；同一个 `时:分:秒` 只执行一次（记住上次触发的秒，换秒后才允许再次触发）。
- 通道号先和 `io_di_count()`、`io_do_count()`、`ai_count()` 比较，越界的规则跳过并只记一次日志，不每圈刷屏。
- `main` 里在 `init_mqtt_bll` 之后、`init_idle_bll` 之前接入 `init_condition_control()`，让软件看门狗先注册上它。
- **行为变化**：
  - 目标值没变就不再重复写，条件灯只在 DO 真正被改动时才亮。
  - 定时规则同一秒只执行一次，翻转类动作不再偶数次抵消。
  - 定时规则改用 `sys_time_get`，时间未设置时不触发。
  - 任务接入软件看门狗，卡死 10 秒会复位。
- 不做：阈值回差（没有配置字段，要加字段会改配置结构体和上位机，另行决定）。
- **已确认（用户）**：`action` 为翻转（`GPIO_FLIP`）时，大于、小于阈值规则按方案 (b)「只在不同时才写」没有意义（翻转后永远不同）。处理为按边沿触发：条件由不满足变为满足的那一圈翻转一次，持续满足不再翻转。这是对旧行为（每 100ms 翻转）的改动，用户确认「翻转一次就可以」。
- 另外：数据池的 `pool_init` 在 `main` 里还没有调用，Modbus 主站接入前要补上（第 18 节处理）。

**验证**（板上，Keil 0 错误、11 个警告，警告数与之前一致）

测试方法：板子复位后用 J-Link 直接往 RAM 里写规则，Flash 里的配置没有动；用 J-Link 连续读 GPIOD_ODR（PD11~PD14 对应 DO0~DO3）和 GPIOE_ODR 采样。

- 大于阈值规则：AI0 读到满量程 40.16，阈值设 10。规则 0 动作为翻转（输出 DO3），规则 1 动作为置高（输出 DO0）。DO3 翻转了一次后保持，之后连续 21 次采样（每次间隔 2 秒）输出不变，没有每 100ms 翻转一次。DO0 置高后同样保持不变。这说明翻转动作按「由不满足变为满足」的边沿只触发一次，置高动作也没有被反复写。
- 定时规则：把触发时刻设成当前时间加 30 秒（20:25:39，读回规则为 `14 19 27`），DO2 动作为翻转。DO2（PD13）在目标那一秒翻转了一次，之后 11 次采样保持不变，没有出现同一秒内反复翻转。
- 串口日志里没有 `out of range`、`not responding`，软件看门狗没有复位条件控制任务。
- 测试残留：DO 的掉电保持把测试写出的输出存进了 Flash，复位后 DO0、DO2、DO3 又恢复为高。已用 `io_test do` 全部关掉，等保存延时后再复位一次，GPIOD_ODR 读回 0，Flash 里存的也是全关。

**第一次定时规则测试无效**：当时把十进制数直接交给 J-Link，被当成十六进制写入，读回规则是 25 时 85 分，不可能命中，所以那次的结果不算验证。上面的定时规则结果来自改用十六进制写入后的重测。

**未验证**

- 小于阈值规则：代码和大于阈值规则共用同一个函数，没有单独测。
- 跟随 DI、取反 DI：没有办法驱动输入。
- 通道越界的规则会被跳过并只记一次日志：没有测。
- 条件灯 LED3 只在实际改动 DO 的那一圈亮约 100ms：采样间隔是 1~2 秒，抓不到，只确认了它没有常亮。
- 时间未设置时定时规则不触发：读代码确认，没有测。
- 同一路 DO 被多条规则同时控制时的先后覆盖：没有测。

---

## 18. Modbus 主站（先做 TCP 主站）（进行中：TCP 主站收发、入池、下行写入已用本机从站板上验证；数据池上传、串口主站待做；堆内存很紧）

本节先做 TCP 主站。串口主站要等 UART2 接线才能测，排在后面。

**问题（旧 `protocol/`、`base/tcp_client.c`、`bll/tcp_client_bll.c`，以下除特别注明外都是读代码得出，未上板验证）**

- `init_frame`：第一个寄存器未启用或循环到 `MAX_REG_NUM` 时会 `memcpy` 一个没初始化的 `frame`；`frames` 只分配 `MAX_FRAME_NUM`（16）个，帧数超过后会越界；`protocol_poll` 先读 `frames[cnt].enable` 再判断 `cnt >= MAX_FRAME_NUM`，顺序反了；`malloc` 不判空。
- WORD_BIT 分帧基本不可用：`init_word_bit_frame` 里 `p[cnt + i]` 在 `cnt` 已自增后又叠加 `i`，位掩码错位；`bit_mask` 只在定义了 `SUPPORT_PROTO_WORD_BIT` 时才设置，新工程里没有这个宏；`channel`、`bit_mask` 没初始化。
- 响应解析：一帧最多 32 个点，64 位类型要读 128 个寄存器，超过 Modbus 单次 125 的上限，响应数据 256 字节而 `proto_data_t` 只有 128 字节，会溢出；不核对「字节数」字段和实际收到的长度；TCP 解析不核对事务号和长度，也不处理粘包、拆包。
- TCP 主站写命令总是判失败：写响应用 `memcmp` 比较前 12 字节，里面包含 MBAP 长度字段，写多寄存器、写多线圈时请求和响应的长度字段不同。
- 入池：`storage_proto_data` 的局部 `data` 没初始化 `type`、`ratio`，读失败时数值部分是随机值；字符串 `memcpy` 的长度是配置的 `str_size`，没有限制，而缓冲只有 10 字节；`key[32]` 对 64 位设备号和地址拼接会超长（已决定去掉，点位自带 key）；`ratio` 只存进点位，没有地方应用；字节序固定成大端 ABCD，`data.h` 里的字节序枚举没被使用。
- 下行 `handle_write`：按 `tag` 遍历所有通道，`channel` 没设；64 位和 WORD_BIT 类型 `reverse_data` 不处理，会写出未初始化的数据；写的值没有除以 `ratio`。
- TCP 客户端：`tcp_client_recv_link` 断线后先释放 `net_link_mng[cnt]` 再用它的 `ip` 重连（释放后使用）；重连后 `link` 里保存的 `fd`、`send_buf`、`recv_buf` 指向旧的已释放内存；连接失败用 `goto` 无限重试；`SO_RCVTIMEO` 传的是 `int` 不是 `timeval`；接收循环是 N 次「睡 1ms 再 recv」，实际等待超过配置的超时。
- 目标地址、超时、轮询间隔硬编码（`192.168.1.11:502`、1000ms），配置里没有主站要连哪个 IP。
- 线程：`tcp_client_bll` 把栈上 `channel` 的地址传给线程；`free(frames)` 在 `while(1)` 之后永远执行不到；没有接软件看门狗。

**已确认的决定（用户）**

- 顺序：先条件控制（已提交），后主站；主站先做 TCP 主站。
- 条件控制里大于、小于阈值规则的翻转动作「条件由不满足变为满足时翻转一次」已确认，第 17 节的「待确认」随之关闭。
- 配置：新增 `mb_tcp_cfg_t`（TCP 主站），放在 `mb_serial_cfg_t` 之后，变量名 `mb_tcp_cfg`，不放到末尾（还在开发中，要调整）；内嵌已有的 `master_cfg_t`（轮询间隔、超时、点位表），加 `enable`、`ip`、`port`。原来只有端口的 `mb_tcp_cfg_t` 改名为 `tcp_slave_cfg_t`，变量改名为 `tcp_slave_cfg`。
- 一帧最多 125 个寄存器（旧代码是 32 个点）。
- `ratio`：读到的值乘以 `ratio` 再入池，下发时除以它。
- 开发期每次改配置结构都改 `CFG_VER`（先从 1 改成 2）；上位机 `ConfigData.cs` 等结构定稳后再同步一次。

**修改（计划，尚未实现）**

1. 配置改名和新增 `mb_tcp_cfg_t`，改 `CFG_VER`、大小断言、默认值和校验；校验：启用时 IP 非空，端口 1~65535，轮询间隔不低于 200ms，超时不低于 100ms。
2. 帧划分重写，一帧最多 125 个寄存器，全部判空判越界。
3. TCP 主站收发：核对 MBAP 事务号、长度和字节数，处理粘包拆包，断线退避重连，不再释放后使用。
4. 点位入池：点位自带 key，字符串带长度检查，读失败不写数值，值乘以 `ratio`。
5. 下行通过 `things_set_ext_handler` 按 `tag` 找点位写入，值除以 `ratio`；再接数据池上传。
6. `main` 补 `pool_init`，主站任务接软件看门狗。

**风险（开始前的推断，未核对）**

- 新增字段会让 `mqtt_cfg`、`condition_cfg`、`system_cfg` 的偏移后移，`config_blob_t` 预计从 4868 增大到约 6800 字节，以编译时断言为准；旧上位机连新固件会错位。
- `cfg_store_load` 版本号不一致时会拒绝（`config_store.c:79`），拒绝之后的处理我还没读，推断是回到默认配置，板上 Flash 里的调试 IP 192.168.1.30 可能变回默认 192.168.1.100。
- 配置改动期间板上测试用 J-Link 在 RAM 里写配置，不动 Flash。

**进度（配置部分，未提交）**

- 已改：`tcp_slave_cfg_t`（原 `mb_tcp_cfg_t`，只有端口）、新增 `mb_tcp_cfg_t`（`enable`、`ip[20]`、`port`、内嵌 `master_cfg_t`，放在 `mb_serial_cfg_t` 之后）；默认值、校验、应用、导出、`tcp_server_bll` 同步改名；`CFG_VER` 1 改 2。
- 实际大小（用 armclang 报错读出）：`config_blob_t` 4868 变 6824（增加 1956，等于 `mb_tcp_cfg_t`，原有字段大小未变）；`mb_tcp_cfg_t` 1956、`master_cfg_t` 1928、`register_cfg_t` 48、`tcp_slave_cfg_t` 4、`mb_serial_cfg_t` 1940。大小断言已改为 6824。
- 板上：Keil 0 错误、11 个警告；`cfg_test` 全部通过（blob=6824）；`CFG_VER` 变化后板子 e0 的 IP 回到默认 192.168.1.100，原调试 IP 192.168.1.30 丢失，与预期一致。
- 未验证：网络。测试时板子 e0 为 `LINK_DOWN`，电脑以太网口也没有 192.168.1.208，网线或电脑网口状态待查，ping 结果无效。
- 上位机 `ConfigData.cs` 尚未同步，旧上位机连新固件会错位。

**进度（mb_master 逻辑层，已提交 0a360ee）**

- 新增 `protocol/modbus/mb_master.c/.h`（纯逻辑，不碰网络和系统，静态数组，不再 malloc）：帧划分、取值换算、TCP（MBAP）读写请求组包、应答解析；`mb_master_test.c` 是 msh 自测命令 `mb_master_test`，已加入 `protocol/modbus/SConscript`。
- 修掉的旧问题：帧划分不再使用未初始化的 frame，帧数有上限并判越界；一帧最多 125 个寄存器（位点 2000 位），不再按 32 个点；读应答核对 MBAP 长度、协议标识、事务号、单元标识、功能码和字节数；写应答不再比较前 12 字节，改为核对事务号、单元、功能码并比对回显的地址和值或数量，写多寄存器不再总判失败；写值先除以 ratio 再编码，超出类型范围返回错误，不再写出未初始化的数据。
- **行为变化**：暂不支持字符串、WORD_BIT、8 位整型点位，划分时跳过并记日志；同一帧内允许混合位宽（地址连续、设备号和功能码相同即可）；ratio 不是 0 或 1 时，整型点位入池类型改为 DOUBLE，浮点型保持原类型，ratio 为 0 按 1 处理；字节序固定大端 ABCD；功能码 2、4 的点位只读，写请求返回错误。
- 验证（板上）：Keil 0 错误、11 个警告，警告数不变；`mb_master_test` 全部 PASS，覆盖帧划分（连续合并、地址断开、设备号不同、位点、125 上限、不支持点位跳过、帧数上限）、取值换算（16/32 位、浮点、ratio、位点、数据不足）、读请求字节、读应答各类错误码、写请求字节（0x05、0x06、0x10）、值越界、只读功能码、写应答核对。
- 未验证：与真实从站的收发（收发任务还没写）；64 位类型点位只测了划分，没测取值和写入；功能码 0x0F 多线圈写（本版只用 0x05）。

**进度（TCP 客户端、主站业务线程，已写完、编译通过，未上板，已提交 978af3a）**

- 新增 `net/tcp/tcp_client.c/.h`：单连接、静态缓冲，不 malloc；超时用 `SO_RCVTIMEO`、`SO_SNDTIMEO` 配 `timeval`（旧代码传的是 int）；接收按 `sys_tick_ms` 计总超时，并用 `mb_tcp_frame_len` 分帧；连接失败只返回错误，不再 `goto` 无限重试；发请求前 `tcp_client_flush` 丢掉超时后迟到的应答；不再有释放后使用。
- 新增 `bll/mb_master_bll.c/.h`：单任务，栈 4096，优先级 10，每圈和每个等待步长上报软件看门狗；断线按 2 秒起步、30 秒封顶退避重连；读失败只把本帧点位标为无效并保留旧值，连续 3 次超时才主动重连；事务号每次请求递增；点位自带 key（`0.<设备号>.<地址>.<功能码>` 十六进制）注册进数据池，入池类型用 `mb_master_out_type`；`main` 里补了 `pool_init`（在 `init_mb_master_bll` 内调用）并在条件控制之后、空闲任务之前接入。
- 云端下行：通过 `things_set_ext_handler` 按 tag 找点位；回调运行在 mqtt 任务里，不直接收发 socket，放进单槽待写缓冲（`MB_DATA_MUTEX` 保护），由主站任务取走执行。**限制**：只有一个槽，上一个还没发出就来新的会被丢弃并记日志；断线时待写请求作废。
- **行为变化**：`enable` 为 false 或没有可用点位时不建任务；TCP 主站的 IP、端口、轮询间隔、超时全部来自配置，不再硬编码。
- 编译：Keil 0 错误、11 个警告，警告数不变。
- 配置字段偏移（armclang `offsetof` 读出，测试时用 J-Link 在 RAM 里写）：`mb_tcp_cfg_t`：enable +0、ip +1、port +24、polling_interval +28、timeout +32、registers +36；`register_cfg_t`（48 字节）：enable +0、device_id +4、addr +12、reg_type +20、data_type +21、ratio +24、tag +30。
- 未验证：全部收发路径。测试时板子 e0 为 `LINK_DOWN`，电脑以太网口状态为 Disconnected，需要先恢复网线。验证用本机 Modbus TCP 从站 `D:/code/rtu/mqtt_tools/mini_mb_slave.py`（仓库外，不入库）。

**发现的问题：堆内存不足（978af3a 之后板上实测，修复中）**

- 现象：开机后 `free` 显示 total 45360、used 41032、maximum 44344、available 4328；`ps` 里没有 `idle_bll`、`cond`、`mb_master`；启动日志出现 `init_condition_control failed (-2)`、`init_idle_bll failed (-2)`，主站 5 个点位注册也返回 -2（内存不足）。
- 后果：空闲任务没有建出来，软件看门狗和应用接管硬件狗都没有生效，只剩开机时的 300ms 硬件定时器在喂狗（任务创建失败时没有停掉它，所以板子不会被看门狗复位）；条件控制也没有运行。
- 漏查：提交 978af3a 之前只看了编译和 `cfg_test`，没有看 `ps` 和 `free`，提交信息里也没有写。
- 数据：ZI-data 由 f88aee3 时的 71784 涨到 84512。符号表里的静态大户：lwIP `memp_memory_PBUF_POOL` 25731、`validate_test.b` 6824（`cfg_test` 的静态副本，随 `config_blob_t` 增大）、`staging` 6824、`mb_serial_cfg` 3880、`mb_tcp_cfg` 1956、`mb_master_test` 的 `regs` 1920。其中测试用的静态缓冲约 8.7KB 是我加的。lwIP 配置不是本次引入，没有改。
- 修改（计划）：`cfg_test` 的 `validate_test`、`mb_master_test` 的寄存器表改为测试命令执行时 `rt_malloc`、用完 `rt_free`，不改功能代码；改完重新量 `free` 和 `ps`。是否够用未知；不够的话要动 lwIP 的 PBUF 池等配置，由用户决定。
- 实测（测试缓冲移到堆之后）：ZI-data 由 84512 降到 75776，`free` 为 total 54096、used 47240、available 6856，idle_bll 和 cond 已建出；但启用主站后 `init_mb_master_bll` 仍返回 -2：配置读回正确、5 个点位注册通过，失败在 `task_create`，此时 used 49192、maximum 52808、available 4904。推断是堆里没有 4096 字节栈加线程控制块的连续空闲块（碎片情况未验证）。`ps` 里已有线程栈使用率最高 35%（tcp_srv，栈 2048），所以主站任务栈改为 2048（行为不变），改完用 `ps` 看实际使用率；mqtt 任务栈 4096 还没实测，启用 mqtt 时同样可能建不出来。
- 实测（主站栈改 2048 后）：主站任务建出来了（栈使用率 36%），按 2、4、8 秒退避后连上本机从站，从站日志里 3 帧读请求（功能码 3、4、1）循环出现；但这时 `init_idle_bll` 又返回 -2（`ps` 里没有 `idle_bll`），`free` 为 used 49440、available 4656，空闲任务建不出来，软件看门狗和硬件狗接管再次失效。`ps` 里 cond 使用率 12%、serial 9%，空闲任务此前实测 9%，栈都有富余，所以 `idle_bll`、`cond` 的栈由 2048 降到 1024（旧代码空闲任务栈本来就是 1024，行为不变）。
- 发现的问题（data_pool 竞态，读代码确认）：`pool_get`、`pool_foreach` 在加锁之前先取 `now_ms`，期间主站任务刚写入的点位 `tick` 比 `now_ms` 新，无符号相减得到极大值，被误判为 `POOL_EXPIRED`。板上现象：延迟故障撤销后的一次 `pool_dump` 里 `flt` 点位状态为 -7，距上次更新只有几秒，下一次转储恢复正常。修改：`point_state` 改为有符号比较，差值为负不算过期，超过 120 秒才过期的行为不变。验证（板上）：`pool_test` 全部通过（37 项）；主站运行中连续 60 次 `pool_dump`，共 300 个点位读数全部 `state=0`，没有再出现 -7。局限：这个竞态是偶发的，修复前只在故障撤销后的那一次转储里见到一次，没有稳定复现，所以只能说明修复后没有再出现，不能证明已根除。
- 新增的测试命令（在 `data_pool/pool_test.c`）：`pool_dump`（只读，遍历数据池打印点位，浮点按 x1000 的整数打印）、`master_write <tag> <值>`（拼成 `{"tag":值}` 交给 `things_handle_push`，和云端下行走同一条路径，不经过 MQTT）。
- 验证：见下面「验证」一节。

**验证（TCP 主站，板上，Keil 0 错误、11 个警告）**

测试环境：板子直连电脑，从站是本机的 Modbus TCP 从站 `D:/code/rtu/mqtt_tools/mini_mb_slave.py`（仓库外，不入库，可注入异常码、应答延迟、断开连接）。板子复位后用 J-Link 停在 `init_mb_master_bll` 入口，只在 RAM 里写 `mb_tcp_cfg`（5 个点位，连 192.168.1.208:502，轮询间隔 200ms，超时 500ms），Flash 没有动。

- 连接和退避：以太网刚起来时前三次连接失败，按 2、4、8 秒退避，第四次连上，任务没有卡死。
- 帧划分和轮询：从站日志里 3 帧读请求循环出现（功能码 3 地址 0 数量 3；功能码 4 地址 0 数量 2；功能码 1 地址 1 数量 1），符合划分结果。
- 入池：5 个点位 key 为 `0.<设备号>.<地址>.<功能码>`，类型和值都对：UINT16=258、INT16=-2、FLOAT=1.5、BOOL=1；ratio 0.1 的点位入池类型变为 DOUBLE，值 409.8。
- 下行写入（经 `things_handle_push`）：u16=300 写成 0x012C，i16=-5 写成 0xFFFB，scaled=50 除以 ratio 后写成 0x01F4，线圈写 0；下一轮轮询读回的池值和写入值一致。
- 被拒绝的下行：只读点位返回 -2，值超出类型范围返回 -3，不存在的 tag 记日志忽略，非法 JSON 返回 -2；这几种都没有发出请求。
- 故障注入：从站回异常码 2 时，点位状态变为无效（-6）并保留旧值，撤销后恢复；应答延迟 2000ms（超过 500ms 超时）时，连续 3 次超时后主动重连，撤销延迟后恢复；从站主动断开连接后，约 2 秒内自动重连并恢复轮询。
- 内存：反复重连后 `free` 的 used 始终是 49632，没有看到泄漏。

**第 18 节过程中发现并处理的问题**

- 堆内存不足：起因是 `config_blob_t` 增大和我加的测试静态缓冲。`cfg_test` 的 `validate_test` 和 `mb_master_test` 的寄存器表改为 `rt_malloc`，ZI-data 由 84512 降到 75776。任务栈：主站 2048（实测使用率 36%），`idle_bll`、`cond` 由 2048 降到 1024（实测 19%、24%）。
- 漏查的后果：978af3a 提交时没有看 `ps` 和 `free`，那个版本启用主站后 `idle_bll` 和 `cond` 建不出来，软件看门狗没有生效；现在已建出，上面的修改已提交 f7a3bb3。
- `data_pool` 过期判断改为有符号比较（见上）。

**未验证、仍待处理**

- 堆仍然很紧：启用主站时 `free` 为 total 54096、used 49632、available 4464。mqtt 任务栈 4096，与主站同时启用时很可能建不出来，没有验证；lwIP 的 `memp_memory_PBUF_POOL` 约 25.7KB 是最大的静态占用，不是本次引入，改它会影响网络，需要用户决定。
- 数据池上传已做，见下面「数据池上传」一节。
- 云端经 MQTT 真实下发到主站点位没有测，只测了 `things_handle_push` 同一条代码路径。
- 64 位点位的取值和写入、功能码 0x0F、主站长时间运行的稳定性没有测。
- 串口主站没做，要等 UART2 接线。
- 上位机 `ConfigData.cs` 没有同步，旧上位机连新固件会错位。

---

## 19. 内存优化：把应用数据和任务栈移进 CCM（已修改，板上验证；提交 2309825）

**问题（2026-12-02 实测）**

- 主 SRAM 128KB：静态占用 76,880 B（`.bss` 75,776 + `.data` 1,104，来自 `rt-thread.map`），剩给堆 54,096 B。`free` 读到默认配置（MQTT、主站都没启用）下已用 44,888、峰值 47,168、空闲 9,208。启用主站后已用约 49.6KB（第 18 节实测），空闲约 4.4KB；MQTT 任务栈 4096，两个一起启用很可能建不出来（推算，未实测）。
- STM32F407 还有 64KB CCM（0x10000000），工程设置里声明了（`IRAM2`），但 `board/linker_scripts/link.sct` 只有 `RW_IRAM1`，CCM 一个字节都没用。
- 静态大户（`.bss`）：lwIP `memp.o` 38,673、`config.o` 13,659（含 `staging` 6,824）、`tcp_server.o` 2,085、`mqtt_client.o` 1,664、`mqtt_bll.o` 1,312、`udp_bll.o` 1,082、`mb_master_bll.o` 1,076、`things_cloud.o` 516。
- 堆里的线程栈（`ps` 实测的栈大小）：tshell 4096、main 2048、sys workq 2048、io/serial/udp/tcp_srv 各 2048、ai/ec800/at_clnt0 各 1536、idle_bll/cond/tcpip 各 1024，合计约 24KB，加上主站（2048）和 MQTT（4096）会更多。
- `ps` 实测栈使用率（默认配置）：tcpip 55%、tcp_srv 35%、main 33%、erx 32%、sys workq 31%、at_clnt0 28%、cond 24%、udp 20%、ec800/idle_bll/ai 19%、tshell/serial 9%、io 6%。

**已确认的决定（用户，2026-12-02）**

- 先做两项：(1) 纯 CPU 访问的静态数据放进 CCM；(2) `task_create` 创建的任务栈放进 CCM。lwIP 的 PBUF 池、以太网 Tx 缓冲、栈大小调整、测试缓冲用宏关闭这几项这次不做。

**修改**

1. 已核对 DMA 情况：`rtconfig.h` 里只有 `RT_SERIAL_USING_DMA`，没有任何 `BSP_UARTx_TX/RX_USING_DMA`，SPI2、ADC 也没开 DMA；以太网驱动的收发都是 CPU 拷贝（`SMEMCPY`）到自己 `rt_calloc` 出来的 DMA 缓冲。所以应用缓冲和任务栈不会被 DMA 访问。
2. `link.sct` 增加 `RW_IRAM2 0x10000000 0x10000`，按目标文件把 `config.o`、`tcp_server.o`、`mqtt_client.o`、`mqtt_bll.o`、`udp_bll.o`、`mb_master_bll.o`、`things_cloud.o` 的 `+RW +ZI` 放进去，约 21.4KB。串口相关的 `serial_port.o`、`serial_port_bll.o` 仍留在主 SRAM（保守起见，虽然当前没有 DMA）。lwIP 的 `memp.o` 不动。
3. `sys/task.c`：在 CCM 里放一个 24KB 的栈区，用 `rt_smem_init` 管理；`task_create` 的栈和线程控制块从这里分配，用 `rt_thread_init` 建线程；栈区不够时回退到原来的 `rt_thread_create`（主堆）并记日志。新增 msh 命令 `ccm_info` 打印栈区已用和峰值。
4. **行为变化**：无（任务、优先级、栈大小不变）；只有任务栈和部分静态数据的物理位置变了。`rt_smem` 是内核已有接口，不新增 RT-Thread 配置项。

**验证计划（已执行，结果见下）**

- Keil 编译，看 map：`RW_IRAM2` 用量、`RW_IRAM1` 的 ZI 下降、堆总量上升。
- 板上：`free`、`ps`（CCM 任务栈地址在 0x1000xxxx）、`ccm_info`；`cfg_test`、`pool_test`、`io_test`；UDP 配置通道、Modbus TCP 从站、配置口串口帧；J-Link 在 RAM 里启用主站后连本机从站轮询；启用 MQTT 连本机 broker；与基线对比（free 已用 44,888、峰值 47,168）。

**实施结果（2026-12-02，板上验证，Keil 0 错误、11 个警告，警告数不变）**

- 改动文件：`board/linker_scripts/link.sct`（新增 `RW_IRAM2`）、`applications/sys/task.c`（CCM 栈区、`ccm_info`）。`task.h` 接口不变。
- map 对比：`RW_IRAM1`（主 SRAM）静态占用 76,880 → 55,448 B；`RW_IRAM2`（CCM）46,020 / 65,536 B（应用静态数据约 21.4KB + 栈区 24,480 B）；CCM 还剩约 19KB。
- `free` 对比（默认配置，MQTT 和主站都没启用）：total 54,096 → 75,528；used 44,888 → 31,768；available 9,208 → 43,760。已用减少的 13,120 B 正好等于 `ccm_info` 的栈区已用量，说明任务栈和控制块都进了 CCM。
- `ps`：idle_bll、cond、serial、tcp_srv、udp、ai、io 的控制块地址都在 0x1000xxxx；各任务栈使用率与优化前完全一致（tcp_srv 35%、cond 24%、udp 20%、ai/idle_bll 19%、serial 9%、io 6%）。
- 功能回归：`cfg_test` ALL PASS（blob=6824）、`pool_test` ALL PASS、`mb_master_test` ALL PASS；`mbtcp_test.py` 37 项全过（其中包含 4 个连接上限、粘包拆包、非法协议标识）；`mbtcp_stress.py` 300 次快速连接 0 失败，压测后 used 31,856（压测前 31,768，差 88 B），峰值 38,608。
- 主站和 MQTT 同时启用（J-Link 在 `init_mqtt_bll` 入口往 RAM 写 `mqtt_cfg`、`mb_tcp_cfg`，Flash 没动；连本机 broker 和 `mini_mb_slave.py`）：`mqtt` 和 `mb_master` 任务都建出来了，`mqtt` 栈使用率 21%、`mb_master` 36%；`free` 为 total 75,528、used 35,968、available 39,560（优化前只启用主站就是 used 49.6KB、available 4.4KB，MQTT 同时启用很可能建不出来，现在有 39.5KB 余量）；`ccm_info` used 19,648 / 24,480。
- 运行情况：broker 每 5 秒收到一包上行（259 字节），共 34 包，只有 1 次 CONNECT，没有重连；主站连续轮询 417 次；`pool_dump` 三个点位 state=0；`master_write u16 4660`、`master_write coil 0` 写入后读回 4660 和 0；再等约 100 秒，used 仍是 35,968，没有增长。
- 测试结束后板子复位恢复到默认配置，`free` 回到 used 31,768。

**测试方法的坑（以后用 J-Link 往 RAM 写配置时注意）**

- 不能用 `loadbin` 写 CCM（0x10000000 起）：用它写完放行，板子会复位，写进去的配置丢失（对照实验：只设断点、`waithalt`、放行不复位；加上 `loadbin` 就复位）。原因没有查，只知道改用逐字的 `w4` 就没问题。`mem32`、`mem8` 读 CCM 正常。
- 等断点要用 `waithalt <毫秒>`，不要用 `sleep` 干等：断点处停得太久（约 10 秒），放行后软件看门狗发现 udp 等任务 10 秒没上报，会自己复位（这一条是推断，没有单独验证软件看门狗的触发）。
- `DBGMCU_APB1_FZ`（0xE0042008）读出来本来就是 0x1800（IWDG、WWDG 在调试停止时冻结），不用另外写。

**局限和未验证**

- 只把 `task_create` 创建的任务栈放进了 CCM；RT-Thread 自己和驱动创建的线程（tshell 4096、main 2048、sys workq 2048、tcpip 1024、ec800 1536、at_clnt0 1536）仍在主堆，没有动。
- 栈区 24,480 B 是固定值，目前用了 19,648（主站和 MQTT 都启用时）；以后再加任务要先看 `ccm_info`，不够会自动回退到主堆并记日志，回退路径没有实际触发过，没测。
- 栈区不回收（任务不退出）；任务如果退出，它的栈会留在 CCM 里。
- 没有测：Modbus RTU（UART2 没接线）、配置口串口帧（控制台占着 UART1）、UDP 配置通道联调、4G。这些路径用的缓冲没有放进 CCM（串口相关目标文件刻意留在主 SRAM），但没有逐项回归。
- 本次没有做的优化：lwIP `PBUF_POOL`（约 25.7KB，最大的静态项）、以太网 Tx 缓冲、栈大小收缩、测试代码缓冲用宏关闭；CCM 还剩约 19KB，将来可以再放东西。

---

## 20. 数据池上传：主站点位接进 MQTT 上行包（已修改，本机 broker 板上验证；提交 8981986）

**问题**：第 18 节的主站点位只进了数据池，MQTT 上行包里只有 DI、DO、AI，云端看不到主站采到的数据。旧代码 `pack_things_cloud_attr` 是按 `ch_key` 三层数组遍历、用点位 tag 作键名、只打包 `status > 0` 的点。

**修改**

- `iot_cloud/things_cloud.c`：`things_pack_state` 在 DI、DO、AI 之后用 `pool_foreach` 把状态有效（`POOL_OK`）且 tag 非空的点位按 tag 作键名放进同一包：布尔、各整型、浮点、64 位（转 double，大于 2^53 会丢精度）直接放 JSON 数值，字符串放字符串。状态无效或过期的点位不上传（和旧代码一致）。
- 变化上传：`things_state_t` 新增 `pool_sig`，`things_state_read` 遍历数据池按（tag、类型、值字节）算 FNV-1a 摘要，`things_state_differs` 增加摘要比较。数值按类型实际字节数算，不读联合体里没写到的高位。数据池没有初始化时摘要为 0、不打包点位。
- `mqtt_bll.c`：上行缓冲 1024 → 2048（放在 CCM 里，不占主堆）。
- **行为变化**：上行包里多了主站点位；变化上传模式下，主站点位的值变化、或点位变为无效/恢复，也会触发上传。

**验证（板上，Keil 0 错误、11 个警告，警告数不变）**：J-Link 在 `init_mqtt_bll` 入口用 `w4` 写 `mqtt_cfg`、`mb_tcp_cfg`（3 个点位），连本机 broker 和 `mini_mb_slave.py`，Flash 没动。

- 周期上传：broker 收到的包里 DI0~7、DO0~3、AI0~7 之后是 `"u16":258,"i16":-2,"coil":true`，共 290 字节。
- 变化上传：空闲 30 秒收到 0 包；`master_write u16 777` 后立刻收到一包，`u16` 变成 777。
- 故障：从站回异常码 2，约 6 秒后上行包里三个主站点位都消失（只剩 DI/DO/AI）；撤销后点位恢复。
- 内存：used 35,968、available 39,560，`ccm_info` 19,648，mqtt 栈使用率 21%，与上传前相同。

**局限**：变化上传对浮点点位按精确字节比较，没有变化阈值，值每次轮询都抖动的浮点点位会让上传变得很频繁（200ms 一次），要不要加阈值或最小间隔待用户决定；64 位整型转 double；字符串类型点位主站暂不支持，上传路径没测；点位很多时 2048 字节可能放不下，放不下会整包丢弃并记日志（沿用原有行为）；真实云平台、云端经 MQTT 真实下发未测。

---

## 21. DO 的 RESTART_HOLD（已修改，板上验证；提交 b6cd1d1）

**问题**：`do_cfg.out_mode` 有 `HOLD`、`NONE_HOLD`、`RESTART_HOLD` 三个值，8.2 节记过 `RESTART_HOLD` 含义未确认，代码里按 `NONE_HOLD` 处理（上电全关），所以上位机选「重启保持，断电不保持」实际是断电重启都不保持。

**已确认的决定（用户，2026-12-03）**：`RESTART_HOLD` 和 `HOLD` 一样，任何上电都恢复掉电前的电平，不区分复位原因。三个值里 `HOLD`、`RESTART_HOLD` 行为相同，`NONE_HOLD` 上电全关。上位机界面「重启保持，断电不保持」的文字不符，等上位机阶段一并改。

**修改**：`base/io.c` 的 `init_io` 里 `out_mode == HOLD` 改为 `HOLD` 或 `RESTART_HOLD`；运行期落盘（`hold_on`）同走这一路径，不另写。**行为变化**：选 `RESTART_HOLD` 的设备，上电会恢复掉电前电平（原来全关）。

**验证（板上，Keil 0 错误、11 个警告）**：J-Link 在 `init_io` 入口往 RAM 写 `do_cfg.out_mode`（Flash 没动）。`RESTART_HOLD` 下 `io_test do` 置位 DO0、DO2，复位后输出恢复为 `1 0 1 0`；`NONE_HOLD` 复位后 `0 0 0 0`。测试后把 DO 清零并复位，确认 `0 0 0 0`。**局限**：只验证了软复位，没有真正断电；这点和 HOLD 一样，原因是两者共用同一条代码路径。

---

## 22. 网络出口策略 net_egress（已修改，板上验证；4G 上真实 MQTT 未验证；提交 db4bb52）

**问题**

- RT-Thread 的 `NETDEV_USING_AUTO_DEFAULT` 只按链路状态切默认网卡，不看能不能上网。e0 网线插着就一直是默认网卡，MQTT 等走 SAL 的 socket 都跟默认网卡走，4G 不会被用到；`system_cfg.netdev_default` 配置没有任何代码使用。
- 旧 `base/eth.c` 的 `netdev_auto_change` 三个错误（每次强制改配置、判断条件写反、比较整个结构体和未判空），见第 13 节，不照搬。
- 此前验证过（`net_probe`）：SAL 的 socket 创建时记住所属网卡，之后 connect、收发不再看默认网卡；域名解析和 socket 创建都跟默认网卡走。

**已确认的决定（用户，2026-12-03，方案沿用 porting-notes「网络出口验证与待办」）**

- 默认网卡固定为 e0；只在创建 MQTT 等上行连接时，在互斥锁保护下临时切到配置选的出口，解析域名并创建 socket 后立刻恢复 e0。关闭 `NETDEV_USING_AUTO_DEFAULT`（授权改 RT-Thread 配置）。
- 选择规则取自 `system_cfg.netdev_default`：`CELLULAR_CH` 只用 4G（ec800）；`ETH_CH` 只用 e0；`AUTO_CELLULAR_FIRST`（出厂默认）、`AUTO_ETH_FIRST` 先用优先的网卡，它不可用时用另一块。不可用的判断：网卡存在、已 up、链路 up、IP 不为 0。

**修改**

1. 新增 `net/net_egress.c/.h`：`net_egress_init`（建锁、默认网卡固定 e0）、`net_egress_lock(uplink)`、`net_egress_unlock`。`uplink` 为 1 时选出口并切换，没有可用出口返回负数且不加锁；为 0 时只加锁（默认网卡本来就是 e0），给本地 socket 用。
2. `mqtt_transport_connect` 在 `getaddrinfo` 和 `socket` 前后加锁/解锁（连接 connect 之后不用锁）。
3. 本地 socket（Modbus 主站 TCP 客户端、TCP 服务、UDP 配置通道）创建时也用 `net_egress_lock(0)` 包住，避免正好撞上切换窗口，创建到 4G 上。
4. `main` 在 `net_if_init` 之后调用 `net_egress_init`；互斥锁编号加 `NET_EGRESS_MUTEX`；`rtconfig.h` 和 `.config` 关 `NETDEV_USING_AUTO_DEFAULT`。
5. 新增测试命令 `egress_test`。
6. `base/soft_wdg` 新增 `soft_wdg_allow(id, ms)`：任务做已知会阻塞、但耗时有上限的事之前，允许 ms 毫秒内不上报，超过仍判超时（不是永久放行）。`mqtt_bll` 建连前允许 45 秒，`mb_master_bll` 建连前允许 30 秒（socket 创建要等 net_egress 的锁，MQTT 经 4G 解析域名时会占用）。原因见下面「发现的问题」。
7. **行为变化**：出厂默认 `AUTO_CELLULAR_FIRST`，4G 可用时 MQTT 走 4G，连本机局域网 broker 要把 `netdev_default` 配成 `ETH_CH`；以太网不再因 LINK_UP 自动变成默认网卡之外的任何切换。

**限制（设计上不做）**：已建立的 MQTT 连接不会因为出口变化而迁移，断线重连时才重新选；优先网卡恢复后不会主动切回，要等连接断开。

**发现的问题：4G 上建连会触发软件看门狗复位（修改过程中板上实测，已处理）**

- 现象：出厂默认 `AUTO_CELLULAR_FIRST` 时 4G 起来后，MQTT 连局域网 broker（192.168.1.208:1883）经 4G 走，日志出现 `[E/at.skt.ec200x] Socket connect failed`，约 10 秒后 `idle_task: task mqtt not responding, reset`，设备复位。用 `net_probe ec800 192.168.1.208 1883` 单独量，connect 失败前阻塞 18.5 秒，超过软件看门狗的 10 秒。
- 后果：只要 4G 上连不通 broker（地址错、4G 无外网、对端不通），设备会每次建连都复位，进入复位循环。这在加网络出口之前不会发生，因为之前 MQTT 只走 e0。
- 修改：见修改第 6 条。修改后同一场景（4G 优先、broker 只在局域网）观察 90 秒，没有复位，连接失败后按 8、16 秒退避重试，主站同时连在 e0 上正常。
- 局限：45 秒是按这一次实测的 18.5 秒留的余量；4G 信号差、DNS 慢时可能更长，没有量过上限。发布数据、接收在 4G 上是否也会长时间阻塞没有测。

**验证（板上，Keil 0 错误、13 个警告：比之前多 2 个，是 `net_egress.c`、`net_egress_test.c` 里 `sal_low_lvl.h` 的 `socklen_t` 重复定义，与 `net_if.c` 同类）**

- `egress_test`：e0 和 4G 都可用时四种配置各建一个 socket，落点分别是 ec800、e0、ec800、e0，建完默认网卡都回到 e0；本地 socket 在 `CELLULAR_CH` 配置下仍在 e0；加锁解锁 100 次默认网卡不变；ALL PASS。
- 回退：用 `ifconfig e0 0.0.0.0 ...` 把 e0 的 IP 置 0 模拟 e0 不可用（`ifconfig e0 down` 对以太网口没有实际效果），`ETH_CH` 无出口、`AUTO_ETH_FIRST` 回退到 ec800、`AUTO_CELLULAR_FIRST` 仍用 ec800，`egress_test` ALL PASS；恢复 IP 后 ping 通。**没有验证 4G 不可用时回退到 e0**（没有办法在不影响模块的前提下让 4G 不可用）。
- MQTT：J-Link 在 `init_mqtt_bll` 入口往 RAM 写 `mqtt_cfg`、`mb_tcp_cfg`、`system_cfg.netdev_default=ETH_CH`（Flash 没动），连本机 broker 1 次 CONNECT，40 秒内 7 包上行，带主站点位；`pool_dump` 三点位 state=0。
- 其他走本地 socket 的模块回归：`mbtcp_test.py` 37 项全过，`mbtcp_stress.py` 300 次连接 0 失败，主站连 192.168.1.208:502 正常，`netstat` 里 UDP 2025 在监听。内存：used 36,040、available 39,440，CCM 栈区 19,648，mqtt 栈 21%，与之前一致。
- 开机时 e0 链路还没起来，主站和 MQTT 头几次建连会失败（`no usable network egress`、`master connect failed`），随后按退避重试成功，行为符合预期。

**局限和未验证**

- 4G 上真实 MQTT（需要外网 broker，未连第三方服务器）；4G 不可用时回退 e0；真实网线拔插时的出口变化。
- 已建立的连接不迁移，优先网卡恢复后不主动切回（设计如此）。
- 出厂默认是 4G 优先，局域网调试要把 `netdev_default` 配成 `ETH_CH`（上位机系统页有这一项，界面文字未核对）。
- 本地 socket 现在建在 net_egress 的锁里，MQTT 经 4G 解析域名期间会让它们等锁（主站已加看门狗余量，tcp_server 和 UDP 只在开机或重试时建，没有加）。

---

## 23. 掉电检测 power（已修改，板上验证判定逻辑；真实电压和换算比例未验证；提交 479b910）

**问题**

- 旧 `base/inter_adc.c` 的 `check_power_outage()` 读 ADC1 通道 12（PC2，ADC_VIN），`raw < 200` 返回 1，但整个旧工程没有调用它（`bll/idle_bll.c` 里只有被注释掉的 `read_inter_adc1()`），新工程的 `board_adc` 只有一个手动命令。也就是说掉电检测从来没有生效过。
- 阈值的依据不明：原理图第 5 页，VIN 经 30k/3k 分压（÷11）、1k+100nF 滤波、TLV333 缓冲后进 PC2；板子 9~36V 供电。`raw < 200` 对应引脚 0.16V、VIN 约 1.8V，等于电已经没了才报，对欠压没有意义。旧代码注释里的 `1350 → 1.1V` 对应 VIN 约 12V，与分压比吻合。

**已确认的决定（用户，2026-12-03）**：掉电检测的参数按我的建议做，我的建议如下。

- 换算：`VIN(mV) = 引脚(mV) × 11`（分压 33k/3k，来自原理图，没有用实物核对）。
- 判定：`VIN < 7000mV` 为掉电（板子最低 9V 供电，稳压芯片 TPS5430 最低 5.5V，7V 已经是欠压）；`VIN ≥ 9000mV` 为恢复；中间区间保持上一状态（回差 2V）；连续 2 次采样一致才切换，每 250ms 采一次（挂在空闲任务里）。
- 本版只做**状态检测和日志**：提供 `power_vin_mv()`、`power_is_outage()`，状态切换打日志。不上传、不触发其他动作。

**为什么不做「掉电时立刻保存 DO 状态」**：DO 状态本来就在变化后 500ms 内追加写入 Flash，掉电保存只是缩短这个窗口；但 CE1 只有 100µF，掉电后电源轨在几毫秒到几十毫秒内塌掉，250ms 一圈的空闲任务来不及反应，要做就得用 ADC 模拟看门狗中断，这是另一件事，没有做。这是估算，没有在板上量过储能时间。

**修改**

1. `board/ports/board_adc`：新增 `board_adc.h`，`board_vin_mv()` 读 PC2 取 4 次平均、乘 11 返回 VIN 毫伏，读不到返回负数；ADC 通道首次使用时打开，之后不关。
2. 新增 `base/power.c/.h`：`power_judge`（纯逻辑，阈值、回差、去抖）、`power_poll`（读一次并更新状态）、`power_vin_mv`、`power_is_outage`；`power_test` 自测命令。
3. `idle_bll` 每圈调用 `power_poll()`；空闲任务栈 1024 → 1536（见验证里的栈使用率）。
4. **行为变化**：只多了日志和接口；开发板只靠 USB 供电、VIN 端子没接时，开机约 0.5 秒后会报一次掉电。

**验证（板上，Keil 0 错误、13 个警告，警告数不变）**

- `power_test` 的判定逻辑 12 项全过：正常保持、单次毛刺不切换、毛刺被后面的正常采样清零、连续 2 次低于 7V 切到掉电、掉电后 0V 保持、8V 在回差区间保持原状态（两个方向都测）、回差区间采样会清掉恢复计数、连续 2 次高于 9V 恢复、边界 7000 不算掉电、6999 连续 2 次算掉电、9000 连续 2 次恢复。
- 板上实测：只靠 USB 供电、VIN 端子没接，`board_vin_mv()` 读到约 10~30mV（`board_adc` 的原始值 0~4），开机后日志打出一次 `power outage, VIN 11 mV`，之后没有重复打印，符合预期。
- 栈：加了 `power_poll()` 里的 `LOG` 之后，`idle_bll` 栈使用率从 19% 涨到 72%（1024 字节，剩约 280），是 `LOG` 本身要占几百字节栈，以前空闲任务的日志路径没有在正常运行时走过。改成 1536 后实测 48%，CCM 栈区 used 13,120 → 13,632，主堆没变。

**局限和未验证**

- **VIN 端子没有接 9~36V 电源**：÷11 的换算比例和 7V/9V 的阈值只是按原理图推算，没有用真实电压核对；TLV333 缓冲后的实际读数偏差、ADC 参考电压偏差、滤波后的响应时间都没有量。接上电源后要读一次 `power_test` 的 `VIN now` 和万用表核对。
- 只检测和记日志，没有上传、没有保存动作；响应速度（250ms 一圈）不足以在掉电后做 Flash 操作，见上面「为什么不做」。
- 每次判定读 4 次 ADC 取平均，`rt_adc_read` 的耗时没有量，对空闲任务一圈 250ms 的影响应当很小，没有验证。

---

## 24. lwIP PBUF 池缩小（已修改，板上压测；提交 0c48139）

**问题**：lwIP 的 `memp_memory_PBUF_POOL`（`RT_LWIP_PBUF_NUM` = 16 个，每个约 1608 字节，来自 map 的 25,731 字节）是主 SRAM 里最大的单项静态占用。Modbus 帧最大 260 字节，MQTT 包一般几百字节，大多数包用不到 1.5KB 的缓冲。

**已确认的决定（用户，2026-12-03）**：缩到 20KB 或更小，按我的建议做，要压测。

**修改**：`RT_LWIP_PBUF_NUM` 16 → 12（`.config` 的 `CONFIG_RT_LWIP_PBUF_NUM` 和 `rtconfig.h` 同步），池约 19.3KB。没有改缓冲大小：`RT_LWIP_PBUF_POOL_BUFSIZE` 不是 Kconfig 项，改它要动 `rt-thread/` 源码（不入库，得做成补丁），小缓冲加大数量虽然更省，但这次不做。**行为变化**：同时在途的接收缓冲少了 4 个，接收压力大时更容易丢包，TCP 靠重传恢复，UDP 配置通道没有重传。

**验证（板上，Keil 0 错误、13 个警告，警告数不变）**

- map：`memp_memory_PBUF_POOL_base` 25,731 → 19,299 字节；`RW_IRAM1`（主 SRAM 静态）55,448 → 49,080 字节；`free` 默认配置 total 75,512 → 81,896、available 43,624 → 50,056。
- 压测：J-Link 注入配置让 MQTT 经 e0 连本机 broker、主站连本机从站，同时进行大包 `ping -l 1400`（连续发了 69 个，0 丢失）、`mbtcp_test.py` 37 项全过、`mbtcp_stress.py` 300 次连接连续跑两遍 0 失败。压测期间 MQTT 1 次 CONNECT、16 包上行没有断线，主站三个点位 state=0，各任务栈使用率与之前一致，used 36,056。
- UDP 配置通道：压测后 UDP 2025 仍在监听、`udp` 任务正常。**没有用合法请求帧复测**（发了一个非法的 4 字节包，不应答，符合预期），上位机联调没有重做。

**局限和未验证**

- 没有测接收压力极限：多路同时高速收包时 12 个缓冲够不够、会丢多少没有量；UDP 配置通道没有重传，丢了要上位机重发。
- 没有加长时间运行，没有测 4G 路径。
- 没有改缓冲大小（`RT_LWIP_PBUF_POOL_BUFSIZE`）：不是 Kconfig 项，要动不入库的 `rt-thread/` 源码；用小缓冲加大数量还能再省约 4KB 以上，这次不做。

---

## 25. 用控制台串口（UART1，COM7）测 Modbus RTU（已修改，板上验证；提交 c004a16）

**问题**：UART2 的 RS485 电路发送方向不通（硬件问题，见 handoff 第 5 节第 11 条），Modbus RTU 从站和串口主站没法在 UART2 上测。用户提出先用调试串口（COM7，MCU 的 UART1）测。

**修改**

1. `board/ports/board_uart.c` 新增编译开关 `BOARD_TEST_BIZ_ON_CONSOLE`（默认 0）：为 1 时业务口 0 映射到 `uart1`，用来在控制台串口上跑业务口逻辑。**只用于测试，提交的版本必须是 0。**
2. 测试时的限制：UART1 同时是 RT-Thread 的控制台，`board_uart_open` 会替换它的接收回调，shell 收不到输入，日志文本和 Modbus 帧会在同一根线上混着出现；所以测试期间不用 msh，改用 J-Link 看板子状态，测完恢复开关重新烧录。
3. 先测 Modbus RTU 从站（读写、异常码、坏 CRC/别的站号/广播不应答、超长帧丢弃、200 次连续请求），再实现串口主站并测（第 26 节）。
4. **行为变化**：默认编译无变化。

**验证（板上，开关设为 1 的测试版，Keil 0 错误）**：电脑端用 PowerShell 脚本在 COM7 上当 Modbus RTU 主站（`rtu_suite.ps1`），站号 1，J-Link 不改任何配置，Flash 没动。共 38 项全过：

- 读：线圈 0~3、离散输入 0~7、输入寄存器 0~7（AI 每路 2 个寄存器）、脉冲区 128~131、一次读 125 个输入寄存器（上限）、读线圈 0~31（超出硬件通道读 0）。
- 写：单线圈开关并读回、多线圈 0x0A 并读回、多线圈 0x05 写到 DO1~3 范围并读回（结果 0x0A）。
- 异常码：未知功能码 0x07 → 01；保持寄存器读写 → 02（没有数据）；读线圈数量 0 和 2001 → 03；读输入寄存器数量 126 → 03；写线圈值 0x1234 → 03；写 DO4（超出硬件）→ 02；0F 跨硬件边界 → 02 且没有写进去；0F 字节数不一致 → 03；读输入寄存器地址溢出 → 02。
- 不应答：坏 CRC、别的站号（2）、截断帧（3 字节）。广播地址 0：单线圈和多线圈写都执行（读回确认）但不应答。
- 超长帧：300 字节的帧被丢弃，之后合法帧照常应答。
- 连续 200 次请求全部应答。
- 测试后 DO 清零。

**测试中的两个假失败（都不是固件问题）**：1) 控制台串口设备是流模式，`0x0A` 字节会被展开成 `0D 0A`（凡是帧里有 0x0A 的都受影响），脚本里收到后还原；走 UART2 没有这个问题。2) 我把期望值写错了（对 DO1~3 写 0x05、线圈 0 保持 0，结果是 0x0A 不是 0x0B）。

**局限**：UART2 的 RS485 板上电路发送方向不通（硬件，见 handoff 第 5 节第 11 条），RTU 从站没有在 UART2 上验证；控制台串口上 shell 不可用，日志文本和 Modbus 帧混在一根线上；`slave.response_delay`（应答延时）配置项旧代码和新代码都没有使用，没有实现。

---

## 26. 串口 Modbus 主站（已修改，控制台串口加电脑端模拟从站板上验证；UART2 的 RS485 硬件不通，没有在 UART2 上验证；提交 b89b5e1）

**问题**：`mb_serial_cfg[].mode` 为 `MASTER_MODE` 的业务口，串口业务线程（`serial_port_bll`）只记一行「mode is not handled yet, skipped」就跳过，旧工程的 `mb_rtu_master` 没有迁移。`mb_master` 逻辑层只有 TCP（MBAP）的组包和解析。

**已确认的决定（用户）**：主站只做简单的 Modbus 主站（不支持字符串、WORD_BIT、8 位点位，多槽下行不做）；先用控制台串口 UART1（COM7）测，UART2 的 RS485 硬件没通。

**修改**

1. `protocol/modbus/mb_master`：补 RTU 的读请求组包、读应答解析（核对 CRC、站号、功能码、字节数，异常应答返回 -2）、写请求组包（复用 TCP 的 PDU 编码，换成「站号 + PDU + CRC」）、写应答核对（回显的地址和值/数量）；`mb_master_test` 加对应用例。
2. `iot_cloud/things_cloud`：云端下行里不是 DO 的键交给扩展回调，原来只能挂一个，改成最多 3 个，依次尝试，第一个返回 0 的算处理（TCP 主站和串口主站各挂一个）。
3. 新增 `bll/mb_serial_master_bll`：一个任务轮流处理所有设为主站模式的业务口；每个口自己的帧划分、点位、失败标记和待写槽；数据池 key 为 `<通道>.<设备号>.<地址>.<功能码>`（通道：TCP 主站 0，串口 `1 + 端口号`）；发请求前清掉串口里残留的数据，按配置的 `timeout` 等应答，超时或 CRC 错只把这一帧点位标无效、保留旧值；每圈和等待步长都上报软件看门狗；`main` 在 `init_serial_port_bll` 之后调用。
4. 栈：任务栈 2048，放 CCM；CCM 栈区剩余约 4.8KB，加上这个任务后约 2.7KB，要核对 `ccm_info`。
5. **行为变化**：设为主站模式的业务口原来被跳过，现在会发请求；默认配置是从站模式，行为不变。

**验证（计划）**：`mb_master_test`；用控制台串口 UART1 做业务口（`BOARD_TEST_BIZ_ON_CONSOLE`），电脑端用 PowerShell 脚本在 COM7 上模拟 Modbus RTU 从站（可注入异常码、坏 CRC、不应答、延迟），J-Link 在 RAM 里写 `mb_serial_cfg[0]`；`pool_dump` 看点位，`master_write` 测下行写入。

**验证（板上，开关设为 1 的测试版；电脑端 `rtu_slave_sim.ps1` 在 COM7 上模拟 Modbus RTU 从站，MQTT 经 e0 连本机 broker，J-Link 在 `init_serial_port_bll` 入口往 RAM 写 `mb_serial_cfg[0]`（主站模式、轮询 200ms、超时 300ms、7 个点位）和 `mqtt_cfg`，Flash 没动；Keil 0 错误、13 个警告，警告数不变）**

- 纯逻辑：`mb_master_test` ALL PASS，新增 RTU 用例：读请求字节和 CRC、小缓冲拒绝、读应答成功、数据被破坏 → -1、太短 → -1、站号不符 → -3、功能码不符 → -3、字节数不符 → -4、异常应答 → -2、线圈 10 位 = 2 字节、写 0x06 字节和 CRC、写应答回显核对、回显值不符 → -4、坏 CRC → -1、写异常 → -2、写站号不符 → -3、写 0x10 浮点 13 字节和应答、写 0x05 线圈、只读功能码拒绝、值超范围拒绝、小缓冲拒绝。
- 轮询：5 个帧（站号 1 的保持寄存器地址 0~3、输入寄存器 0~1、线圈 1、保持寄存器 10，站号 2 的保持寄存器 0），模拟从站每约 235ms 收到一个请求。MQTT 上行里的点位值全部正确：`u16=258`、`i16=-2`、`u32=65538`、`flt=1.5`、`coil=true`、`scaled=410.6`（4106 × 0.1，float 的 ratio 产生的尾数 410.60000611841679 与 TCP 主站相同）、`u2=258`（站号 2）。
- 下行写入（经 broker 发到 `rtu/down`）：`u16=300` 写成 300、`i16=-5` 写成 65531（0xFFFB）、`coil=0` 写线圈 0、`scaled=50` 除以 ratio 写成 500、站号 2 的 `u2=777`、`u32=123456` 用 0x10 写两个寄存器（0001 E240），写入后下一轮读回的上行值一致。被拒绝的：`flt` 是输入寄存器只读、`u16=70000` 超出范围、字符串值、不存在的键，都没有发请求，值不变。
- 故障注入（每种注入 8 秒后看上行包）：从站回异常码 2、应答延迟 500ms（超过 300ms 超时）、应答 CRC 错、从站不应答、应答站号不符，点位都从上行包里消失（状态无效、保留旧值）；撤销后全部恢复。期间 MQTT 始终 1 次 CONNECT，没有复位。
- 稳定性：连续运行 7 分钟以上、89 包上行，无断线无复位。
- 内存：`ps` 里 `mb_smaster` 栈 2048、使用率 35%~41%，控制块在 CCM。业务口 0 设为主站后串口从站任务不再创建（没有其他业务口），主站任务占了它的位置，CCM 用量没变（13,632）。主站、MQTT、串口主站同时启用时 `ccm_info` 为 20,160 / 24,480（实测）。**估算**：如果两个业务口一个从站一个主站，再加 TCP 主站和 MQTT，约 22.4KB，还剩约 2KB，没有实测。
- 下行转发：TCP 主站和串口主站同时启用，`things_set_ext_handler` 挂两个回调：TCP 主站的 tag `t_u16=300` 经串口主站回调返回 -1 后由 TCP 主站回调写成 0x012C，`t_coil=0` 写成功；串口主站的 tag `u16` 被串口主站认领，没有误写到 TCP 从站；不存在的键被忽略。**两个主站的 tag 要唯一**，重名时先注册的串口主站认领（第一次测试配置里 tag 重名，下行被串口主站拿走，TCP 从站没收到写，这是配置问题，不是 bug）。
- 回归：`cfg_test`、`pool_test`、`mb_master_test` ALL PASS；Modbus TCP `mbtcp_test.py` 37 项、`mbtcp_stress.py` 300 次连接 0 失败；常规版（开关 0）下 `ps` 里 `serial` 从站任务正常，CCM 13,632，堆 available 48,392。

**测试中我自己的脚本 bug（不是固件）**：PowerShell 里 `[byte] -shl 8` 的结果类型还是 byte，会溢出成 0，模拟从站收到的写值只剩低字节（300 → 44），我一度以为是固件把高字节丢了；用 `([int]$b -shl 8)` 修好后值全部正确。另外清理模拟器进程的脚本按命令行匹配，把执行它的 bash 也杀掉了过一次，已限定进程名。

**局限和未验证**

- **UART2 的 RS485 硬件不通，主站和从站都没有在 UART2 上验证**；只在控制台串口（UART1）上测了。
- 只测了一个业务口作主站；两个业务口同时作主站、一个主站一个从站的组合没有测。
- 没有量应答到来前后的转换器切换时间；`slave.response_delay`（从站应答延时）没有实现；主站请求之间的间隔只有配置的轮询间隔，没有「帧间最小静默时间」处理（按 `serial_port_recv` 的约 3.5 字符时间判断帧尾）。
- 云端下行每个业务口只有一个待写槽，满了丢弃并记日志；同一个口的待写请求在轮询间隙执行，最多晚一个轮询周期。
- 不支持字符串、WORD_BIT、8 位整型点位（划分时跳过）；功能码 0x0F 多线圈写没有用上；64 位点位只测了划分。
- 真实 RTU 从站设备、长时间运行（小时级）、`timeout` 很小（接近下限 50ms）时的表现没有测。

---

## 27. 删除不做的串口模式枚举（已修改，板上验证；提交 5ec3c6b）

**问题**：`config.h` 里有 `TRANSPARENT_MODE`（串口透传）和 `TRANSPARENT`/`MBRTU_TO_TCP`（透传方式），新旧代码都没有实现。设成透传只会在日志里打「未处理」，配置校验还会放行，上位机误设时没有明确报错。

**已确认的决定（用户，2026-12-04）**：这两个不做，把这两个值删掉。

**修改**：删除 `TRANSPARENT_MODE` 和 `TRANSPARENT`/`MBRTU_TO_TCP` 枚举；`config_validate` 里串口模式上限改为 `MASTER_MODE`。`config_blob_t` 的大小不变。**行为变化**：Flash 里 `mode` 为 2 的旧配置会因为校验失败回到默认配置；上位机的模式下拉框里没有这一项（上位机阶段再核对 `ConfigData.cs` 和界面）。

**验证（板上，Keil 0 错误、13 个警告，警告数不变）**：`cfg_test` 新增两条「串口模式 2 被拒绝（返回 -7）」「主站模式 1 通过」，ALL PASS（blob=6824）。上位机的模式下拉框没有核对，留到上位机阶段。

---

## 28. 从站应答延时 slave.response_delay（已修改，控制台串口测试版板上验证；提交 f7c67e4）

**问题**：配置里有 `mb_serial_cfg[].slave.response_delay`（上位机界面「回复延时(ms)」，校验范围 0~10000），旧代码和新代码的串口业务线程都没有使用它。很多自动方向的 RS485 转换器发完请求后要几毫秒才切回接收，从站应答太快会被丢掉。

**已确认的决定（用户，2026-12-04）**：要补。

**修改**：`serial_port_bll` 的 `handle_biz_frame` 在发应答前按 `response_delay` 毫秒延时。延时期间每 100ms 上报一次软件看门狗，避免 10 秒的上限（配置允许到 10000ms）把任务判成卡死。广播请求不应答，也就不延时。**行为变化**：默认值 0，行为不变；设了延时的从站应答变慢，延时期间同一个任务上的其他端口（上位机配置口）也被推迟。

**验证（板上，控制台串口测试版，Keil 0 错误、13 个警告，警告数不变）**：J-Link 在 `init_serial_port_bll` 入口往 RAM 写 `response_delay`（Flash 没动），电脑端发读线圈请求，量请求发出到应答首字节的时间。

| response_delay | 首字节时间 | 应答内容 |
|---|---|---|
| 0 | 10~24ms（基线，含约 3.5 字符时间的帧间隔判断和控制台串口） | 正确 |
| 300 | 312~330ms | 正确 |
| 1500 | 1511~1530ms | 正确 |
| 10000（配置上限） | 10041~10059ms，连续 4 次 | 正确，期间没有复位（复位会让注入的延时消失，应答变快） |

**局限**：只在控制台串口上测，UART2 的 RS485 上没验证；延时期间同一个任务上的配置口也被推迟；没有测广播请求（不应答所以不延时，逻辑上不涉及）。

---

## 29. 4G 专用卡 APN 配置 apn_cfg（已修改，板上验证命令生效；真正的专网卡没有验证；提交 244b3b8）

**问题**：配置里有 `apn_cfg`（APN、用户名、密码，各 20 字节），上位机也有这一项，但没有任何代码使用它。at_device 的 EC200X 驱动初始化流程是 `AT+QIDEACT=1` 后直接 `AT+QIACT=1`，中间不设置 APN，用的是模块里已有的值。现场用 APN 专网卡（物联网专用卡）时连不上。实测模块当前 `AT+QICSGP=1` 是 `"cmnet"`、无用户名密码、认证 0，运营商 CHN-CT，4G 能拿到 IP。

**已确认的决定（用户，2026-12-04）**：默认是空，填写了就按填写的配置发 AT 指令。

**修改**

1. `board/ports/cellular/cellular.c`：新增 `cellular_set_apn(apn, user, password)` 和 `cellular_apn_command(buf, size)`。APN 为空不发命令；非空组 `AT+QICSGP=1,1,"APN","用户名","密码",认证`，用户名或密码非空时认证为 3（PAP 或 CHAP），都为空时为 0；字段里有双引号、回车换行或不可打印字符的整条不发并打日志。
2. `packages/at_device-latest/class/ec200x/at_device_ec200x.c`：在 `AT+QIDEACT=1` 之前调用 `cellular_apn_command`，有内容就发这条命令；失败只记警告，不中断初始化。这是 packages 里的改动，保存成 `patches/at_device_ec200x_apn.patch` 并在 `porting-notes.md`、`packages.lock.md` 登记。
3. `main` 在 `config_init` 之后调用 `cellular_set_apn`（4G 初始化线程要 15 秒以上才走到这一步，来得及）。
4. **行为变化**：`apn_cfg.apn` 默认为空，默认行为不变；填写后每次 4G 初始化都会先设置 APN。模块把 APN 存在自己的非易失存储里，所以把 APN 清空后模块仍保持上一次设置的值，不会自动恢复。

**验证（板上，Keil 0 错误、13 个警告，警告数不变）**：J-Link 在 `cellular_set_apn` 入口往 RAM 写 `apn_cfg`（Flash 没动），开机后等 4G 初始化完成，用 `cell_at AT+QICSGP=1` 回读模块里的值。测试前模块原值 `"cmnet","","",0`，运营商 CHN-CT。

| 场景 | 配置 | 模块里的 APN（`AT+QICSGP=1` 回读） | 4G |
|---|---|---|---|
| B：带用户名密码 | `cmnet` / `u1` / `p1` | `"cmnet","u1","p1",3`（命令发出，认证 3） | 数据通道重新激活，拿到新 IP，`egress_test` ALL PASS |
| D：APN 为空 | 空（用户名密码随便填） | 保持 B 的值（没有发命令） | 正常 |
| C：APN 含双引号 `a"b` | 非法 | 保持 B 的值（整组忽略） | 正常 |
| A：只填 APN | `cmnet` / 空 / 空 | `"cmnet","","",0`（用户名密码清空，认证 0），恢复成测试前原值 | 正常，`egress_test` ALL PASS |

最后普通复位（配置为空）模块仍是 `"cmnet","","",0`，说明空配置不动模块。

**局限**：没有真正的物联网专用卡，**专网注册没有验证**；`cmnet` 是模块原值，设成与现网一致，没有验证「APN 错了」时初始化的表现（驱动会重试 5 次后放弃，4G 起不来）；APN、用户名、密码各只支持可打印 ASCII、不含双引号和反斜杠；认证方式固定 PAP 或 CHAP，不能单选；改了 APN 要重启才生效。

---

## 30. NTP 校时（已修改，4G 和以太网两条路都用公网服务器板上验证；提交 77ade5c）

**问题**：设备时间只能靠上位机校时（`config_tool` 的校时命令）或外部 DS1302 保持，没有联网自动校时。

**已确认的决定（用户，2026-12-04）**：占内存很小就做；每次开机连上外网校验一次；NTP 服务器选 3 个阿里、腾讯或其他公共站。

**修改**

1. 新增 `base/sntp.c/.h`（纯逻辑，不碰网络和系统）：`sntp_build_request`（48 字节，版本 4、客户端模式，发送时间戳填一个随机 cookie）、`sntp_parse_response`（核对长度、服务器模式、版本 3/4、LI 不是 3、层级 1~15（0 是 kiss-o'-death）、回显的 cookie、时间在 2024~2100 年之间，处理 2036 年后的时间戳回绕，秒数四舍五入）、`sntp_unix_to_local_tm`（自己实现日期换算，不用 libc）；`sntp_test` 自测命令。
2. 新增 `net/ntp_sync.c/.h`：`init_ntp_sync` 建一个会退出的短任务（栈 1536、优先级 15）。等有可用出口（`net_egress_pick_name`）后依次试 `ntp.aliyun.com`、`time1.cloud.tencent.com`、`cn.pool.ntp.org`（实测 `ntp.tencent.com`、`ntp.ntsc.ac.cn` 经 4G 校时时偶尔失败，换成了更稳的两个，见下面的验证）；域名解析和 socket 创建在 `net_egress_lock(1)` 里（和 MQTT 一样走配置的出口，4G 优先）；每个服务器收包超时 3 秒；一轮 3 个都失败等 30 秒再来，最多 20 轮；成功后换算成本地时间调用 `sys_time_set`，任务退出。msh 命令 `ntp_test` 同步执行一次并打印结果，用于测试。
3. 时区：设备没有时区配置，固定东八区（UTC+8，宏 `NTP_TZ_OFFSET_SEC`）。
4. `sys/task` 新增 `task_create_temp`：会退出的短任务，栈和控制块放主堆、退出后由系统回收；常驻任务仍用 `task_create`（栈放 CCM，不回收，所以短任务不能放 CCM）。
5. `main` 在 `net_egress_init` 之后调用 `init_ntp_sync`。
6. **行为变化**：开机联网后设备时间会被网络时间覆盖（包括上位机之前手动设的时间和 DS1302 的时间）。没有外网（只有局域网）时 20 轮失败后放弃，时间不变。

**验证（计划）**：`sntp_test` 纯逻辑用例；板上用 4G 出口真实访问公共 NTP，对比电脑时间；本机 UDP 123 的假服务器测试异常应答的拒绝（回显 cookie 不对、层级 0、模式不对）和超时；没有外网时的行为；内存。

**方案变更（实测后，2026-12-04）**：按上面的计划做完后板上测试，经 4G 出口时 UDP 版 SNTP 3 个服务器都收不到应答（`recvfrom` 超时，一次 `sendto` 报 `ec800 device socket(0) wait event timeout`）；DNS 能解析。排除运营商：`cell_at AT+QNTP=1,"ntp.aliyun.com",123` 返回 OK，`AT+CCLK?` 的时间与电脑一致。at_device 的 AT 套接字层对 UDP 的收包没有查清（4G 上 TCP/UDP 的实际数据收发之前也没有验证过，只验证过 TCP connect 成功）。所以改成：

- **走 4G 出口（`net_egress` 选出的是 ec800）时用模块自带的 NTP 客户端**：`board/ports/cellular` 新增 `cellular_ntp(server, ...)`，发 `AT+QNTP=1,"服务器",123`，等 URC `+QNTP: <err>,"YYYY/MM/DD,HH:MM:SS±zz"`（时间带时区，单位 15 分钟），err 为 0 才算成功；URC 通过 `at_obj_set_urc_table` 追加注册。时间换算成 UTC 后再按东八区设给设备。`sntp.c` 补 `sntp_tm_to_unix`。
- **走以太网出口时用 UDP SNTP**（上面的实现不变）。
- `net_egress` 新增 `net_egress_pick_is_cellular()` 判断用哪条路。
- `ntp_test [服务器]`：不带参数走配置的服务器列表；带参数只试这一个（测试时指向本机假 NTP 服务器）。

**验证（板上，Keil 0 错误、13 个警告，警告数不变）**

- 纯逻辑：`sntp_test` ALL PASS，覆盖：请求字节、应答解析（正常、小数部分四舍五入、2036 年后回绕、带扩展字段的长包、客户端模式/广播模式/版本 2 拒绝、版本 3 接受、LI=3 拒绝、层级 0/16 拒绝、层级 1/15 接受、cookie 不符拒绝、47 字节拒绝、空指针、时间戳为 0 拒绝、2023-12-31 拒绝、2024-01-01 接受、2100 拒绝）、日期换算（2000 年闰日、2024 年闰日、2100 不是闰年、2038 年、负数拒绝等，含星期和年内第几天）、`sntp_tm_to_unix`（非法日期、非闰年 2 月 29 日、边界、往返）。
- **4G 出口（默认配置）真实公网**：开机后约 10 秒内 `ntp: synced from ntp.aliyun.com via 4g, local time 17:13:08`，与电脑时间一致，之后 `time_test` 显示片内 RTC 和外部 DS1302 都是新时间；任务退出（`ps` 里没有 `ntp`），`free` 与校时前相同（used 31,840），CCM 不变。
- 逐个服务器经 4G 试：`ntp.aliyun.com`、`time1.cloud.tencent.com`、`ntp1.aliyun.com`、`cn.pool.ntp.org`、`time.cloudflare.com`、`ntp.sjtu.edu.cn` 都成功；`ntp.tencent.com` 第一次超时（`-2`，等结果超时）、后来再试成功；`ntp.ntsc.ac.cn` 失败一次（`-3`，模块报同步失败），**之后没有重试过**，所以不知道是偶发还是这个服务器经模块一直不行；两个失败的原因都没查。内置列表用 `ntp.aliyun.com`、`time1.cloud.tencent.com`、`cn.pool.ntp.org`，一轮 3 个都失败才会等 30 秒重来。
- **以太网出口（`netdev_default` 设为 `ETH_CH`，J-Link 在 RAM 里写，Flash 没动）真实公网**：`ntp: synced from ntp.aliyun.com via udp`，UDP SNTP 路径经电脑所在网络出外网成功。
- 本机假 NTP 服务器（`D:/code/rtu/mqtt_tools/fake_ntp.py`，UDP 123）测拒绝：正常应答校时成功；回显 cookie 不对（-4）、层级 0（-3）、LI=3（-3）、模式不对（-2）、年份不对（-5）都被拒绝，**设备时间没有被改动**（先用 `time_test set 2020 1 1` 设成 2020 年，失败后仍是 2020）；服务器不应答超时（-5）。
- 时区：设备本地时间固定东八区，校时后与电脑本地时间一致（17:13:08 对 17:13）。
- **实测发现的两个坑**：1) 经 4G 的 UDP SNTP 3 个服务器都收不到应答（at_device 的 AT 套接字层的 UDP 收包问题，原因没查清），所以走 4G 时改用模块自带的 `AT+QNTP`；2) 模块上报的 `+QNTP` 时间数值是 UTC（后面的 `+32` 只是时区信息，不是「本地时间」），第一版按「本地时间」处理，设备时间差了 8 小时（显示 09:10），已改。
- 没有外网（`netdev_default` 配成以太网且网络出不去）时：不会改时间；这条路径没有等 20 轮（约 10 分钟）测完，只确认任务不阻塞其他功能、内存不涨。

**局限和未验证**

- 4G 上 UDP/TCP 的数据收发（除 NTP 外）没有验证过；MQTT 经 4G 的真实数据收发仍未验证。
- 校时只有秒精度，没有补偿网络往返延迟，误差在 1 秒内。
- 时区固定东八区，设备没有时区配置；校时会覆盖上位机手动设的时间和 DS1302 的时间。
- 20 轮（约 10 分钟）都失败后放弃，之后不再重试，要重启才会再校；运行中不会定时再校。
- `ntp.tencent.com`（第一次超时）和 `ntp.ntsc.ac.cn`（失败一次未重试）的失败原因没查。

---

## 31. 条件控制剩余项验证，并在第一版关闭线程（已修改，板上验证；提交 7a6127b）

**已确认的决定（用户，2026-12-04）**：条件控制第一版不做，代码实现了就行，把这个线程注释掉。把能验证的都验证了，只留必须手工操作的。

**计划**

1. 第 17 节「未验证」里能自动验证的先验证：小于阈值、跟随 DI、取反 DI、通道越界跳过、时间未设置时定时规则不触发、两条规则控制同一路 DO 的先后覆盖。DI 是外部输入，没有信号源；办法是用 J-Link 把 PE7~PE10（DI0~DI3）临时改成输出，用 BSRR 原子驱动电平（不碰 PE0、PE1 的 CD4051 选通线），测完恢复为输入，Flash 里的配置不动。
2. 验证完把 `main` 里 `init_condition_control` 的调用注释掉，保留一个编译开关 `ENABLE_CONDITION_CONTROL`（默认 0）方便以后打开；`bll/condition_control.c`、配置结构、上位机的条件页都保留不动。**行为变化**：第一版固件不再运行条件控制，配置里设了规则也不执行，`ps` 里没有 `cond` 任务，软件看门狗少一个注册项。
3. 内存和 CCM 栈区随之少用一个 1024 字节的栈。

**验证（板上，Keil 0 错误、13 个警告，警告数不变）**

测试方法：复位后 J-Link 在 `init_condition_control` 入口往 RAM 写 `condition_cfg`（Flash 没动），再把 PE7~PE10（DI0~DI3）临时改成输出，用 GPIOE 的 BSRR（原子，不碰 PE0、PE1 的 CD4051 选通线）驱动电平，每步等 1.2 秒读 GPIOD_ODR（PD11~PD14 = DO0~DO3）；测完恢复 `GPIOE_MODER`。AI0 读到满量程 40.16。

- **小于阈值**：规则「AI0 < 100，DO0 置高」满足，DO0 置高；「AI0 < 10，DO1 置高」不满足，DO1 保持低；「AI0 < 100，DO2 翻转」按边沿只翻转一次并保持（连续 5 次采样不变）。
- **跟随 DI**：「DO3 跟随 DI0」，DI0 有效（低电平）时 DO3 置高，无效时回落，连续切换 2 个来回都对。
- **取反 DI**：「DO0 = 取反 DI1」，DI1 无效时 DO0 为高，有效时为低，切回来恢复。
- **同一路 DO 被两条规则控制**：DO1 先跟随 DI2、再跟随 DI3，后面的规则覆盖前面的（DI2 有效、DI3 无效时 DO1 为低，DI3 有效时为高）；和第 17 节「后执行的覆盖先执行的」一致，没有拉锯式抖动（只在目标值不同时才写）。
- **通道越界**：输出通道 9（硬件只有 4 路 DO）、输入 AI20（硬件 8 路 AI）的规则被跳过，日志各一条 `channel out of range ... skipped`，不重复刷屏，DO2 全程没被误写。
- 软件看门狗：测试期间日志里没有 `not responding`。

**没法在板上验证的**：时间未设置时定时规则不触发。`sys_time_set` 拒绝早于 2000 年的时间，开机时 DS1302 或 NTP 又会让时间有效，构造不出这个场景；判断逻辑（`sys_time_get` 返回非 OK 就返回）只在代码里确认过。条件灯 LED3 只亮约 100ms，采样抓不到。

**测试中的一个插曲（不是缺陷）**：场景 B 第一次跑时 DO2 一直是高，是前一场景测试时被掉电保持存进 Flash 的残留，不是越界规则写的；用 `io_test do` 全部关掉、复位确认 `0 0 0 0` 后重跑，结果见上。

**关闭线程**

- `main` 里 `init_condition_control` 用 `ENABLE_CONDITION_CONTROL`（默认 0）包起来，`bll/condition_control.c`、`condition_cfg` 配置结构、上位机条件页都保留不动。把宏改成 1 重新编译就会恢复。
- 验证：`ps` 里没有 `cond`；CCM 栈区 `ccm_info` 由 13,632 降到 12,416（少了一个 1024 字节的栈和控制块）；其他功能不受影响。
- **行为变化**：第一版固件不运行条件控制，配置里设了规则也不执行；软件看门狗少一个注册项。

---

## 32. 第 8 项「把能验证的都验证」的验证记录（2026-12-04，没有代码改动）

**长按 5 秒恢复默认（第 15 节遗留，已验证）**：J-Link 把 PE6（KEY，低电平有效）临时改成输出拉低约 6.5 秒再松开，`GPIOE_ODR` 读回确认 PE6 为低。板子日志出现 `restore_default: key held 5s, config restored to default, restart`，重启后 e0 地址由 192.168.1.235 回到默认 192.168.1.100（ping 的 TTL=255 确认是板子本身；注意电脑上 192.168.1.100 有一个别的设备的静态 ARP 条目，TTL=64，会让两个 IP 看起来都通，排查时要看 TTL）。测完用 UDP 配置通道（`setip.py`：连接、读偏移 97 的 20 字节、写、提交、重启，各步状态都是 0）把 IP 写回 192.168.1.235，重启后保持。这也补上了第 24 节遗留的「UDP 配置通道没有用合法帧复测」。

**条件控制**：见第 31 节。

**全任务负载下的栈使用率（高水位）**：TCP 主站、MQTT、Modbus TCP 从站、UDP 配置通道、NTP、大包 ping 同时运行，期间 `mbtcp_test.py` 37 项、`mbtcp_stress.py` 300 次连接两遍、MQTT 下行、`ntp_test`、全部自测命令（`mb_master_test`、`pool_test`、`cfg_test`、`sntp_test`、`power_test`、`egress_test`）都通过。之后 `ps` 的栈使用率：ec800 19%、idle_bll 48%、mb_master 37%、mqtt 21%、serial 8%、tcp_srv 42%、udp 20%、ai 19%、io 25%、tshell 36%、at_clnt0 28%、tcpip 55%、etx 16%、erx 32%、sys workq 31%、tidle0 9%、main 33%。堆 used 36,056（峰值 42,896）、available 44,032，CCM 栈区 18,944 / 24,480。**这只是我测过的路径的高水位**：4G 上的 MQTT 数据收发、故障恢复路径没有覆盖，实际峰值可能更高。

**栈收缩（用户第 7 项）的结论：这次不做。** 使用率低的（serial 8%、io 25%、udp 20%、mqtt 21%、main 33%、sys workq 31%、tshell 36%）理论上能收，合计约 6KB；但堆空闲 44KB、CCM 剩约 5.5KB，内存宽裕，而栈溢出是最难排查的故障，测量又没覆盖 4G 路径。如果一定要做，建议只动 serial、io 两个各降到 1024（省 2KB）。等用户决定。

**测试代码的占用（用户第 7 项问「测试缓冲多大」）**：所有 `*_test.o` 的静态数据（`.bss`）合计约 1.5KB（`hex_buf` 541、`mb_master_test` 的 plan 320、`test_loop.tx` 300、`store_test.out` 300 等），大缓冲早已改成运行时 `rt_malloc`。真正占的是测试命令的代码：12 个 `*_test.o` 合计约 49KB Flash（code 38,310 + 只读数据 10,548）。建议加总开关 `ENABLE_SELF_TEST`，发布版设 0 把所有自测命令排除（对 Bootloader 的 448KB 应用空间有用）；这会让发布版没有自测命令，是行为变化，**等用户决定**。

**只能手工操作、我没法做的**

- DS1302 备用电池断电保持：要整机断电几分钟再上电看时间是否保持，还要确认板上是否装了备用电池。
- 真正断电再上电的 DO 保持（只做了软复位）。
- 接 9~36V 电源到 VIN 后核对 ÷11 换算和 7V/9V 阈值。
- UART2 的 RS485 硬件：板子发送时量 MAX3485(U26) 的 DI、DE/RE 脚电压。
- AI 数值准确度（需要标准信号源）、拔掉 CS1237 时的报错。
- 硬件看门狗 WDI 的物理连接。
- 真实云平台；真正的物联网专用卡的专网注册；4G 上 MQTT 的真实数据收发（需要公网可达的 broker）。

---

## 33. 自测命令总开关 ENABLE_SELF_TEST（已修改，板上验证；提交 0a96b22）

**问题**：所有自测命令（`*_test.c`）合计约 49KB Flash（code 38,310 + 只读数据 10,548，见第 32 节），发布版用不到，Bootloader 规划的应用空间只有 448KB，需要能一次性关掉。

**已确认的决定（用户，2026-12-04）**：加总开关，默认打开保持现在的行为，发布版设 0 把所有自测命令排除。

**修改**

1. `rtconfig.h` 加 `#define ENABLE_SELF_TEST 1`（英文注释——`rtconfig.h` 里不能写中文，scons 用 gbk 读它会报 UnicodeDecodeError）。
2. 下列文件的内容整体用 `#if ENABLE_SELF_TEST` 包住：`base/ai_test.c`、`base/io_test.c`、`base/power_test.c`、`base/serial_test.c`、`base/sntp_test.c`、`config/config_test.c`、`config/config_tool_test.c`、`data_pool/pool_test.c`、`net/mqtt/mqtt_test.c`、`net/net_egress_test.c`、`net/net_probe/net_probe.c`、`protocol/modbus/mb_master_test.c`、`sys/time_test.c`，以及 `net/ntp_sync.c` 里的 `ntp_test` 命令。
3. 不用 SConscript 过滤源文件：设 0 时这些文件编译成空的翻译单元，链接后不占 Flash，省掉每次切换都要 `scons --target=mdk5` 重新生成工程这一步。
4. 板级调试命令（`board_adc`、`board_led`、`board_lte`、`board_io`、`board_wdt`、`cell_at`、`list`）和 `task.c` 的 `ccm_info` 不受开关影响：它们是现场排障用的，代码量小。

**行为变化**：`ENABLE_SELF_TEST` 为 0 时没有这些命令（`help` 里不出现，输入命令提示 not found），其它功能不变。

**验证（板上，2026-12-04）**：开关为 1 和 0 各编译一次，都是 0 错误、无未定义符号。

| ENABLE_SELF_TEST | Code | RO-data | Code+RO | 警告 |
|---|---|---|---|---|
| 1（默认，改动前的值） | 317,416 | 54,736 | 372,152 | 13 |
| 0 | 276,520 | 43,748 | 320,268 | 11 |

净省 **51,884 字节（约 50.7KB）**，比第 32 节估的 49KB 略多（还带走了 `ntp_test`）。改回 1 后编译结果是 317,416 / 54,736、13 个警告，和改动前完全一致，默认行为没变。

板上：
- 开关 0 的固件：`sntp_test`、`io_test status`、`ntp_test` 都提示 `command not found`；`cell_at AT+CPIN?` 这类板级命令还在，4G 初始化、日志都正常。
- 开关 1 的固件：`io_test status`（DI 8/8、DO 4/4）、`sntp_test` ALL PASS 正常。
- 提交前的固定值是 **1**，发布版改成 0 再编译。

**局限**：`help` 输出太长，没有逐条比对命令列表，只抽查了 3 个自测命令和 1 个板级命令；板级调试命令（`board_*`、`cell_at`、`ccm_info`）和 `list` 仍然编进发布版（约几 KB，现场排障要用），要彻底精简得另开关。

---

## 34. 按键短按切换配置口/控制台（已修改，板上验证；提交 210decb）

**问题**：UART1 是作上位机配置口还是调试控制台由 `CFG_PORT_SHARE_CONSOLE` 编译期常量决定（`base/serial_port.h`），调试时要在控制台看日志、又要用配置口测串口协议，只能改宏重新编译烧录。

**已确认的决定（用户，2026-12-04）**：做按键切换。短按切换，长按 5 秒恢复默认不变；开机默认是控制台。

**修改**

1. 新增 `board/ports/board_console.c/.h`：注册一个只吞数据的空字符设备（`nullcon`）；`board_console_detach()` 把控制台和 shell 都切到空设备（同时关掉 uart1 的两次引用），`board_console_attach()` 切回 `uart1`（`rt_console_set_device` + `finsh_set_device`，重新设 shell 的接收回调）。
2. `board/ports/board_uart.c` 新增 `board_uart_close(id)`：清接收回调、关设备、清 `uart_dev[id]`。
3. `base/serial_port.c` 把配置口的打开代码抽成 `open_config_port()`，新增 `serial_port_config_open()` / `serial_port_config_close()` 供运行时切换；`CFG_PORT_SHARE_CONSOLE` 为 1 时开机仍不打开配置口。
4. `bll/serial_port_bll.c` 新增 `serial_port_bll_config_mode(int on)` 和 `serial_port_bll_config_mode_get()`：切换时用新增的 `SERIAL_PORT_MUTEX` 和串口任务互斥（串口任务读端口、切换动作同时进行会把读缓冲释放掉）；打开时补建事件、置 `port_active[SERIAL_PORT_CONFIG]`，关闭时先清标志再关端口。
5. `bll/idle_bll.c`：`scan_key()` 改为返回 短按/长按；长按（≥20 圈，约 5 秒）仍是恢复默认并重启，短按（1~19 圈，约 0.25~4.75 秒）调用切换。切换前打日志（切到配置口后日志就没有输出了）。配置模式下运行灯常亮，便于分辨当前状态。

**行为变化**：短按按键不再无动作；切到配置口后控制台和日志全部静默（UART1 被配置口占用），再短按一次恢复。

**验证（板上，2026-12-04，Keil 0 错误、13 个警告，警告数不变；代码比改动前多 1,248 字节）**

测试方法：J-Link 把 PE6 临时改成输出、用 BSRR 拉低再松开模拟按键（短按约 0.6 秒、长按约 7 秒），切换后立刻用 COM7 发配置协议帧；状态用 J-Link 读 RAM 里的 `config_mode`、`port_active`、`uart_dev` 和堆使用核对。

- **短按切到配置口**：串口先打出 `key short press: switch uart1 to config port (console off)`，之后控制台完全静默。`config_mode=1`、`port_active[0]=1`、`port_active[2]=1`、`port_on=1`、`console_off=1`。
- **配置口协议**：发 CONNECT 帧（`23 01 00 00 00 00 3A 88 2A`）应答 37 字节、STATUS=0、型号 `RTU100`；发 READ（偏移 97、20 字节）应答 33 字节、STATUS=0、内容是 `192.168.1.235`。连续 3 轮切换每轮都能正常应答。
- **短按切回控制台**：`\r\n` 有 `msh >` 提示符，`ps`、`free`、`version` 都正常；`ps` 里 `serial` 任务一直在（栈 10%）。
- **内存**：修好下面第 2 个问题后，连续 3 个来回 `free` 的 used 一直是 33,368、available 45,336，没有增长（修之前每次切到配置口涨 64 字节）。
- **长按 5 秒恢复默认**（回归测试）：日志 `restore_default: key held 5s, config restored to default, restart`，板子重启，e0 地址回到默认 192.168.1.100；随后用 `setip.py` 写回 192.168.1.235，重启后 ping 通（TTL=255）。
- **软件看门狗**：整个测试期间没有 `not responding`，也没有意外复位。

**验证中发现并修掉的 3 个问题**

1. **切换顺序反了**：第一版先打开配置口、再摘控制台，摘控制台时 `rt_console_set_device`/`finsh_set_device` 各关 uart1 一次，把刚打开的端口又关掉——引用计数归零，`rt_serial_close` 清掉接收回调、关 RX 中断、释放缓冲。现象是数据确实到了芯片（USART1 的 IDLE 置位）但串口任务永远收不到事件，配置帧不应答。改成**先摘控制台、再按配置口参数打开**。
2. **每次切换泄漏一个事件对象**：`serial_port_bll_config_mode` 每轮都调 `init_event`，而 `init_event` 无条件新建事件并覆盖旧指针，每轮泄漏约 64 字节（堆 used 每轮 +64）。把 `sys/event.c` 的 `init_event` 改成已存在就直接返回。
3. **长按恢复默认失效**：`scan_key` 里加的 `key_swallow` 把按满 5 秒后的松手也屏蔽了，`restore_default()` 不再被调用。删掉这个标志，改成松手时按 `key_armed` 区分长按/短按。

**局限**

- 只有串口任务建起来了才能切换（没有可用业务口时直接拒绝，打日志）；配置口打不开会回退到控制台。
- 配置口模式下设备完全没有日志输出（UART1 被配置口占用），只能靠运行灯常亮和短按切回；这一点没有做其它提示。
- 切换时会等串口任务处理完当前一帧（最多几秒，期间软狗放宽 1 秒），没有测过「正好在处理 10 秒应答延时的帧时切回来」这种极端叠加。
- 短按窗口 0.25~4.75 秒；J-Link 模拟时偶发有单次没被识别（可能踩在 250ms 扫描边界），不影响实际按键。
- 配置口和控制台仍是同一路 UART1，UART2 的 RS485 问题（第 5 节第 11 条）未变。

---

## 35. UART2（RS485）在 COM3 上复测：接收正常、发送不到电脑（2026-12-04，没有代码改动）

**背景**：第 5 节第 11 条记录过「电脑→板子通、板子→电脑不通」，当时没量硬件。USB 转 RS485 现在枚举为 **COM3**（原来记录的是 COM6），重新测一遍。

**方法**：COM3 按 115200 8N1 发 Modbus RTU 帧（业务口 0 默认从站、站号 1）；用控制台 `io_test status` 看 DO 是否真的动作；用 J-Link 读串口任务的接收状态、驱动环形缓冲、USART2 寄存器；另加了一次临时的发送字节计数（测完已删除）。

**结果**

- **接收（电脑→板子）正常**：写线圈帧 `01 05 00 00 FF 00 8C 3A` 让 DO0 置高、`01 05 00 00 00 00 CD CA` 再置低，控制台 `io_test status` 的 `DO output` 依次是 `1 0 0 0`、`0 0 0 0`。说明帧能收到、CRC 和站号过滤都对、A/B 极性正确。
- **软件发送正常**：临时计数 `dbg_tx_bytes[0]` 在发一帧读请求后为 **6**，正好是 `01 02 01 00 CRC` 的应答长度；应答确实写进了 uart2。
- **电脑收不到应答**：读 DI `01 02`、读 AI `01 04`、读 DO `01 01` 三帧都不应答，写线圈帧的应答也收不到。
- 驱动侧状态：uart2 设备配置 115200、rx_bufsz 512、tx 64，`rx_indicate` 已挂到 board_uart；接收环形缓冲的读写指针相等（数据已被串口任务读走）；USART2 `SR=0x90`（TXE、IDLE），`CR1=0x202C`（UE、TE、RE、TXEIE、RXNEIE 都开）。
- **结论：固件收发链路都正常，故障在 RS485 的发送方向硬件**——原理图上 UART2 经隔离器 U25 到 U26（MAX3485E/COS13487），DE/RE 由 Q12（MMBT3904）+ R156/R158 从 `UART2_TXD_ISO` 做自动方向控制。DE 不拉高时接收不受影响、发送完全不上总线，和现象一致。DE 不是 MCU 的 GPIO，固件没法绕过。

**待硬件测量（要示波器/万用表）**：板子发送时量 U26 的 pin 3（DE/RE）和 pin 4（DI）电压；检查 Q12、R156、R158 是否贴装、是否损坏；确认 J9 的 A/B 接线和电脑端转换器的 A/B 对应关系（本测中接收正常，极性应该是对的）。

**调试方法备注**：这个 J-Link 环境下 Commander 的 `bp` 断点不生效（打在 `rt_tick_increase` 上也不命中，`waithalt` 一律超时），临时计数比断点可靠。

**固件状态**：调试计数已删除，工作区与提交 `210decb` 一致，重新编译 0 错误、13 警告，Code=318,664（与提交版本相同），已烧录；调试 IP 仍是 192.168.1.235，控制台 COM7。

---

## 36. 收尾决定与清理（2026-12-04，代码改动：删除临时调试命令）

**用户决定（2026-12-04）**：

1. **栈收缩不做**：维持第 32 节的结论，任务栈保持现状。
2. **临时调试命令 `uart2_tx` 删除**：`board/ports/board_uart.c` 恢复原样（同时去掉为它加的 `<stdlib.h>`、`<string.h>` 和 600 秒上限）。重新编译 0 错误、13 警告，Code=318,664；已烧录，`uart2_tx` 提示 `command not found`。
3. **发布版 UART1 默认作配置口**：发布时把 `base/serial_port.h` 的 `CFG_PORT_SHARE_CONSOLE` 改成 0，开机即配置口，短按仍可临时打开控制台。**调试期保持 1**（开机控制台），仓库提交的值是 1。
4. **网络出口固定，不做回退**：出口只用 `system_cfg.netdev_default` 明确选中的 `CELLULAR_CH` 或 `ETH_CH`；`AUTO_ETH_FIRST` / `AUTO_CELLULAR_FIRST` 两种带回退的模式保留枚举但不推荐、不验证。4G 不可用时不自动切到 e0，MQTT 建连失败就按失败处理。

**UART2 硬件结论补充（第 35 节的后续测量，没有代码改动）**

- 断电量：R151 两端 4.7k 正常；U26 第 3 脚到 GND_ISO 为高阻（无短路）；Q12 的 C-E 100 多 kΩ 且持续上升（万用表在给电路电容充电，没有击穿）。
- 发送期间：U26 第 4 脚 DI ≈ 0V（隔离器送数据正常）；第 3 脚 DE = 0.x V；**Q12 基极（1B）= 0.7V**。
- **原因**：基极由 R150 4.7k 上拉到 VISO_3V3，经 R158 1k 接 TXD。TXD 发数据为低时基极仍有约 0.58V 分压，MMBT3904 已经导通并被 BE 结钳在 0.7V，集电极把 DE 拉低；DE 起不来，发送器始终关闭。接收方向不受影响（RE 同时为低），所以一直表现为「能收不能发」。
- **正常参考值**：空闲 DE≈0V；连续发 `0x00` 时 DE 万用表平均≈3.0V（示波器上 3.3V 占约 90%）；发 `0x55` 平均≈1.6V；发送期间 Q12 基极应 ≤0.3V。
- **三种改法**：① 基极对 GND_ISO 加 1k 下拉（基极降到约 0.32V，最快）；② Q12 换 2N7002（SOT-23 引脚兼容，Vgs(th) 0.8~1.5V，0.58V 时可靠关断）；③ 把 R150 从基极节点挪到 TXD 节点（基极直接到 0V，最正确但要改线）。
- 该硬件问题未解决前，Modbus RTU 从站/串口主站在 UART2 上无法验证；固件逻辑已在控制台串口上验证过。

---

## 37. Modbus TCP 主站模拟测试（无代码改动）

**目的**：验证固件的 Modbus TCP 主站（`bll/mb_master_bll`）能连接远端从站、按配置轮询、读写点位。

**方法**：电脑上跑 `D:/code/rtu/mqtt_tools/mini_mb_slave.py`（监听 0.0.0.0:502，保持寄存器 `hold[0]=258`，可注入延迟/异常）；通过 UDP 配置通道把板子的 `mb_tcp_cfg` 写成：启用、`192.168.1.208:502`、轮询 1000ms、超时 1000ms、一个点位（unit 1、功能码 03、地址 0、UINT16、tag `T0`）。配置整块的偏移由上位机结构体反射算得：`ConfigBlob.mbTcpMasterCfg = 4404`，点为 `mb_tcp_cfg+36`，每个点位 48 字节。写完 COMMIT、重启。

**结果**

- 模拟器日志：`connect from 192.168.1.235:49153`，随后每秒一次 `read unit 1 func 3 addr 0 num 1`，与配置的轮询间隔一致。
- 读：数据池 `pool_dump` 显示 `0.1.0.3  tag=T0  type=3  value=258`，与模拟器 `hold[0]` 一致。
- 写：`master_write T0 1234` → 板上返回 `master write T0 ok`，模拟器收到 `write reg addr 0 = 0x04D2`（1234），之后读回也是新值。
- 主站建连走默认网卡（e0），不经过 `net_egress` 的出口选择，局域网直连不受 4G 优先配置影响。

**测试后已恢复**：`mb_tcp_cfg.enable` 写回 0 并 COMMIT、重启；模拟器进程已停止。板子调试 IP 仍是 192.168.1.235。

**局限**：只测了一个 UINT16 保持寄存器点位的读写；多点位合并请求、超时重连（`TIMEOUT_RECONNECT`）、异常应答处理没有注入测试；没有连真实的第三方从站。

---

## 38. 上位机通信层对板实测（无固件改动）

用上位机自己的 `Communication.dll` 写了一个小的命令行程序，对板子的 Modbus TCP 从站（192.168.1.235:502）跑了一遍：

- DI 前 8 位全 0；DO 读回 `1 0 0 0`（测试前 DO0 处于保持状态）；
- `AI0 = 40.16`、`AI1 = 40.16`（未接信号的满量程值，和之前一致）；`TEMP0 = 0`、`PULSE0 = 0`；
- 写线圈：写 1 读回 True、写 0 读回 False，写方向正常；
- 一次读 200 个寄存器时，固件正常回异常应答 `0x84`、异常码 `0x03`，上位机的 `ModbusTcp` 能识别并抛出，不再把异常应答当数据解析。

**顺带修掉的上位机问题（提交在 Tool 仓库）**：DO 点按慢（UI 线程阻塞 350ms、轮询间隔长）、点按后的勾选抖动（`regList` 旧值被 500ms 刷新刷回）。修法：去掉 UI 阻塞、缩短轮询间隔、写线圈后同步 `regList`。

---

## 39. 设备状态命令（STATUS）和上位机状态页（已修改，板上验证命令；上位机页面编译验证）

**问题/目的**：上位机要加设备状态页，显示 4G 模块、以太网、MQTT、Modbus 主/从站状态。

**决定（用户，2026-12-04）**：状态不走 Modbus（寄存器空间和语义都不合适，IO 已占 192 个输入寄存器），在配置协议里新增 `STATUS` 命令返回定长结构；Modbus 继续只给外部 PLC/组态用。

**修改（固件）**

1. `config/config_tool.h`：`cfg_cmd` 增加 `STATUS_CMD = 9`；新增 `tool_status_t`（152 字节，pack 4：运行时间、MQTT 端口、标志位、串口主站标志、4G IP、以太网 IP/掩码/网关、MQTT 服务器、版本、保留）和 `CFG_STATUS_*` 标志位；新增 `config_tool_set_status_hook()` 回调注册。
2. `config/config_tool.c`：`STATUS` 命令调用注册的采集回调，把结构体拷贝进应答的 DATA。
3. 新增 `sys/device_status.c/.h`：从 netdev（e0、ec800）、`mqtt_client_is_connected`、各 BLL 的运行标志采集状态；`main` 启动时注册回调。
4. 各 BLL 增加运行状态查询：`tcp_server_bll_running`、`serial_port_bll_running`、`mb_serial_master_bll_running`、`mb_master_bll_connected`。

**验证中发现并修掉的问题**：第一版把 `out + DATA`（偏移 6 字节）直接当 `tool_status_t *` 写，`uint32` 字段落在非 4 字节对齐地址，触发 **usage fault（SCB_CFSR_UFSR:0x100 UNALIGNED，udp 线程）**，板子死机（ping 不通、控制台无输出），靠 J-Link 复位恢复。改为先填栈上的对齐结构体，再 `memcpy` 到帧里。

**验证（板上）**：重置后读 `STATUS`，应答 161 字节、STATUS=0。解析结果：运行时间、版本 `v1.00`、flags `0x67`（4G 网卡存在且拿到地址、以太网链路 up、TCP/串口从站在跑、MQTT 未启用）、串口主站未启动、4G IP `10.8.14.80`、以太网 `192.168.1.235 / 255.255.255.0 / 192.168.1.1`、MQTT 服务器 `test.mosquitto.org:1883`（配置默认值）。异常前的故障堆栈已抓取并确认原因。

**局限**：4G 只报网卡存在/是否拿到地址，没有采集信号强度（CSQ）；MQTT 只有已连/未连；串口 Modbus 主站只报任务是否启动（RTU 从站没有“连接”概念）；状态页在还没连上设备时显示 No response。

**上位机（Tool 仓库）**：`Common.CfgCmd` 加 `STATUS_CMD`、`ConfigData.ToolStatus`（152 字节）、`UpDownLoad.ReadStatusAsync`（单独开链路读一次，不停 Modbus 监控）、新增 `StatusView`/`StatusViewModel` 并挂到左侧栏「设备状态」，页面可见时每秒轮询、切走停止。编译验证通过（输出到 `obj/verify`，因为运行时 exe 占着 `bin\Debug`）。

---

## 40. 设备状态扩展：本地时间、4G 型号/信号/注网、VIN 电压（已修改，板上验证）

**用户要求（2026-12-04）**：状态页去掉版本号和在线状态，4G 要显示模块名称、信号强度、注册网络；加设备本地时间和电池/供电电压；状态文字随界面语言切换。

**修改**

1. `config/config_tool.h`：`tool_status_t` 从 152 字节扩到 184 字节，新增设备本地时间（年月日时分秒）、4G 型号 `cell_model[20]`、信号 `cell_csq`、注网状态 `cell_reg`、`vin_mv`。
2. 新增 `board/ports/cellular/cellular_info.c`：后台线程每 10 秒用 AT 命令刷新模块信息，`cellular_module_info()` 只读缓存，不阻塞调用者：
   - `AT+CGMM` 取型号（只成功取一次）；
   - `AT+CSQ` 取信号强度（0~31，99 未知）；
   - `AT+CEREG?` 取注网状态（1 已注册、5 漫游、2 搜网、3 拒绝、0 未注册）。
   型号解析是逐行找第一行非空、不是命令回显和 OK 的内容——第一版直接取第 1 行拿到的是空串。
3. `sys/device_status.c`：填本地时间（`sys_time_get`，时间没设置过时为 0）、4G 信息、VIN 电压（`power_vin_mv`）。

**验证（板上）**：STATUS 应答 193 字节、STATUS=0，解析结果：
- 本地时间 `2026-12-04 22:59:27`（和电脑一致）；
- 4G：型号 `EC801E`、信号 `CSQ 20`、注网 `1`（已注册）、IP `10.104.22.158`；
- 以太网 `192.168.1.235 / 255.255.255.0 / 192.168.1.1`；
- VIN `21164 mV`（约 21.2V，换算还没用万用表核对）；
- 版本 `v1.00`、flags `0x67`。

**局限**：4G 信息每 10 秒才刷新一次；`AT+CEREG?` 只反映 LTE 的 EPS 注册，Cat.1 模块没有 2G/3G 回落的场景；VIN 的 ÷11 换算和 7V/9V 阈值仍未上真实电源核对（第 32 节遗留）。

**上位机（Tool 仓库）**：状态结构同步到 184 字节，状态页去掉版本号和在线状态，新增本地时间、4G 详情（型号/信号/注网/IP）、供电电压；状态文字走资源，中英文随界面切换。

---

## 41. 模拟量换算适配新板 JW02_1V1（已修改，板上验证）

**背景**：硬件改为 `rtu/hardware/JW02_1V1_sch.pdf`，模拟量前端重做，第 15 页与 `JW02_Sch.pdf` 的差异：

| 项目 | 老板 JW02 | 新板 JW02_1V1 |
|---|---|---|
| 采样电阻 | 249R（AIN_x 对 AIN_COM） | **56R 0.10%**（AIN_x 经 56R 下到 GND_AISO 回线） |
| 输入端 | 差分，iDAC 给 1.65 V 偏置 | 单端，GS8554 电压跟随器，**无偏置** |
| ADC 参考 | 内部 VREF_1V65 | **REF3025 外部 2.5 V**（REFI/REFO 经 0R 都接 AVREF_2V5） |
| 满量程差分 | ±1.65 V | **±1.25 V**（= VREF/(2×PGA)） |
| 电压型 | 有（未实现） | 原理图上 R337=0R、R338=DNP，**本版不焊分压，只做电流型** |

**换算推导**：`V_ADC = I × 56`，`V_FS = 2.5/2/1 = 1.25 V`，`LSB = 2.5/(2×8388607) = 1.490116e-7 V`，
电流系数 `2.5×1000/(2×8388607×56) = 2.660922e-6 mA/code`。
20 mA → 1.120 V → 码值 7,516,192；4 mA → 0.224 V → 码值 1,503,238；满量程码值对应 22.3214 mA。

**与 ChatGPT 分享文档（CS1237采集公式参数）核对**：LSB、电流系数、20 mA 码值、量程利用率 89.60%、4051 地址表全部一致。不采纳该文档的三条建议：① 采样率改 1280 Hz（有效位从 21.5 掉到 19 位，工频抑制变差，轮询一圈 4 s 对 RTU 够用）；② 电压型常数 8.857（本板不焊分压，用不了）；③ 新增 `zero_cal/full_cal/ADC_L/ADC_H` 字段（现有 `slope/offset` 等价，不加字段）。

**修改**

1. `applications/base/ai.c`：常量换成 `ADC_VREF_V = 1.25f`、`SHUNT_OHM = 56.0f`、`CURRENT_RANGE_MA = 22.3214f`；`ai_convert` **删掉 `VOLTAGE_TYPE` 分支**，mode 只认 `CURRENT_TYPE`。
2. `applications/base/ai.h`：注释里的量程说明改为 56Ω / 1.25V；`ai_convert` 的 mode 说明改为"只有电流型"。
3. `applications/config/config.c`：校验从 `mode > VOLTAGE_TYPE` 改为 `mode != CURRENT_TYPE`（保留字段和枚举，只拒绝电压型）。
4. `applications/base/ai_test.c`：`test_convert` 的电压型用例删掉，电流用例换成 22.3214 mA / 4 mA 码值 1503238 / 20 mA 码值 7516192；`show_status` 的 mode 打印改成只认电流型（电压型配置时报"unsupported"）。
5. `board/ports/board_ai/board_ai.c`：`SETTLE_MS` 500 → 400（10 Hz 转换周期 100 ms，400 ms 覆盖 4 个周期，Σ-Δ 滤波器已建立）。

**保留（按用户 2026-12-04 决定）**：上位机和下位机的 `CURRENT_TYPE`/`VOLTAGE_TYPE` 配置字段、`ai_cfg.mode`、上位机模式下拉框都留着，只是固件里电压型的分支删掉。

**验证（2026-12-08，板上，控制台 COM6）**

编译：0 错误、14 警告（与上一版同类别，多 1 个是 `board_ai.c` 注释改动带出的），Code=320,208、RO=55,372。
换算的期望值另在本机按 float32 单精度逐个复核过（`(float)code × CURRENT_RANGE_MA / 8388607`）：
满量程 22.3214283 mA、20 mA 码值 7516192、4 mA 码值 1503238、12 mA 码值 4509715、单码值 2.6609218e-6 mA，与 `ai_test.c` 里写的期望值全部吻合。

`ai_test` **16 项 ALL PASS**：

```
current: full scale code is 22.3214 mA                   PASS
current: 20 mA is code 7516192                           PASS
current: 4 mA is code 1503238                            PASS
current: 12 mA is exactly half way between 4 and 20 mA   PASS
current: 0 code is 0 mA                                  PASS
current: one code is 2.660922e-6 mA                      PASS
negative codes give 0, like the old code                 PASS
voltage mode rejected by this board, the value is left alone  PASS
unknown mode rejected and the value is left alone        PASS
NULL output rejected                                     PASS
select 0..7 and read each address back                   PASS
channel out of range rejected and the selection kept     PASS
read_analog / ai_raw_code: channel out of range and NULL PASS
board ai: NULL arguments rejected                        PASS
channel count never exceeds the board                    PASS
```

`ai_test status`：`mode: current (mA), channels 8/8 (configured/board), adc first ready 308 ms, init 615 ms`，
`adc config register: 0x40 (expect 0x40)`；`ai0`、`ai1` 码值 8388607（满量程，未接信号饱和），`ai2`~`ai7` 码值 -683 ~ -727、换算后 0.000 mA。
`ps` 里 `ai` 线程在跑（pri 10、栈 0x600、占用 19%），说明 `init_ai` 的电流型检查没有误挡默认配置。

**仍未验证（需要硬件配合）**：
- REFI（pin1）实测是否 2.5 V（REFO 若还在输出会拉偏）；
- 56R 实际贴片值；
- 12 mA 标准源打一个点，用 `code × 2.5 / 2 / 8388607 / 56 × 1000` 与万用表对比，确认没有 2 倍误差；
- 通道 1~8 与端子 AIN_01~AIN_08 的对应（74HC4051 的 Y0=pin13=AIN1、Y7=pin4=AIN8）；
- 端子第 9 脚（AIN_COM）的实际接法。

以上 5 项都要万用表或标准信号源，没有就到此为止；换算的算术和代码路径已经验证完，剩下的是硬件本身的偏差。

---

## 42. UART2 的 RS485 发送方向修复：硬件拆掉 R150（2026-12-08，无代码改动，板上验证）

**背景**：第 35、36 节记录的是「电脑→板子通、板子→电脑不通」，定位到 RS485 方向控制电路：
UART2 经隔离器到 U26（MAX3485），DE/RE 由 Q12（MMBT3904）从 TXD 做自动方向控制。
Q12 基极同时挂在 R150（4.7k 到 VISO_3V3）和 R158（1k 到 TXD）上，TXD 发低电平时
基极仍有约 0.58 V 分压，MMBT3904 已经导通并被 BE 结钳在 0.7 V，集电极把 DE 拉低，
发送器始终关闭。接收方向不受影响（RE 同时为低），所以表现为「能收不能发」。

**修改（硬件，用户操作）**：**拆掉 R150**（基极到 VISO_3V3 的上拉）。

拆掉之后基极只剩 R158 1k 到 TXD：

| TXD | Q12 | DE | 发送器 |
|---|---|---|---|
| 空闲高 | 导通 | 0 V | 关闭，接收正常 |
| 发低电平 | 关断 | 被 R157 拉高 | 打开，驱动 A/B |
| 发高电平 | 导通 | 0 V | 关闭，总线靠 R149~R152 偏置维持 |

这是标准的单管自动方向控制接法，与数据手册的参考电路一致。

**验证（2026-12-08，板上）**

固件烧录第 41 节的版本（Code=320,208），COM6 接 USB-485 转接器（接 J9 的 A/B），
115200 8N1，跑 `D:/code/rtu/mqtt_tools/rtu_serial/rtu_suite.ps1 -Port COM6`，
**38 项全部通过**，烧录前后各跑一次，两次都是 38/38：

- 读 6 项：线圈、离散输入、输入寄存器（AI、脉冲）、125 个寄存器上限、超硬件范围读 0；
- 写 7 项：单线圈、多线圈 0x0F、回读校验；
- 异常码 13 项：功能码不支持（01）、无数据区（02）、数量 0/超限（03）、地址越界（02）、
  跨硬件边界（02 且不写入）、字节数不匹配（03）；
- 不应答 9 项：坏 CRC、其它站号、截断帧、广播不回应但确实执行；
- 超长帧 2 项：300 字节丢帧后能正常恢复；
- 连续 200 次请求全部应答。

单次探测帧 `01 01 00 00 00 08 3D CC` → `01 01 01 00 51 88`，应答 6 字节、往返 62~78 ms。

**局限**：测完把 485 转接器拔掉了（用户要求不再测），所以没有长时压测、没测多站号、
没测 1200/9600 等低波特率。Modbus RTU 从站在 UART2 上的验证到此完成，
串口主站（`bll/mb_serial_master_bll`）仍未在 UART2 上验证。

**注意两个 CH340 的 COM 号会互换**：板子上有两个 CH340（控制台 UART1 和 485 转接器），
VID/PID 完全相同（`VID_1A86&PID_7523`），拔插后 Windows 会把 COM 号在它们之间重新分配。
测试前必须先确认端口对的是哪一个，否则会把 Modbus 帧发到控制台。
判别方法：发一行 `ps`，能打出完整任务表和 `msh >` 提示符的就是控制台。
本次就踩到了这个坑：开始 COM6 是 485（38/38 通过），拔插 J-Link 期间 485 掉了，
COM6 变成控制台，同一脚本变成 0/38、回的全是 `msh >` 和 `command not found` 文本。

---

## 43. 串口 Modbus RTU 主站上板验证（2026-12-08，无代码改动，板上验证）

**背景**：`bll/mb_serial_master_bll` 的代码早已写完并接入 `main`，但因为 UART2 的 RS485 发送方向一直不通（第 35、36 节），
从没在真实业务口上跑过。第 42 节拆掉 R150 修好硬件之后补做这一轮验证。

**方法**：通过 UDP 配置通道写 `mb_serial_cfg[0]`（业务口 0）为主站模式，重启生效；
电脑端用 `D:/code/rtu/mqtt_tools/rtu_serial/rtu_slave_sim.ps1`（COM6）模拟 RTU 从站；
用 `D:/code/rtu/mqtt_tools/mini_broker.py` 起本机 MQTT broker 观察数据池上传，并用 `cmd.txt` 下发云端写命令。

**配置**：`mode = MASTER_MODE`、轮询 `500 ms`、超时 `500 ms`，8 个点位（覆盖全部四种读功能码和两种写方式）：

| 点 | 站号 | 功能码 | 类型 | 地址 | 从站里的值 |
|---|---|---|---|---|---|
| `u16` | 1 | 03 | UINT16 | 0 | 258 |
| `i16` | 1 | 03 | INT16 | 1 | 0xFFFE（-2） |
| `u32` | 1 | 03 | UINT32 | 2 | 0x00010002（65538） |
| `flt` | 1 | 03 | FLOAT | 4 | 1.5 |
| `scaled` | 1 | 03 | UINT16 | 10 | 0x100A，ratio 0.1 |
| `in0` | 1 | 04 | UINT16 | 0 | 0x3FC0（16320） |
| `coil1` | 1 | 01 | BOOL | 1 | 1 |
| `u2` | 2 | 03 | UINT16 | 0 | 258 |

**结果：全部通过**

1. **轮询**：模拟器日志里稳定出现 5 帧一轮，约 2.5 秒一轮（5 帧 × 500 ms），与配置一致：
   `unit=1 func=3 addr=0 cnt=6`（u16/i16/u32 合并成一次读）→ `func=3 addr=10 cnt=1` →
   `func=4 addr=0 cnt=1` → `func=1 addr=1 cnt=1` → `unit=2 func=3 addr=0 cnt=1`。
2. **取值**：MQTT 上行包里的值全部与从站一致 —— `u16=258`、`i16=-2`（符号扩展正确）、
   `u32=65538`（两个寄存器合并、高字在前正确）、`flt=1.5`、`scaled=410.6`（ratio 0.1 生效）、
   `in0=16320`（功能码 04）、`coil1=true`（功能码 01）、`u2=258`（站号 2 独立配置）。
3. **云端下行写**：
   - `{"u16":300}` → 主站发功能码 06 写保持寄存器 0，从站收到 300，下一轮读回 300；
   - `{"i16":-1234}` → 从站收到 `0xFB2E`（-1234 的 16 位补码），正确；
   - `{"u32":70000}` → 从站收到 `0001 1170`（0x00011170 = 70000），多寄存器写入和字节序正确。
4. **非法下行被拒绝**（都没有落到从站）：
   - `{"in0":111}`：输入寄存器只读，拒绝；
   - `{"nosuch":1}`：找不到 tag，拒绝；
   - `{"u16":99999}`：超出 UINT16 范围，拒绝。
5. **异常应答**：注入异常码 02 后主站不卡死，保留旧值继续轮询，符合 `mark_invalid` 的设计。
6. **超时不应答**：注入静默后主站继续轮询（间隔从 500 ms 变成约 1000 ms，等于等超时），
   MQTT 上传不中断；恢复应答后立刻自愈，写 777 能读回。
7. **坏 CRC 应答**：注入坏 CRC 后主站照常轮询（5 秒内请求数 27 → 36），没有卡死。
8. **应答站号错位**：模拟器把应答站号 +5，主站照常轮询，不把错位应答当有效数据。
9. 测试后已把 `mb_serial_cfg[0]` 恢复成从站模式（`mode=0`、站号 1、点位全关），MQTT 关闭，
   `rtu_suite.ps1` 复测 38/38。

**顺带测的波特率配置**：把业务口 0 改成 9600 后从站功能正常（短帧 10/10），
但暴露出下面第 44 节的分块发送问题。

**测试期间发现的测试工具问题（已修，都在 `D:/code/rtu/mqtt_tools/`，不在仓库里）**

1. `rtu_suite.ps1` 的 `XferRaw` 收到第一个字节后固定等 30 ms 就取，低波特率下长应答会被截断，
   剩下的字节漏到下一项里，表现为"读到半截帧"而不是协议错误。改为按 3.5 个字符时间的字节间隔分帧。
2. `mini_broker.py` 的 `cmd.txt` 是按文件位置增量读取的，**覆盖**文件（`printf ... > cmd.txt`）会把内容
   截断成半行，broker 会发出残破的命令。必须用**追加**（`>>`）。
3. `rtu_slave_sim.ps1` 的命令文件同样是重新解析整个文件的，覆盖写也会丢命令，同样要追加。
4. `rtu_slave_sim.ps1` 原来硬编码 115200，加了 `-Baud` 参数。

**写配置时踩的坑**：`config_validate` 对 `mb_serial_cfg[]` 的两个口**不分模式**都检查
`slave.addr` 在 1~247、`master.polling_interval` ≥ 1、`master.timeout` ≥ 1。
主站模式下这些字段用不到，但留 0 会 COMMIT 失败（`STATUS=0xFF`、错误码 `0x107` = 校验失败、段号 7）。
主站配置要顺手填 `slave.addr = 1`、`polling_interval` 和 `timeout` 的合法值。

---

## 44. 串口长应答分块发送，块间空档远超 Modbus RTU 的 3.5 字符间隔（已修改，2026-12-08 上板验证）

**问题**：业务口的 255 字节满长应答不是连续发完的，中间有毫秒级空档。实测（`COM6`，从站模式，读 125 个输入寄存器）：

| 波特率 | 应答长度 | 分几块 | 最大块间空档 | 该波特率下 3.5 字符时间 | 总耗时 |
|---|---|---|---|---|---|
| 115200 | 255 字节 | 2 块（128 + 127） | **17~23 ms** | 0.30 ms | 361 ms |
| 9600 | 255 字节 | 8 块（32 字节一块） | **42 ms** | 3.65 ms | 603 ms |

分块边界是 **128 字节**：133 字节（读 64 个寄存器）仍然是 1 块、没有空档；
205 字节（读 100 个寄存器）就变成 2 块。

**后果**：Modbus RTU 规定帧内字符间隔不能超过 3.5 个字符时间，超过就认为一帧结束。
这里空档是法定值的 **50~110 倍**，**任何符合规范的第三方主站（PLC、组态、别的上位机）
都会把这一个应答当成 2~8 个坏帧丢弃**。表现为"读少量寄存器正常，读多了没响应"。
我们自己的主站（`mb_master`）靠超时收帧，所以感觉不到。

**为什么现在才发现**：之前的 RTU 测试全是短帧（6~9 字节），最长的一项"读 125 个输入寄存器"
只校验了内容、没看时序；而 Modbus TCP 不受这个规则约束。第 42 节的 38/38 通过，
也是在短帧上通过。

**根因（待确认）**：`board/ports/board_uart.c` 的 `board_uart_open` 里 `config.tx_bufsz = 64`，
`serial_port_send` 直接调 `rt_device_write`，一次写 255 字节超过发送缓冲，
RT-Thread 的串口驱动会分多次搬进环形缓冲，两次之间让出 CPU（空档约等于若干个系统 tick）。
块大小实测 128 字节，比 `tx_bufsz` 大，说明驱动内部还有一层合并；具体机制没有查源码确认。

**修改（用户决定先试方案 1）**：`board/ports/board_uart.c` 的 `board_uart_open` 里 `config.tx_bufsz` 由 **64 改为 320**
（Modbus RTU 满帧 256 字节 + 余量）。改的是一行，附了注释说明原因和取值依据。
每个业务口多占约 256 字节堆（`dev_serial_v2.c` 在 open 时 `rt_malloc`），两个口合计约 512 字节，堆空闲 43 KB，占用可忽略。

**为什么是方案 1 有效**：`dev_serial_v2.c` 的 `_serial_fifo_tx_blocking_buf` 是「往环形缓冲里放 → 调 `transmit` → 等完成」的循环，
`rt_ringbuffer_put` 一次只放得下缓冲剩下的空间。`tx_bufsz = 64` 时，255 字节要分 4 次 put、4 次 transmit，
每次之间要等 DMA 完成并重新调度，于是产生空档；`tx_bufsz = 320` 时一次 put 放完，**一次 transmit 发完，没有中间调度**。

**验证（2026-12-08，板上）**

1. 编译 0 错误、14 警告，Code=320,208、RO=55,372、ZI=98,256（与改前完全相同——发送缓冲是 open 时堆分配的，不进 ZI）。烧录后 `rtu_suite.ps1` **38 项全过**，无回归。
2. 分块测量（读 125 个寄存器，255 字节应答，115200）：

| | 改前（tx_bufsz=64） | 改后（tx_bufsz=320） |
|---|---|---|
| 第一块大小 | 128 字节 | **192 字节** |
| 块间空档 | 17~23 ms | **8 ms** |
| 最后一字节时刻 | — | 66 ms（理论传输 22 ms） |

3. **块大小随 `tx_bufsz` 变化（128 → 192）是「分块来自板子侧」的直接证据**：PC 侧的读缓冲不会因为固件的缓冲区大小而改变。
4. 对照组把剩余的分批归因于 USB：短帧（6 字节应答）最后一字节在 **12~24 ms** 到达，而理论传输只要 0.5 ms，
   即 USB 转接器 + PC 的固有延迟约 16 ms；133 字节帧的额外开销约 20 ms（一份延迟，单批次），
   255 字节帧的额外开销 44 ms（约两份延迟，两批次）。**剩下的分批是 USB 侧的读缓冲，不是板子停顿。**

**局限**：没有示波器，无法直接观察线上的字节间隔，上面的结论靠「块大小随固件参数变化」和「对照延迟」两点推断。
要绝对确认，需要用示波器或第二颗 MCU 抓 UART2 的 TX 脚。另外 1200/2400 波特率在 PC 侧测不了
（请求帧本身会被 USB 延迟切开，2400 下板子回的是异常码 04），所以低波特率的长帧没有验证。

**回归注意**：`rtu_suite.ps1` 的分帧阈值改成了「3.5 个字符时间、下限 30 ms」。下限不能太小：
USB 转接器的延迟定时器（约 16 ms）会把长应答分批送到，阈值太紧（试过 4 ms）会把一个完整帧判成结束，
表现为「read 125 input regs」这一项随机失败。低波特率下仍按 3.5 个字符时间放大。

---

## 45. Bootloader 第一步：独立工程 + 校验 app 并跳转（2026-12-08，新增，板上验证）

**目标**：把 app 挪到 0x08010000，前面 64 KB 给 bootloader。第一步只做「校验 app 向量表合法就跳转」，
升级功能留到第二步。

**地址规划**

| 区域 | 地址 | 大小 |
|---|---|---|
| boot | 0x08000000 ~ 0x0800FFFF | 64 KB |
| app | 0x08010000 ~ 0x0807FFFF | 448 KB |

**新增文件（`project/boot/`，和 app 同一个 git 仓库）**

- `SConstruct`：自己的一份，`RTT_ROOT` 指 `../rt-thread`，不编 `board/ports`，只编 HAL 头 + 自己的源码。
- `rtconfig.h`：从 app 的裁剪而来，关掉 FINSH/DFS/FAL/网络/串口/SPI 等；**关掉 `RT_USING_USER_MAIN`**（见问题 2）。
- `link.sct`：ROM 0x08000000 64 KB。
- `template.uvprojx`：Keil 工程模板，分散加载路径改成 `.\link.sct`，输出改成 `boot.bin`。
- `applications/boot_main.c`：`SystemInit`（开 FPU）、`clock_config_168m()`、`app_is_valid()`、`jump_to_app()`。
- `SConscript`：只返回空组，防止 app 的根 SConscript 扫到 boot 的源码。
- `.gitignore`：生成文件不入库。

**app 侧的改动**

1. `board/linker_scripts/link.sct`：`LR_IROM1` / `ER_IROM1` 从 `0x08000000 0x00080000` 改成 `0x08010000 0x00070000`。
2. `SConstruct`：加 `env.Append(CPPDEFINES = ['USER_VECT_TAB_ADDRESS', 'VECT_TAB_OFFSET=0x00010000'])`。

**上板过程中定位到的四个问题（都已修）**

1. **boot 里 FPU 没使能**。整个工程按硬件浮点编译（`-mfpu=fpv4-sp-d16 -mfloat-abi=hard`），
   自己实现 `SystemInit` 时必须补 `SCB->CPACR |= (3<<20)|(3<<22)`。否则执行第一条浮点指令就
   触发 `UFSR.NOCP`（`CFSR = 0x00080000`）HardFault，表现为板子刚起来就死。
2. **boot 走 RT-Thread 启动流程但没有板级初始化**。`RT_USING_USER_MAIN` 会走 `rtthread_startup`，
   而 boot 没有 `board.c`、堆没初始化，启动阶段就挂。去掉 `RT_USING_USER_MAIN`，让启动文件直接调 `main()`。
   副作用是 boot 从 17.6 KB 降到 **8.4 KB Code**（总共约 12 KB）。
3. **`SConscript` 里写 `Return('')` 会破坏构建**。`building.py` 的 `PrepareBuilding` 会
   `objs = SConscript('SConscript', ...)`，拿到字符串（后来是元组）后 `objs.extend(...)` 报
   `'tuple' object has no attribute 'extend'`。必须写成 `objs = []` + `Return('objs')`。
4. **启动文件被编译两次**。`boot/SConscript` 和 `boot/SConstruct` 都加了 `applications/SConscript`，
   链接报 `L6235E: More than one section matches selector - cannot all be FIRST/LAST`。根目录的
   `SConscript` 只返回空组，`applications` 只由 `SConstruct` 加一次。

**关于时钟（重要）**

boot 里自己用直接写寄存器的方式把时钟配到 168 MHz（HSI 16 MHz → PLL M=8 / N=168 / P=2），
和 app 的 `SystemClock_Config()` 参数完全一致。原因是实测从 boot 跳过去以后，app 自己那段
时钟配置没有生效（`RCC->CFGR` 一直是 0，系统停在 16 MHz）。boot 先配好之后，app 的
`HAL_RCC_OscConfig` 看到 PLL 已按相同参数在跑会直接返回 OK。

**关于向量表（重要，踩了很久）**

app 编译的是 **`packages/stm32f4_cmsis_driver-latest/Source/Templates/system_stm32f4xx.c`**，
不是 `board/CubeMX_Config/Src/system_stm32f4xx.c`——后者根本没有被编译，改它没有任何效果。
正确的做法是在 app 的构建里定义 `USER_VECT_TAB_ADDRESS` 和 `VECT_TAB_OFFSET=0x00010000`，
packages 那份文件里有 `#if !defined(VECT_TAB_OFFSET)`，会采用外部定义的值。
判断方法：反汇编 app 的 `SystemInit`，看写进 `SCB->VTOR` 的常量是 `0x08000000` 还是 `0x08010000`。

**验证（2026-12-08，板上）**

- boot 编译 0 错误，Code=8,462、RO=3,830、RW=280、ZI=1,600。
- app 编译 0 错误、14 警告（与改前一致）。
- 烧录：`boot.bin` → 0x08000000，`rtthread.bin` → 0x08010000。
- J-Link 读数：
  - `SCB->VTOR = 0x08010000`（向量表已搬过去）；
  - `RCC->CFGR = 0x0000940A`（SW=PLL、AHB/1、APB1/4、APB2/2，即 168 MHz）；
  - halt 时 `PC` 落在 0x0801xxxx（app 区）、`IPSR = 000`（无异常）。
- `rtu_suite.ps1 -Port COM6` **38 项全过**。注意：**刚烧录完立刻跑第一次可能只有 34/38**，
  失败项是读输入寄存器返回异常码 04（AI 还没采完第一轮），等几秒复跑即 38/38。

**局限 / 下一步**

- 还没有升级功能：boot 不校验 CRC、不写 Flash，只是跳转；app 非法时进死循环。
- 第二步：把升级镜像存到 FAL 的 `download` 分区，校验 CRC 后搬进 app 区；app 侧接收升级包并置标志。
- 烧录脚本要两条 `loadfile`（boot 和 app 分别写），我之前那种单独烧 `rtthread.bin` 到 0x08000000 的做法不再适用。
- **重新生成 app 工程后要跑 `python -I remove_c99.py project.uvprojx`**：scons 生成时会把 `--c99`
  塞进 MiscControls，armclang 不认这个参数（这次的 19 个编译错误就是它引起的）。

## 46. Bootloader 第二步：升级功能（2026-12-09，新增，板上验证）

**做了什么**

app 通过 UDP 配置通道的 `UPGRADE` 命令接收镜像，分块写进外部 Flash 的 `download` 分区，
校验 CRC32 后写升级头并重启；boot 起来看到头就把镜像搬进内部 Flash 的 app 区，擦掉头再跳转。
上位机 `D:/code/rtu/Tool` 的升级功能同步打开。

**分区布局（外部 Flash，download 分区偏移 0x00100000，大小 512 KB）**

| 偏移 | 内容 |
|---|---|
| 0x0000 | `upgrade_header_t`：magic `'UPGR'`(0x55504752) / length / crc32 / version / reserved[4]，共 32 字节 |
| 0x1000 | 镜像数据（bin 原样） |

**头和镜像之间空出一个 4 KB 扇区**是有意的：boot 读完头就能把整段扇区擦掉，
清标志只依赖「扇区擦除」，不依赖「页编程把 magic 改写成 0」。

**协议（`UPGRADE` 命令，每帧带一个块）**

`cnt`(int32) / `len`(int32，1~1024) / `isLastChunk`(int32) / `crc`(uint32，整包 CRC32) /
`fileLength`(int32，整包字节数) / `data[1024]`，小端，和 C# 的 `UpgradeData` struct 一致。
一帧最长 `CFG_TOOL_MAX_FRAME` = 9 + 20 + 1024 = 1053 字节，
所以 `udp_bll` 的收发缓冲从 `CFG_TOOL_MAX_REPLY + 16` 改成了 `CFG_TOOL_MAX_FRAME + 16`。

**app 侧要点**

- 分区擦除按需做：每块写之前看落在的 4 KB 扇区擦过没有，没擦才擦一次。
  **不能在第一块里把 512 KB 全擦掉**——上位机每块都等应答，整片擦除要好几秒会直接超时。
- CRC32 边收边算，最后一块直接和上位机给的比对，不回读整段：
  377 KB 在 SPI Flash 上回读一遍要好几秒，同样会超时。boot 安装前还会再验一次，所以这里错了也不会把板子搞砖。
- 校验通过后写头，建一个 800 ms 后重启的短任务，给上位机留时间收到成功应答。
- app 启动时调 `upgrade_clear_pending()` 再擦一次头（见下面的坑）。

**踩的坑：boot 里对这颗 SPI Flash 的擦除一直不生效，纠正过一次错误结论**

现象：boot 装完镜像后头没清掉，**每次开机都重装一遍**。
用 J-Link 读内部 Flash 0x0806C060 能看到被装进去的版本号（`v1.01-up`），
而 `rtthread.bin` 里明明是 `v1.00`，说明镜像确实被覆盖了。

排查过程：把一个临时诊断写进 RTC 备份寄存器（app 不用，复位不丢），
J-Link 读 `0x40002878`（BKP10R 起）能看到 boot 内部的中间值：

| 寄存器 | 含义 | 值 |
|---|---|---|
| BKP10R | 标记 'DBG1' | 0x44424731（擦除流程确实跑了） |
| BKP11R | boot 读到的头 magic | 0x55504752（看到了待安装镜像） |
| BKP12R | 擦完回读头 4 字节 | **0x55504752（没擦掉）** |

**根因：`cs_high()` 拉高片选前没有等 SPI 的 `BSY` 清零。**
最后一个字节还没完全移出去就把 CS 抬起来，芯片会少收一位、把命令认错。
读操作是「命令+一串数据」，错一位还能凑合；而写使能（0x06）、扇区擦除（0x20）都是短命令，
被截断后芯片直接忽略，**表现就是「读全对、写全不生效」**，WEL 位永远置不起来。
之前试过的「页编程把 magic 改成 0」「把车头单独挪到一个扇区再擦」全都没用，因为写使能本身就没进去。

**修改（boot/applications/boot_upgrade.c）**

1. `cs_high()` 里先 `while(SPI2->SR & SPI_SR_BSY)`，再抬 CS；`cs_low()` 里清一下残留的接收字节。
2. 写使能后回读确认 `WEL`（SR1 bit1）真的置起来，最多重试 10 次。
3. 块保护位只有在 SR1 的 bit7..2 非 0 时才去写状态寄存器——SR1 本来就干净时写它会
   让芯片忙十几毫秒，反而把紧跟的写使能吞掉。
4. 擦除命令发完先等 2 ms 再轮询 `BUSY`：刚发完命令时 WIP 还没置起来，立刻读会读到「不忙」。
5. 擦完回读头 4 字节确认是 `0xFFFFFFFF`，不对就重擦，最多 3 次。
6. app 启动时仍然调 `upgrade_clear_pending()` 兜底：将来 boot 的擦除再出问题，
   app 一起来就把标志清掉，不会每次开机重装。

**验证（2026-12-09，板上）**

- 上传 `rtthread.bin`（377,008 字节，CRC 0x5865bd51）分 369 块，**全部被接受，用时 7.3 s**。
- 升级后板子版本变成上传的那个镜像，boot 安装耗时几秒。
- **专门验证 boot 自己清标志**：编一个版本号不同（`v1.01-up`）且**故意去掉 app 侧清除**的镜像上传，
  boot 装完后用 J-Link 把 `v1.00` 写回 app 区（写前回读确认 0x0806C089 处是 `v1.00`），
  复位后板子保持 `v1.00`、不再被重装——证明 boot 侧擦除已经生效。
- 擦除前后的中间值：BKP12R 从 `0x55504752` 变成 **`0xFFFFFFFF`**。
- 修好前后对比都做了，同一套脚本、同一块板。

**上位机（`D:/code/rtu/Tool`，独立仓库）**

- `Common.CHUNK_SIZE` 2048 → **1024**（固件 `upgrade_chunk_t.data` 是 1024）。
- `ConfigData.UpgradeData.data` 的 `SizeConst` 2048 → **1024**，struct 变成 20 + 1024 = 1044 字节。
- `UpDownLoad` 里去掉 `UPGRADE_SUPPORTED` 开关和「不支持升级」的拦截。
- **这个仓库在命令行编不了**（`dotnet msbuild` 缺 WPF 标记编译，会报一堆
  `不存在名称 funcCodeBox` 之类的 XAML 字段错误；系统自带 Framework MSBuild 只有 C# 5，
  而上位机用了 C# 6 语法），所以**上位机侧只改了常量，没有编译、没有实机点按钮**。

**串口通道也验证过（2026-12-09，板上）**

串口配置口（UART1，115200 8N1）走的是 `serial_port_bll` → `handle_config_tool`，和 UDP 同一套解析。
缓冲本来就够，没有改代码：配置口接收缓冲 `SERIAL_CFG_RECV_SIZE` = 1300，
驱动侧 `SERIAL_CFG_DRV_RXBUF` = 1536，升级帧 1053 字节，都装得下。

这次 PC 上只插了一根 USB 转 485（COM6 接在板子的 UART2 上，115200 下 Modbus 有应答），
UART1 的 CH340 没插，所以用一个临时开关把配置口映射到 UART2 来测：
`board_ports/board_uart.c` 的 `BOARD_TEST_CFG_ON_UART2`（现在提交里是 0）+ `CFG_PORT_SHARE_CONSOLE` 临时改 0。
传输层代码是同一份，测的就是串口这条路径本身。

- 上传 376,968 字节（CRC 0x849c0813）分 369 块，**全部被接受，用时 42.7 s**
  （115200 下每帧 1053 字节约 91 ms，加上 Flash 写入，和估算一致）。
- 板子重启后 boot 安装成功，版本变成上传的镜像（`v1.01-up`），复位后保持不再重装。
- 测完把两个临时开关改回来、重新编译烧录，板子回到 `v1.00`。

**还没做**

- 升级过程掉电：boot 在拷贝前先擦头，掉电会导致这次升级作废（需要重新下发），但不会变砖
  （app 区被擦了的话 `app_is_valid()` 不通过，boot 停在死循环等 J-Link）。
- 没有版本回滚、没有 A/B 分区，只有一个 app 区。
- 串口通道只在 115200 下测过；改波特率后每帧传输时间会变，上位机的应答超时（1.5 s）够不够要重看。

## 47. 4G 数据面验证：MQTT 上下行经公网 broker 打通（2026-12-09，无代码改动，板上验证）

**背景**

4G 之前只验证到网这一层：模块注册、`AT+QIACT` 拿到 IP（10.8.14.80）、DNS 解析、
模块自带 `AT+QNTP` 校时。真实的 TCP/UDP 数据收发一直没验过，
起因是第 30 节发现经 4G 的 UDP SNTP 收不到应答（at_device 的 AT 套接字层，原因没查清）。
所以不能判断「4G 只用于 MQTT 上行」这条路到底通不通。

**测法**

不改代码，只用配置和公网 broker：

1. UDP 配置通道写 `mqtt_cfg`：`enable=1`、`server="test.mosquitto.org"`、`port=1883`、
   `client_id="rtu-4g-t1"`、`clean_session=1`、无用户名密码、
   `subscribe_topic="jz/rtu4g/down"`、`publish_topic="jz/rtu4g/up"`；
2. `system_cfg.netdev_default` 改成 `CELLULAR_CH`（0），让 MQTT 只走 4G；
3. COMMIT + RESTART，等 4G 初始化完成；
4. 电脑上用一个手写的最小 MQTT 3.1.1 客户端订阅 `jz/rtu4g/up`、向 `jz/rtu4g/down` 发布。
   （paho 装不上——pip 走代理时好时坏，就没依赖它；客户端只用标准库 socket。）

**结果（全部通过）**

- 状态页：`flags = 0x7F`（4G 网卡存在、4G 拿到地址、以太网链路 up、MQTT 已启用、**MQTT 已连上**），
  `cell_ip = 10.141.232.214`，`mqtt_server = test.mosquitto.org`，`csq = 11`（信号偏弱），`reg = 42`。
- **上行**：电脑订阅到板子经 4G 发出的 JSON，每 5 秒一帧，
  内容如 `{"DI0":false,...,"DO3":false,"AI0":"22.321",...}`，正常。
- **下行**：向 `jz/rtu4g/down` 发布 `{"DO1":true}`，下一帧上行里 `DO1` 变成 `true`；
  再发 `{"DO1":false}`，MODBUS TCP 读线圈（地址 0 和 16 各读 16 位）全为 0，确认执行且复位干净。
- 结论：**4G 上的 TCP 数据收发是通的**（MQTT 就是 TCP），双向都验证过。
  第 30 节那个「4G 上 UDP 收不到应答」的问题仍然存在且没查，
  所以 NTP 还是走模块自带的 `AT+QNTP`，不走 UDP。

**测完的恢复**

把测试前的配置块（`mqtt_cfg` 312 字节 + `system_cfg`）原样写回、COMMIT、重启，
回读整块配置与测试前逐字节一致（6824 字节全等）；状态页回到 `flags = 0x67`（MQTT 未启用），
`mqtt_server` 回到 192.168.1.208，板子仍是 v1.00。

**局限**

- 信号弱（CSQ 11），**没有测长时间运行的稳定性**：断线重连、4G 掉线后恢复、
  弱信号下的吞吐，都没覆盖。
- 只在公网 broker（test.mosquitto.org）上测，**没有接真实云平台**（需要账号和产品/设备三元组）。
- 下行的 JSON 只测了 DO（布尔），AI 阈值、主站点位等其它 tag 经 4G 的下行没测。
- 用的是一次性 topic（`jz/rtu4g/*`），没有测与其它设备共用一个 broker 时的 topic 冲突。

## 48. 4G 上 MQTT 断线重连验证（2026-12-09，无代码改动，板上验证）

**目的**

第 47 节验证了 4G 上 MQTT 上下行能通，但没测连接断掉之后能不能自己恢复。
这一项如果不行，现场 4G 抖动一次就要人工重启，所以单独测。

**方法（broker 侧踢连接，是真实的 TCP 断开）**

1. 配置同第 47 节：MQTT 指向 `test.mosquitto.org`，`client_id="rtu-4g-t1"`，出口只走 4G；
2. 电脑上一个订阅端（自己的 client_id）订阅 `jz/rtu4g/up`，记录每帧到达时间；
3. 用**和板子相同的 `client_id`** 连到同一个 broker，0.5 秒后断开：
   MQTT 规定同一个 client_id 只有一个会话，broker 会把板子这条连接踢掉（发 DISCONNECT / 关 socket），
   板子那边就是一次真实的 TCP 断开；
4. 订阅端继续等，记录「踢掉」到「下一帧上行」的时间差，重复 5 轮。

**结果（5 轮全部恢复）**

| 轮次 | 从踢掉到上行恢复 |
|---|---|
| 1 | 8.4 s |
| 2 | 5.9 s |
| 3 | 4.2 s |
| 4 | 11.7 s |
| 5 | 7.9 s |

平均约 7.6 s，最长 11.7 s。恢复过程中 4G 链路本身没有断（IP 不变），
恢复后上行内容正常。

**这次验证覆盖了什么、没覆盖什么**

- 覆盖：TCP 连接被对端关闭 → MQTT 客户端察觉 → 重连 → 恢复发布。这正是 broker 重启、
  云平台维护、NAT 超时清表这类场景要的行为。
- **没覆盖**：4G 链路本身断开。模块掉网、PDP 去激活、换 IP、信号中断这些情况，
  `at_device` 会不会自动恢复、MQTT 在链路恢复后能不能重新解析域名并建连，这次都没测。
  做这个需要在模块上发 `AT+QIDEACT` 或断模块电源，当前 UART1 的 USB 转串口没接，
  控制台用不了；用 J-Link 拨模块电源脚是可行的，但有把模块停在上电/掉电状态的风险，
  所以没有擅自做。

**测完的恢复**

配置原样写回（`mqtt_cfg` + `system_cfg`），回读 6824 字节与测试前逐字节一致，
板子重启后仍是 v1.00、MQTT 未启用、出口回到以太网。

## 49. 4G 链路级断网恢复验证（2026-12-09，无代码改动，板上验证）

**目的**

第 48 节测的是 broker 关闭连接，4G 链路本身没断。这一节测真正掉网：
射频关掉再打开（信号中断、模块短暂掉网就是这种），看 `at_device`、MQTT 能不能自己恢复。

**方法**

UART1 的 USB 转串口插上后，控制台在 COM7，用板级命令 `cell_at` 直接给模块发 AT：

1. 配置同第 47 节（MQTT 走 4G，公网 broker）；
2. 电脑端订阅端按秒记录上行到达时间；
3. 控制台发 `cell_at AT+CFUN=4`（关射频，等效掉网）保持 16 秒；
4. 发 `cell_at AT+CFUN=1`（恢复射频）；
5. 同时抓控制台日志，看驱动和 MQTT 的状态变化。

**时间线（实测）**

| 时刻 | 事件 |
|---|---|
| 13:24:36 | 最后一帧上行 |
| 13:24:37 | `AT+CFUN=4`，射频关闭 |
| 13:24:37 | 控制台立刻打出 `[E/at.skt.ec200x] context (1) is deactivated.`、`[mqtt E] MQTTRecvFailed`、`mqtt disconnected, reconnect` |
| 13:24:40 | `[E/at.skt.ec200x] 561 : Open PDP context failed`（射频关着，重连建不起来） |
| 13:24:53 | `AT+CFUN=1`，射频恢复 |
| 13:25:10 | `mqtt: resolve test.mosquitto.org failed`、`mqtt connect failed, retry in 4000 ms`（模块还在注册，DNS 没就绪） |
| 13:25:15 | `mqtt connected to test.mosquitto.org:1883` |
| 13:25:16 | 上行恢复，之后每 5 秒一帧稳定 |

**结论**

- **全程自动恢复，不需要人工干预**：断网 40 秒（射频关 16 秒），射频恢复后约 22 秒上恢复行。
- MQTT 对断链的察觉是即时的（同一秒就报 `MQTTRecvFailed`），不等 keepalive 超时。
- 射频关着时重连会一直失败并打 `Open PDP context failed`；射频恢复后**第一次解析域名会失败**
  （模块还没注册回去），4 秒后退避重试成功。这一次空转可以接受，但如果要求更快恢复，
  可以在解析失败后退避时间上再调（当前这次是 4 秒）。
- 恢复后 4G IP 没变（10.17.31.87），CSQ 13。

**局限**

- 只测了一轮，没有连续多次掉网、也没有测长时间掉网（比如断电几十分钟后回来）的表现。
- 没有测「模块彻底不响应」（比如模块死机）：那种情况 `cell_at` 也没法用，需要断电复位模块。
- 恢复时间 22 秒里包含了运营商重新分配 IP 的时间，不同网络环境会有差异。

**测完的恢复**

配置原样写回，回读 6824 字节与测试前逐字节一致；板子重启后 v1.00、MQTT 未启用、出口回以太网。

## 50. 系统版本改为构建时间戳（2026-12-10，已修改，板上验证）

**需求**：上位机系统页的“系统版本”原来显示配置里的 `V1.00`，改成构建时间戳，格式 `yymmddHHMM`（如 `2612101037`）。

**修改**

1. `applications/main.c`：新增 `version_stamp()`，用 `__DATE__`（`"Dec 10 2026"`）和 `__TIME__`（`"10:37:00"`）拼出 10 位版本号写进 `version[]`，编译时定值、每次重新编译自动更新，`main()` 开头调用。
   - 顺带加了 `#include <stdio.h>`：armclang 对 `snprintf` 的隐式声明直接报错。
2. `applications/config/config_tool.h`：`tool_status_t.version` 从 10 字节改成 **18 字节**，`CFG_TOOL_STATUS_SIZE` 从 184 改成 **192**。
   - 12 字节会引入 2 字节填充（结构按 4 字节对齐），18 字节正好让总长落在 192；10 位版本号加结束符需要 11 字节，原来的 10 字节放不下。
3. 上位机（独立仓库）：`ToolStatus.version` 的 `SizeConst` 改成 18；读配置成功后顺带读一次 `STATUS`，系统页的“系统版本”显示状态里的构建版本，配置字段 `device_version` 不再作为显示来源（它仍是配置的一部分，下载时原样保留）。

**验证（板上）**

- 固件编译 0 错误、14 警告（与改前一致）。
- 状态应答 192 字节，`version` 读出 `2612101112`，和本次编译时间（2026-12-10 11:12）一致。
- 上位机 Release 编译通过；Debug 因为正在运行的旧版上位机占着 exe，没能覆盖（需要关掉程序后再编）。

## 51. UART1 开机默认作上位机配置口（2026-12-10，已修改，网口验证）

**需求**：上位机串口连接不应该要求先按设备按键，开机就该是配置口。

**原来的问题**

`CFG_PORT_SHARE_CONSOLE` 默认 1，开机 UART1 是控制台；要用串口配置得短按按键切换。
而且改成 0 也不能直接用：旧代码在 `serial_port_init()` 里直接 `open_config_port()`，
**没有把控制台摘掉**，控制台和配置口抢同一个 uart1，日志会混进应答里
（实测应答后面跟着 `power_poll:54 power outage...` 这样的日志，上位机判帧失败）。

**修改**

1. `applications/base/serial_port.c`：配置口不在 `serial_port_init()` 里打开，只准备
   接收缓冲和波特率；`share = 0` 时把配置口算作一个可用端口。
2. `applications/bll/serial_port_bll.c`：串口任务启动后，若 `share = 0` 自动调用
   `serial_port_bll_config_mode(1)`——它会先把控制台和 shell 摘到 `nullcon`，
   再按配置口参数（115200 8N1、1536 字节缓冲）重新打开。顺序不能反，原因见第 34 节。
3. `applications/base/serial_port.h`：`CFG_PORT_SHARE_CONSOLE` 默认 1 → **0**。

**行为变化**

- 开机后 UART1 就是配置口：上位机插上串口直接能连，不需要按键。
- **开机看不到控制台和日志**（都进了 nullcon，不占 uart1）。需要看日志时短按一下按键切回控制台，
  再短按切回配置口。
- 切换逻辑和原来一样，只是初始状态反过来。

**验证**

- 固件编译 0 错误、14 警告（与改前一致）。
- 板上跑起来网口正常：状态应答 192 字节，版本 `2612101125`，说明启动流程和配置口初始化没有把系统搞坏。
- **串口侧还没实测**：测试时上位机（旧版）正占着 COM7，我打不开端口。关掉上位机后要复测：
  开机不按键直接发 CONNECT 应收到 37 字节应答；短按按键后控制台能出来。

## 52. 配置口同时支持 Modbus RTU（2026-12-10，已修改，板上验证）

**需求**：上位机只连一个串口，既要能读写配置，也要能读状态、控 DO（和网口上 UDP 配置 + TCP Modbus 一样，一条链路两种协议）。

**问题**：我们的配置口原来只认配置帧（`'#'` 开头、`'*'` 结尾），其余一律丢弃；
Modbus RTU 从站只挂在业务口（UART2）上。所以串口连上配置口后，“读状态/控 DO”走 Modbus
永远没有应答。旧版固件（`rtu_s`）的做法是同一帧先看是不是配置帧，不是就当 Modbus 处理，
这次按同样的思路补上。

**修改**（`applications/bll/serial_port_bll.c`）

`handle_config_frame()` 改成两段：

1. 帧以 `'#'` 开头、`'*'` 结尾 → 走配置协议（原样）。
2. 其它帧 → `mb_rtu_handle()` 按 Modbus RTU 从站处理，站号取业务口 0 的配置
   （`mb_serial_cfg[0].slave.addr`，非法时用 1），应答用同一个发送缓冲。

配置帧 CRC 错时不会退化成 Modbus（`'#'` 开头就只按配置处理），避免误判。

**上位机**：删掉临时加的“Modbus 串口”设置，Modbus 监控重新和配置口用同一个串口，
固定 115200 8N1（`ModbusBLL.RtuStart`）。

**验证（同一个 COM7，115200）**

| 操作 | 结果 |
|---|---|
| 配置 CONNECT | OK（37 字节） |
| 配置 STATUS | OK（201 字节） |
| Modbus 读线圈 0..7 | OK（`01 01 01 05`） |
| Modbus 写线圈 1（DO1 吸合） | OK（`01 05 00 01 FF 00 ...` 回显），回读变 `0x07` |
| Modbus 写线圈 1 断开 | OK，回读回到 `0x05` |
| 全部 DO 关闭后读线圈 | `01 01 01 00` |

注意：DO 的线圈地址就是通道号（DO0→0、DO1→1…），不是 16；写错地址会返回异常码 02。
