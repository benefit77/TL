# U4282 TCA9554 GPIO 集成

本目录把原仓库 `U4282/TCA9554_GPIO_GUI` 的 GPIO 功能接入
`COM_and_CAN_TEST`，复用主程序的 GUI/TUI GPIO 面板。

## 硬件映射

- 控制器：TCA9554 / TCA9554A
- SMBus 地址：`0x40`
- 输入 DI1..DI4：bit 7..4
- 输出 DO1..DO4：bit 3..0
- 厂商库：Linux `libSvApi.so`，Windows `SvApiLibx64.dll`

Linux 访问 SMBus 需要 root 权限；Windows 需要管理员权限以及厂商驱动。
U4282 没有独立看门狗通道，因此识别为 U4282 时主界面会隐藏看门狗区域。

## 设备选择

默认从 Linux `/sys/class/dmi/id/*` 或 Windows BIOS/SMBIOS 信息中查找
`U4282`。Windows 的主板下拉框也已包含 `U4282 (TCA9554 @ 0x40)`，
可与其他主板配置直接切换；选择 U4282 后会自动关闭 WinRing0 服务并改用
TCA9554。

也可以在 `COM_and_CAN_TEST.ini` 中设置：

```ini
[GPIO]
u4282=auto
# auto: 按机器型号自动识别
# tca9554: 强制使用 U4282 TCA9554 后端
# off: 禁用 U4282 TCA9554 后端
```

临时调试可使用环境变量：

```bash
COM_CAN_TEST_U4282=tca9554 ./COM_and_RJ45_TEST --tui
COM_CAN_TEST_U4282=off ./COM_and_RJ45_TEST --tui
```

发布包会在 `u4282/linux/libSvApi.so` 或 `u4282/windows/SvApiLibx64.dll`
保留厂商库，同时 AppImage 内也会内置对应 Linux 库。SD64122 与 U4282
共用同一份 Seavo 厂商库；Windows 包中的 `u4282/windows` 还会包含
`SvIoCtrlx64.sys` 和 `SvIoCtrl.sys`。
