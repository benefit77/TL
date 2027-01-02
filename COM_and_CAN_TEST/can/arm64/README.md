# Linux ARM64 CAN 动态库

厂家压缩包提供了以下同星 TL-MCANFD ARM64 动态库：

```text
can/arm64/tl/libucan2.so
can/arm64/tl/libucan2_dev2.so
```

两个文件均为 ELF64 AArch64，依赖 `libusb-1.0.so.0`。ARM64 发布包会把它们
放入 `can/arm64/tl`，并把 `libusb-1.0.so.0` 打包到 `lib` 目录。

厂家压缩包没有提供创芯 `libcontrolcan.so` 和致远 `libusbcan.so` 的 ARM64
版本，因此 `can/arm64/cx`、`can/arm64/zy` 当前只放说明文件。拿到对应
ARM64 库后放入相应目录并重新运行 ARM64 构建即可自动打包。
