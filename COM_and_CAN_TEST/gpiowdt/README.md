# GPIO / 看门狗集成模块

本目录是集成到 `COM_and_CAN_TEST` 中的 GPIO/看门狗测试模块，提供 Linux 和
Windows 两套硬件后端；识别到 U4282 时则由 `u4282/` 中的 TCA9554 后端接管
GPIO。主程序会在串口测试区域右侧显示该面板。

## 平台实现

### Linux

Linux 后端是 `LinuxGpioWdtBackend`：

- GPIO：操作 `/dev/hzx_gpio`，使用 `gpio.zip` 中的 `sio_gpio` 驱动 ioctl 接口。
- 看门狗：优先使用 `/dev/hzx_wdt`，不存在时回退到标准 `/dev/watchdog`。
- 如果设备节点不存在且 `sio_gpio` 未加载，会搜索并 `insmod sio_gpio.ko`。
- 只卸载由本程序加载的 `sio_gpio`，不会主动卸载系统已有的 GPIO/看门狗模块。
- 设备权限应由 root 运行或 udev 规则授予，程序不再执行 `chmod a+rw`。

部署时，把与目标主板和内核版本匹配的 `sio_gpio.ko` 放到可执行文件同目录或系统模块目录。

### Windows

Windows 后端是 `WindowsGpioWdtBackend`，复用 `源码-xl.zip` 中的
`libsiogpio`/WinRing0 实现，不依赖 Linux `.ko`：

- GPIO：通过 WinRing0 访问 Super I/O GPIO 寄存器。
- 看门狗：调用 `libsiogpio` 的看门狗 API；C641 使用 `gpio.zip` C641 驱动中的
  GPIO1/ITE 兼容看门狗寄存器流程。
- 设备：无需 `/dev` 节点，程序自动加载可执行文件同目录中的 WinRing0 驱动。
- 权限：必须以管理员身份运行。
- 清理：退出程序时停止并删除临时 WinRing0 服务，释放
  `WinRing0x64.sys` / `WinRing0x86.sys` 文件占用。

Windows 版本提供以下主板引脚配置：

- `(C19,C43,C58,C81)`
- `C110 v1.2`
- `C365`
- `TL670`
- `C641 (GPIO1)`
- `U4282 (TCA9554 @ 0x40)`（切换后使用独立 TCA9554/SMBus 后端）
- `SD64122 (USB/RS232 12V)`（切换后使用 Seavo I/O 12V 电源后端）

这些配置的 8 路引脚顺序与 `gpio.zip` 中对应 Linux 驱动保持一致。请选择与目标主板
完全一致的配置；选择错误可能控制错误的引脚。

`libsiogpio` 沿用 BIOS 固定的 GPIO 方向，不负责重新配置方向、上下拉或驱动模式。

> C641 厂商只提供了 GPIO 文档。C641 看门狗寄存器沿用现有 Linux 驱动中的 ITE
> 兼容布局，首次上机时应该先断电确认寄存器或单独验证看门狗，不要直接用于无人值守设备。

## 构建

### Linux

```bash
cd ..
qmake COM_and_RJ45_TEST.pro
make -j"$(nproc)"
```

当前验证环境使用 Qt 5.12.8。

### Windows

推荐 Qt 5 MSVC 套件（Qt 5.12 或 5.15）：

```bat
qmake COM_and_RJ45_TEST.pro
nmake
```

在 Qt Creator 中打开 `COM_and_RJ45_TEST.pro`，选择相应的 MSVC Desktop Kit
后构建即可。

Windows 构建会自动把以下文件复制到可执行文件目录：

- `third_party/winring0/WinRing0x64.sys`
- `third_party/winring0/WinRing0x86.sys`

发布时还需要使用 `windeployqt COM_and_RJ45_TEST.exe` 部署 Qt DLL。将
`WinRing0x64.sys` 和 `WinRing0x86.sys` 放在 `COM_and_RJ45_TEST.exe` 同一目录，
并通过“以管理员身份运行”启动。

## 安全与发布说明

- WinRing0 具有直接端口访问能力，Windows 版必须保留管理员权限要求，不要授予普通用户。
- WinRing0 可能被安全软件或 Windows 驱动签名策略拦截。它适合研发、产测和受控设备；
  正式量产版本建议替换为经过签名和审计的专用 Windows 内核驱动。
- 看门狗一旦启动，程序异常退出时可能触发硬件复位；生产环境需要同时设计自动喂狗策略和
  退出清理流程。

## 目录

- `gpiowdtwindow.*`：Qt 界面。
- `gpiowdtbackend.h`：平台后端抽象接口。
- `linuxgpiowdtbackend.*`：Linux `/dev/hzx_gpio` 和 watchdog 后端。
- `windowsgpiowdtbackend.*`：Windows WinRing0/libsiogpio 后端。
- `../u4282/`：U4282 TCA9554 后端及 SMBus 厂商库加载。
- `third_party/libsiogpio/`：集成到主项目的 source-xl 底层库。
- `third_party/winring0/`：集成到主项目的 WinRing0 驱动。
