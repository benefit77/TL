# COM_and_RJ45_TEST Windows XP 串口版

本版本是面向 Windows XP / 2003 的原生 32 位 Win32 程序，不依赖 Qt、CAN
厂商库或 VC++ 运行库。为了保持 XP 兼容性，只保留串口握手测试功能。

## 系统要求

- Windows XP SP3 32 位或更高版本
- 可运行 32 位程序的 Windows XP Professional x64
- 不需要安装 Qt 或其他运行库

## 串口参数

- 波特率：115200
- 数据位：8
- 校验：无
- 停止位：1
- 流控：无
- 默认超时：500 ms，可设置为 100～5000 ms

## 测试流程

1. 等待被测设备发送 `ready`。
2. 发送 `YES\r\n`，等待 `OK1`。
3. 发送 `OK2\r\n`，等待 `OK3`。
4. 显示每个串口及最终通过数量。

程序从
`HKEY_LOCAL_MACHINE\HARDWARE\DEVICEMAP\SERIALCOMM`
读取当前串口；未读取到串口时列出 `COM1`～`COM32`。端口框可直接输入
未列出的名称，例如 `COM7` 或 `COM12`。

## 构建

GitHub Actions 使用 Qt 官方归档中的 MinGW 4.9.2 32 位工具链构建，PE
子系统版本设为 Windows XP 的 5.1。
