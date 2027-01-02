# U4282 TCA9554 GPIO 集成

本目录保留 U4282 TCA9554 GPIO 功能并集成到 `COM_and_CAN_TEST`，复用主程序
的 GUI/TUI GPIO 面板。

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

不再需要单独的 `u4282=` 配置项：界面下拉框选 U4282 即使用 TCA9554
后端，未识别主板时可用全局 `windows_profile=u4282` 指定。

发布包会在共享目录 `svapilib/linux/libSvApi.so` 或
`svapilib/windows/SvApiLibx64.dll` 保留厂商库，同时 AppImage 内也会内置
对应 Linux 库。U4282、SD64122 与信步 GPIO 共用同一份 Seavo 厂商库；
Windows 包根目录还会包含 `SvIoCtrlx64.sys` 和 `SvIoCtrl.sys`。
