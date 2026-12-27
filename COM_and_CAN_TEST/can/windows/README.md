# Windows CAN 动态库

请把 Windows x64 厂商 DLL 放到以下位置：

```text
can/windows/cx/ControlCAN.dll
can/windows/zy/ControlCAN.dll
can/windows/tl/libucan2.dll
```

如果厂商 DLL 还依赖其他 DLL，请一并放入相同的 `cx`、`zy` 或 `tl` 子目录。
发布压缩包会保留整个 `can/windows` 目录。
