# 在线包版本记录

`packages/` 目录不进 git（里面是嵌套的 git 仓库），`pkgs --update` 会把它们更新到最新。这里记录当前使用的 commit，出现问题时可以回退。

| 包 | 目录 | commit | 提交日期 | 仓库 |
|---|---|---|---|---|
| CMSIS_CORE | packages/CMSIS-Core-latest | 39d8e01f0be84b83a8f11d33756e82ce1ef07a84 | 2024-05-05 | https://github.com/RT-Thread-packages/CMSIS-Core.git |
| STM32F4_HAL_DRIVER | packages/stm32f4_hal_driver-latest | 9145878a887ec8a8eae69c32eded28fd87e6dd94 | 2026-11-16 | https://github.com/RT-Thread-packages/stm32f4_hal_driver.git |
| STM32F4_CMSIS_DRIVER | packages/stm32f4_cmsis_driver-latest | b5e50c7163d0e51c2001441e418aa3362c118266 | 2026-11-16 | https://github.com/RT-Thread-packages/stm32f4_cmsis_driver.git |

三个包在 pkgs.json 里的版本都是 `latest`，menuconfig 里没有可固定的版本。

## 注意事项

- HAL 包里自带旧版以太网驱动 `Src/Legacy/stm32f4xx_hal_eth.c` 和 `Inc/Legacy/stm32f4xx_hal_eth_legacy.h`。HAL 包的 SConscript 在 `BSP_USING_ETH` 且 `BSP_ETH_LEGACY_MODULE_ENABLED` 时编译 Legacy 版本。5.3.0 自带的 `drv_eth.c` 用的是旧接口，所以走 Legacy。这条路目前还没有编译验证。
- 后续新增的包（kawaii-mqtt、at_device 等）装好后，把 commit 补进上面的表。
- 如果要改 `packages/` 里的文件，不要直接改。把改动保存成 `patches/*.patch`，并在 `porting-notes.md` 里登记，因为 `pkgs --update` 会覆盖。
