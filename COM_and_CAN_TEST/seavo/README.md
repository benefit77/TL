# 信步 / Seavo 通用 I/O GPIO

本后端通过 `SvApiLib` 的 I/O 端口接口，支持按主板说明书配置 4 路 DI 和
4 路 DO。每个通道使用“十六进制 I/O 端口:bit”格式，例如 `0xA06:2`，
允许不同通道分散在多个端口。

## 配置

在 `COM_and_CAN_TEST.ini` 中添加：

```ini
[SeavoGPIO]
out1=0xA06:2
out2=0xA06:3
out3=0xA06:4
out4=0xA07:0
in1=0xA07:6
in2=0xA07:7
in3=0xA06:0
in4=0xA06:1
```

格式要求：

- 端口范围 `0x0000`～`0xFFFF`。
- bit 范围 `0`～`7`。
- `out1`～`out4` 是最多四路输出，`in1`～`in4` 是最多四路输入；当前版本
  要求八项完整填写。
- 读到端口后只修改对应 bit，其他 bit 原样保留；写入后会回读校验。

Windows 主板下拉框选择：

```text
[信步] 自定义 I/O GPIO
```

Linux 或需要启动时自动选择时，在 `[GPIO]` 中设置：

```ini
windows_profile=seavo
```

也可以启动时加 `--gpio` 后手动进入 GPIO 菜单。

## 主板示例

`SV1a-19024P-C(F8)` 使用 `0xA06` 和 `0xA07`：

```ini
out1=0xA06:2
out2=0xA06:3
out3=0xA06:4
out4=0xA07:0
in1=0xA07:6
in2=0xA07:7
in3=0xA06:0
in4=0xA06:1
```

`SV3b-64126-C (VR104-J6412)` 全部使用 `0xA06`：

```ini
out1=0xA06:4
out2=0xA06:5
out3=0xA06:6
out4=0xA06:7
in1=0xA06:0
in2=0xA06:1
in3=0xA06:2
in4=0xA06:3
```

Linux 需要 root/sudo；Windows 需要管理员权限并安装随包附带的
`SvIoCtrlx64.sys` 驱动。
