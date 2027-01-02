# GPIO / 看门狗集成模块

本目录是集成到 `COM_and_CAN_TEST` 中的 GPIO/看门狗测试模块，提供 Linux 和
Windows 两套硬件后端；同时集成了芯辰 `libIoPort` SDK、U4282 TCA9554、
SD64122 12V 电源和信步 I/O 后端。主程序会在串口测试区域右侧显示该面板。

## 平台实现

### Linux

Linux 后端是 `LinuxGpioWdtBackend`：

- `gpio.zip` 模式操作 `/dev/hzx_gpio`，使用 ioctl 类型 `'H'`。
- 芯辰模式操作 `/dev/xc_gpio`，使用 ioctl 类型 `'X'`，同一进程中不会混用。
- 看门狗：优先使用 `/dev/hzx_wdt`，不存在时回退到标准 `/dev/watchdog`。
- 芯辰 Linux 驱动没有看门狗接口，选择芯辰模式时看门狗区域隐藏。
- 如果设备节点不存在且 `sio_gpio` 未加载，会搜索并 `insmod sio_gpio.ko`。
- 只卸载由本程序加载的 `sio_gpio`，不会主动卸载系统已有的 GPIO/看门狗模块。
- 设备权限应由 root 运行或 udev 规则授予，程序不再执行 `chmod a+rw`。

部署时，把与目标主板和内核版本匹配的 `sio_gpio.ko` 放到可执行文件同目录或系统模块目录。
`gpio.zip` 和芯辰驱动的模块名都叫 `sio_gpio`，同一台机器只能部署其中一种。
芯辰驱动源码位于 `third_party/xinchen/linux-driver/`，其中的 `gpio_pin[8]`
必须按真实主板填写。

### Windows

Windows 后端是 `WindowsGpioWdtBackend`，复用 `源码-xl.zip` 中的
`libsiogpio`/WinRing0，并动态加载芯辰 `libIoPort` SDK，不依赖 Linux `.ko`：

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
- `[芯辰] ITX19D` 等 37 个 `PROJECT_IDENT` 型号（使用芯辰 SDK）
- 数字 section 定义的全部 `[信步] ...` 自定义规则
- `[研域] ...` 规则由 `YanyuGPIO.ini` 动态定义

三个厂商规则文件：

- `YanyuGPIO.ini`：研域 8 个物理引脚和 `standard`/`c641` 驱动类型。
- `XinchenGPIO.ini`：芯辰显示名称与 `project_id`。
- `SeavoGPIO.ini`：信步四路 DO/DI 的 `端口:bit`。

这些配置的 8 路引脚顺序与 `gpio.zip` 中对应 Linux 驱动保持一致。请选择与目标主板
完全一致的配置；选择错误可能控制错误的引脚。

`libsiogpio` 沿用 BIOS 固定的 GPIO 方向，不负责重新配置方向、上下拉或驱动模式。

芯辰 Windows 后端会：

- 加载 `libIoPortx64.dll` / `libIoPortx86.dll`，按主板对应的 `PROJECT_IDENT`
  初始化。
- 将 DO1..DO4 映射为 JGPIO3/5/7/9，将 DI1..DI4 映射为 JGPIO4/6/8/10。
- 显式配置 GPIO 方向，并支持芯辰看门狗的开始、停止和喂狗接口。
- 与 WinRing0/Seavo 后端互斥，切换型号时先关闭当前驱动。

通用信步 I/O GPIO 后端使用 `SeavoGPIO.ini` 中配置的四路 DO/DI 端口和
bit，读写时保留同字节其它位并回读校验；配置文件格式见 `seavo/README.md`。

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
- `svapilib/windows/SvApiLibx64.dll`
- `svapilib/windows/SvIoCtrl.sys`
- `svapilib/windows/SvIoCtrlx64.sys`
- `third_party/xinchen/libIoPortx64.dll`
- `third_party/xinchen/libIoPortx86.dll`
- `third_party/xinchen/Wbhwdoct.dll`
- `third_party/xinchen/Wbhwdoct64.dll`
- `third_party/xinchen/WBHWDOCT.sys`
- `third_party/xinchen/WBHWDOCT64.sys`
- `third_party/xinchen/VC_redist.x64.exe`

发布时还需要使用 `windeployqt COM_and_RJ45_TEST.exe` 部署 Qt DLL。将
`WinRing0x64.sys` 和 `WinRing0x86.sys` 放在 `COM_and_RJ45_TEST.exe` 同一目录，
并通过“以管理员身份运行”启动。

## 安全与发布说明

- WinRing0 具有直接端口访问能力，Windows 版必须保留管理员权限要求，不要授予普通用户。
- WinRing0 可能被安全软件或 Windows 驱动签名策略拦截。它适合研发、产测和受控设备；
  正式量产版本建议替换为经过签名和审计的专用 Windows 内核驱动。
- 芯辰 `libIoPort` DLL 依赖 VC++ Runtime，发布包附带 `VC_redist.x64.exe`；其
  `WBHWDOCT` 驱动同样可能被安全软件或签名策略拦截。
- 看门狗一旦启动，程序异常退出时可能触发硬件复位；生产环境需要同时设计自动喂狗策略和
  退出清理流程。

## 目录

- `gpiowdtwindow.*`：Qt 界面。
- `gpiowdtbackend.h`：平台后端抽象接口。
- `linuxgpiowdtbackend.*`：Linux `/dev/hzx_gpio`、`/dev/xc_gpio` 和 watchdog 后端。
- `windowsgpiowdtbackend.*`：Windows WinRing0/libsiogpio 与芯辰 SDK 后端。
- `xinchenprofiles.*`：芯辰 37 个 `PROJECT_IDENT` 型号定义和 DMI 识别。
- `../u4282/`：U4282 TCA9554 后端及 SMBus 厂商库加载。
- `../svapilib/`：U4282、SD64122 与信步 GPIO 共用的 Seavo 厂商运行库。
- `third_party/libsiogpio/`：集成到主项目的 source-xl 底层库。
- `third_party/winring0/`：集成到主项目的 WinRing0 驱动。
- `third_party/xinchen/`：芯辰 DLL、驱动、VC++ Runtime 安装程序和 Linux 驱动源码。
