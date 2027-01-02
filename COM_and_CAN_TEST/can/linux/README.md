# Linux CAN 动态库

Linux x86_64 厂商库位于：

```text
can/linux/cx/libcontrolcan.so
can/linux/zy/libusbcan.so
can/linux/tl/libucan2.so
can/linux/tl/libucan2_dev2.so
```

以上文件已从 `COM_NET_CAN_TEST_Linux.zip` 整理进仓库，GitHub Actions 和
`ci/build_linux_appimage.sh` 会自动打包。

AppImage 已内置 Qt、libusb、GL/X11 和基础系统运行库。厂商库如果有额外依赖，
应放在同一个子目录或使用构建环境中的标准系统库完成链接。
