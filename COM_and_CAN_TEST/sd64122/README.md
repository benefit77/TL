# SD64122 12V 电源控制集成

本目录把 `SD64122.zip` 中的 `PowerControlQt` 功能并入主程序：

- USB +12V：I/O 端口 `0xA06`，bit 0。
- RS232 +12V：I/O 端口 `0xA06`，bit 1。
- 底层通过信步 `SvApiLib` 访问 Super I/O 端口。
- Linux 需要 root/sudo；Windows 需要管理员权限及 `SvIoCtrlx64.sys` 驱动。

Windows 主板下拉框提供 `SD64122 (USB/RS232 12V)`。BIOS/SMBIOS 型号包含
`SD64122` 时会自动选择，也可以手动切换。

配置文件 `COM_and_CAN_TEST.ini` 支持：

```ini
[GPIO]
sd64122=auto
# auto / enable / disable
```

临时强制指定可使用：

```bash
COM_CAN_TEST_SD64122=enable ./COM_and_RJ45_TEST --tui
```
