# 信步 / Seavo 通用 I/O GPIO

本后端通过 `SvApiLib` 的 I/O 端口接口，支持按主板说明书配置 4 路 DI 和
4 路 DO。每个通道使用“十六进制 I/O 端口:bit”格式，例如 `0xA06:2`，
允许不同通道分散在多个端口。

## 配置

信步规则单独保存在 `SeavoGPIO.ini` 中，可以配置多个数字 section。每个
section 会出现在主板下拉框中，`name` 是显示名称：

```ini
[1]
name=SV1a-19024P-C(F8)
out1=0xA06:2
out2=0xA06:3
out3=0xA06:4
out4=0xA07:0
in1=0xA07:6
in2=0xA07:7
in3=0xA06:0
in4=0xA06:1

[2]
name=SV3b-64126-C (VR104-J6412)
out1=0xA06:4
out2=0xA06:5
out3=0xA06:6
out4=0xA06:7
in1=0xA06:0
in2=0xA06:1
in3=0xA06:2
in4=0xA06:3
```

格式要求：

- 端口范围 `0x0000`～`0xFFFF`。
- bit 范围 `0`～`7`。
- 每个规则中的 `out1`～`out4`、`in1`～`in4` 八项必须完整填写。
- 读到端口后只修改对应 bit，其他 bit 原样保留；写入后会回读校验。
- 可以增加 `[3]`、`[4]` 等 section，下拉框会自动出现对应规则。
- 兼容旧的单个 `[SeavoGPIO]` section。
- 仍兼容把规则写在旧版 `COM_and_CAN_TEST.ini` 中的部署方式。

可以通过环境变量指定其他规则文件：

```bash
COM_CAN_TEST_SEAVO_CONFIG=/path/to/SeavoGPIO.ini ./COM_and_RJ45_TEST
```

Windows 主板下拉框会显示：

```text
[信步] SV1a-19024P-C(F8)
[信步] SV3b-64126-C (VR104-J6412)
```

Linux 或需要指定启动规则时，在主配置 `COM_and_CAN_TEST.ini` 的 `[GPIO]`
中设置：

```ini
windows_profile=seavo
```

指定规则可使用 `windows_profile=seavo:2` 或
`windows_profile=seavo:SV1a-19024P-C(F8)`；也可以启动时加 `--gpio`
后手动进入 GPIO 菜单。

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

Linux 厂商库位于 `svapilib/linux/libSvApi.so`；Windows 厂商库位于
`svapilib/windows/SvApiLibx64.dll`，程序根目录也会保留 DLL 和驱动副本。
