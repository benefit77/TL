# Linux CAN 动态库

请把 Linux x86_64 厂商库放到以下位置：

```text
can/linux/cx/libcontrolcan.so
can/linux/zy/libusbcan.so
can/linux/tl/libucan2.so
```

AppImage 已内置 Qt、libusb、GL/X11 和基础系统运行库。厂商库如果有额外依赖，
应放在同一个子目录或使用构建环境中的标准系统库完成链接。
