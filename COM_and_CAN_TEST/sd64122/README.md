# SD64122 12V 电源控制集成

本目录把 `SD64122.zip` 中的 `PowerControlQt` 功能并入主程序：

- USB +12V：I/O 端口 `0xA06`，bit 0。
- RS232 +12V：I/O 端口 `0xA06`，bit 1。
- 底层通过信步 `SvApiLib` 访问 Super I/O 端口。
- Linux 需要 root/sudo；Windows 需要管理员权限及 `SvIoCtrlx64.sys` 驱动。

Windows 主板下拉框提供 `SD64122 (USB/RS232 12V)`。BIOS/SMBIOS 型号包含
`SD64122` 时会自动选择，也可以手动切换。

不再需要单独的 `sd64122=` 配置项：界面下拉框选 SD64122 即使用
I/O `0xA06` 后端；未识别主板时可使用全局 `windows_profile=sd64122`。

Linux 发布包的厂商库位于 `sd64122/linux/libSvApi.so`，同时 AppImage
内部也内置同一份库。Windows 发布包的 `sd64122/windows` 包含
`SvApiLibx64.dll`、`SvIoCtrlx64.sys` 和 `SvIoCtrl.sys`，程序根目录和
`u4282/windows` 也保留一份兼容旧目录结构。
