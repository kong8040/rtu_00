# 在线包版本记录

`packages/` 目录不进 git（里面是嵌套的 git 仓库），`pkgs --update` 会把它们更新到最新。这里记录当前使用的 commit，出现问题时可以回退。

| 包 | 目录 | commit | 提交日期 | 仓库 |
|---|---|---|---|---|
| CMSIS_CORE | packages/CMSIS-Core-latest | 39d8e01f0be84b83a8f11d33756e82ce1ef07a84 | 2024-05-05 | https://github.com/RT-Thread-packages/CMSIS-Core.git |
| STM32F4_HAL_DRIVER | packages/stm32f4_hal_driver-latest | 9145878a887ec8a8eae69c32eded28fd87e6dd94 | 2026-11-16 | https://github.com/RT-Thread-packages/stm32f4_hal_driver.git |
| STM32F4_CMSIS_DRIVER | packages/stm32f4_cmsis_driver-latest | b5e50c7163d0e51c2001441e418aa3362c118266 | 2026-11-16 | https://github.com/RT-Thread-packages/stm32f4_cmsis_driver.git |
| AT_DEVICE | packages/at_device-latest | 846865fa94a705189b0d48500b5dd4af54ca16a5 | 2026-09-23 | https://github.com/RT-Thread-packages/at_device.git |

- AT_DEVICE 必须用 latest（或更新的版本）。v2.1.0 按旧版 RT-Thread 写，和 5.3.0 有 3 处接口不匹配（at_client_init 参数个数、netdev ping 回调的 isbind 参数、AT 客户端锁的类型），编译报 3 个错误。latest 已按 RT_VER_NUM 做了条件编译。
- EC801E 和 EG800Z 都用 EC200X 驱动，没有单独的 EC800 类。

三个包在 pkgs.json 里的版本都是 `latest`，menuconfig 里没有可固定的版本。

## 直接入库的第三方源码（不经过 pkgs）

| 库 | 目录 | 版本 | commit | 提交日期 | 仓库 | 许可证 |
|---|---|---|---|---|---|---|
| coreMQTT | libraries/coreMQTT | v2.3.1（MQTT 3.1.1） | 2beef04725328923e05e576b884212d53ec97af7 | 2024-07-12 | https://github.com/FreeRTOS/coreMQTT.git | MIT |

- 只复制了上游的 `source/` 和 `LICENSE`，文件内容与上游一致，没有改动。项目自己的配置 `core_mqtt_config.h`、SAL 传输层和测试命令放在 `applications/net/mqtt/`（2026-11-25 从 board/ports 移来）。
- 升级时：浅克隆新标签到工程外的临时目录，替换 `libraries/coreMQTT/source/` 和 `LICENSE`，更新本表，重新编译验证。

## 注意事项

- HAL 包里自带旧版以太网驱动 `Src/Legacy/stm32f4xx_hal_eth.c` 和 `Inc/Legacy/stm32f4xx_hal_eth_legacy.h`。HAL 包的 SConscript 在 `BSP_USING_ETH` 且 `BSP_ETH_LEGACY_MODULE_ENABLED` 时编译 Legacy 版本。5.3.0 自带的 `drv_eth.c` 用的是旧接口，所以走 Legacy。这条路目前还没有编译验证。
- 后续新增的包（kawaii-mqtt、at_device 等）装好后，把 commit 补进上面的表。
- 如果要改 `packages/` 里的文件，不要直接改。把改动保存成 `patches/*.patch`，并在 `porting-notes.md` 里登记，因为 `pkgs --update` 会覆盖。

## 对 packages 的补丁

| 补丁 | 作用 | 对应包 commit |
|---|---|---|
| `patches/at_device_ec200x_apn.patch` | EC200X 初始化流程里，在 `AT+QIDEACT=1` 之前调用应用提供的 `cellular_apn_command()`，有内容就发 `AT+QICSGP`（4G 专用卡 APN，见 fix-log 第 29 节） | AT_DEVICE 846865f |

`pkgs --update` 或重新拉取 packages 后，在 `packages/at_device-latest` 里用 `git apply ../../patches/at_device_ec200x_apn.patch` 重新打上；补丁依赖 `board/ports/cellular/cellular.c` 里的 `cellular_apn_command`。
