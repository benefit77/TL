# SvApiLib 共享厂商库

`svapilib` 存放 U4282 TCA9554 GPIO、SD64122 12V 电源控制和信步自定义
GPIO 共用的 Seavo `SvApiLib` 厂商运行库。

```text
svapilib/
├── linux/libSvApi.so
└── windows/
    ├── SvApiLibx64.dll
    ├── SvIoCtrl.sys
    └── SvIoCtrlx64.sys
```

- Linux 需要 root/sudo，程序从 `svapilib/linux` 或程序目录加载
  `libSvApi.so`。
- Windows 需要管理员权限及驱动，程序从 `svapilib/windows` 或程序目录加载
  `SvApiLibx64.dll`；发布包同时把 DLL 和驱动放在程序根目录，便于驱动组件
  正常注册。
- AppImage 会把 `libSvApi.so` 放入内部 `usr/bin/svapilib/linux`，ARM64
  发布包不包含 x86_64 的 `libSvApi.so`。
