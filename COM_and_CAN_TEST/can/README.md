# CAN 厂商库目录

发布包统一从 `can` 目录收集 CAN 适配器动态库。请放入与目标平台和目标程序
位数一致的厂商库：

```text
can/
├── linux/
│   ├── cx/libcontrolcan.so      # 创芯 CX_USBCAN
│   ├── zy/libusbcan.so          # 致远 ZY_USBCAN
│   └── tl/
│       ├── libucan2.so
│       └── libucan2_dev2.so
├── arm64/
│   └── tl/
│       ├── libucan2.so
│       └── libucan2_dev2.so
└── windows/
    ├── cx/ControlCAN.dll         # 创芯 CX_USBCAN，64 位
    ├── zy/ControlCAN.dll         # 致远 ZY_USBCAN，64 位
    └── tl/libucan2.dll           # 同星 TL-MCANFD，64 位
```

该目录中的库会在 GitHub Actions 打包时自动收集：

- Linux 库会放进 AppImage，同时保留 Linux 压缩包中的外部副本。
- Windows DLL 会放进 `can/windows` 目录，程序优先从该目录加载。
- 旧版项目根目录下的 `cx/`、`zy/`、`libucan2/` 部署方式仍然兼容。

当前仓库已经包含 `COM_NET_CAN_TEST_Linux.zip` 中的四个 Linux x86_64 CAN
库及其 ARM64 同星库。ARM64 没有提供创芯、致远厂商库，对应目录会保留说明
文件。Windows 厂商 DLL 仍按实际设备按需补充，不会用空文件冒充厂商库。
