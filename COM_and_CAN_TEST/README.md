# COM_and_CAN_TEST

Qt 5 GUI/TUI 串口/CAN 总线测试工具。支持串口通信测试、SocketCAN 以及同星/创芯/致远 USB CAN 模块测试。

---

## 环境要求 (Ubuntu Server)

```bash
# 编译依赖
sudo apt install build-essential qtbase5-dev libqt5serialport5-dev libusb-1.0-0-dev

# 运行时依赖
sudo apt install libqt5serialport5 libqt5widgets5 libusb-1.0-0

# CAN 工具（可选，用于调试）
sudo apt install can-utils
```

---

## 编译

```bash
cd COM_and_CAN_TEST
qmake COM_and_RJ45_TEST.pro
make -j$(nproc)
```

生成可执行文件 `COM_and_RJ45_TEST`。

---

## GitHub Actions 自动构建

工作流位于仓库根目录的 `.github/workflows/com-can-test.yml`，推送或提交 Pull
Request 时会生成以下制品：

- `COM_and_RJ45_TEST-linux-x86_64`：Linux 压缩包，内含通用 AppImage、
  `COM_and_CAN_TEST.ini`、`YanyuGPIO.ini`、`XinchenGPIO.ini`、
  `SeavoGPIO.ini`、说明文档和 `can/linux` 厂商库目录。AppImage 在
  CentOS 7.9 中构建，并自动在 CentOS 7.9、Ubuntu 18.04、Ubuntu 20.04 中
  验证启动。
- `COM_and_RJ45_TEST-windows-x64`：使用 Qt 5.15.2 MinGW 64 位构建，包含
  `windeployqt` 生成的运行时、主配置、三个厂商 GPIO 配置、WinRing0 驱动
  和 `can/windows` 厂商 DLL 目录。
- `COM_and_RJ45_TEST-linux-aarch64`：Ubuntu 18.04 ARM64 构建的便携压缩包，
  包含 Qt 运行库、Qt 插件、libusb、配置文件、GPIO 驱动源码和
  `can/arm64/tl` 同星 CAN 库，并在 Ubuntu 18.04、20.04 ARM64 中验证。
- `COM_and_RJ45_TEST-windows-xp`：直接使用本项目同一套
  `COM_and_RJ45_TEST.pro` 和源码，通过 `CONFIG+=windows_xp` 与 Qt 5.6.3 /
  MinGW 4.9.2 32 位构建，并打包所需 Qt 运行库。XP 模式隐藏依赖现代驱动的
  主板 GPIO 面板，完整保留串口测试。

推送 `v*` 标签时，工作流会在全部构建和兼容性验证通过后，自动创建 GitHub
Release 并上传四个发布压缩包。

Linux 包会在 `svapilib/linux/libSvApi.so` 放置 U4282 TCA9554 GPIO、
SD64122 的 12V 电源控制和信步自定义 GPIO 共用的 Seavo 厂商库，AppImage
内部也会内置同一份库。
Windows 包会在程序根目录和 `svapilib/windows` 放入
`SvApiLibx64.dll`、`SvIoCtrlx64.sys`、`SvIoCtrl.sys`。

Linux 包的 `xinchen/linux-driver` 包含芯辰 `/dev/xc_gpio` 驱动源码；Windows
包在程序根目录和 `xinchen/windows` 包含芯辰 `libIoPort`、`Wbhwdoct`、
`WBHWDOCT` 驱动以及 `VC_redist.x64.exe`。

最低构建基线：

```text
Ubuntu 18.04 ARM64 / Qt 5.9
Ubuntu 20.04 x86_64 / Qt 5.12
CentOS 7.9 / Qt 5.9
Windows x64 / Qt 5.15 MinGW
Windows XP x86 / Qt 5.6.3 MinGW 4.9.2
```

Linux 只发布一个 AppImage。它使用 CentOS 7.9 的旧 glibc 环境构建，
因此同时兼容 CentOS 7.9、Ubuntu 18.04、Ubuntu 20.04 及更新版本。
解压 Linux 压缩包后，AppImage 位于包目录根部，厂商 `.so` 位于
`can/linux/{cx,zy,tl}`。没有 FUSE 的服务器可这样运行：

```bash
APPIMAGE_EXTRACT_AND_RUN=1 ./COM_and_RJ45_TEST-linux-x86_64.AppImage --tui
```

ARM64 版本不制作 AppImage，而是发布可直接解压运行的
`COM_and_RJ45_TEST-linux-aarch64.tar.gz`：

```bash
tar -xzf COM_and_RJ45_TEST-linux-aarch64.tar.gz
cd COM_and_RJ45_TEST-linux-aarch64
./run.sh --tui
```

ARM64 包以 Ubuntu 18.04 ARM64（glibc 2.27）为最低运行基线，并同时验证
Ubuntu 20.04 ARM64。厂家资料只提供同星 ARM64 驱动库；创芯、致远 ARM64
库需要后续补入 `can/arm64/cx`、`can/arm64/zy`。

Windows XP 版不维护独立应用源码，而是从 `COM_and_RJ45_TEST.pro` 增加
`CONFIG+=windows_xp` 构建，使用与主项目相同的串口界面和握手代码。
串口参数为 115200 8-N-1、默认 500 ms 超时，执行 `ready`、`YES/OK1`、
`OK2/OK3` 完整流程；PE 子系统版本设为 Windows XP 5.1。

动态库搜索优先级为：AppImage/程序同目录、同目录下的 `can/linux` 或
`can/windows`、程序内置库、当前工作目录。需要覆盖内置驱动时，可以直接把
厂商库放在 AppImage 同一目录；该目录也会加入 AppImage 的
`LD_LIBRARY_PATH`，便于同时加载厂商库的附属 `.so`。

需要启用的 CAN 厂商库要求如下，详细说明见
[can/README.md](can/README.md)：

```text
can/linux/cx/libcontrolcan.so
can/linux/zy/libusbcan.so
can/linux/tl/libucan2.so

can/windows/cx/ControlCAN.dll
can/windows/zy/ControlCAN.dll
can/windows/tl/libucan2.dll
```

---

## 运行

### 方式一：终端交互模式（推荐，纯命令行）

```bash
./COM_and_RJ45_TEST
```

终端模式不会创建 GUI 窗口，也不需要 X11、Wayland、WSLg 或 Qt 图形平台。
菜单中可以扫描并测试串口、探测和测试 CAN 通道，以及控制 GPIO 和看门狗。

在 Ubuntu Server Live、SSH 或没有 `DISPLAY` 的系统中，直接运行程序也会
自动进入终端模式。在 WSL2 中为了避免图形界面字体问题，也默认进入终端模式。
需要显式打开图形界面时使用：

```bash
./COM_and_RJ45_TEST --gui
./COM_and_RJ45_TEST --tui
```

也可以继续使用 `QT_QPA_PLATFORM=offscreen`，程序会自动切换到终端模式。

### 方式二：图形界面

在 Windows 或普通 Linux 桌面环境中直接运行：

```bash
./COM_and_RJ45_TEST
```

需要远程查看图形界面时可以使用 Xvfb：

```bash
sudo apt install xvfb
xvfb-run ./COM_and_RJ45_TEST --gui
```

---

## CAN 测试配置

程序自动按以下顺序检测 CAN 设备：

```
SocketCAN (can0/can1) → 同星 TL-MCANFD → 创芯 CX_USBCAN → 致远 ZY_USBCAN
```

### 1. SocketCAN（系统原生 CAN 接口）

适用于 SPI CAN 模块（如 MCP2515）、PCIe CAN 卡、或纯软件虚拟 CAN。

```bash
# 加载内核模块
sudo modprobe can
sudo modprobe can_raw
sudo modprobe can_dev

# 配置并启用 CAN 接口
sudo ip link set can0 type can bitrate 500000
sudo ip link set up can0

# 如需 CAN FD
sudo ip link set can0 type can bitrate 500000 dbitrate 2000000 fd on

# 验证
ip -details link show can0
```

> 程序内部 `autoConfigCanInterface()` 会自动执行 `ip link set` 配置（波特率 500k）。

#### 模拟 CAN 对手（回环测试）

需要另一个设备回复 ID=`0x101`、data[0]=轮次(1~10) 的 CAN 帧。可用 `cangen` 模拟：

```bash
# 终端 1：监听
candump can0

# 终端 2：自动回复（模拟 DUT）
cangen can0 -I 0x101 -L 8 -D i1234567 -g 50
```

### 2. 同星 TL-MCANFD（USB）

需要 `libucan2.so` 动态库和 libusb。

```bash
# 安装 libusb
sudo apt install libusb-1.0-0-dev

# 查看 USB 设备
lsusb

# udev 权限（替换 VID 为实际值）
sudo tee /etc/udev/rules.d/99-tlcan.rules << 'EOF'
SUBSYSTEM=="usb", ATTRS{idVendor}=="1d6b", MODE="0666", GROUP="plugdev"
EOF
sudo udevadm control --reload-rules
sudo udevadm trigger

# 将 libucan2.so 放在可执行文件同级目录
cp libucan2.so ./
```

### 3. 创芯 CX_USBCAN（USB）

需要 `libcontrolcan.so` 动态库。

```bash
mkdir -p cx
cp libcontrolcan.so ./cx/

# USB 权限
sudo tee /etc/udev/rules.d/99-cxcan.rules << 'EOF'
SUBSYSTEM=="usb", ATTRS{idVendor}=="04d8", ATTRS{idProduct}=="0053", MODE="0666", GROUP="plugdev"
EOF
sudo udevadm control --reload-rules
sudo udevadm trigger
```

程序会枚举所有 `DeviceInd`，并遍历每台设备报告的 CAN 通道。插入多台
双通道 USBCAN 后，CAN 测试区会连续显示 `CAN1`、`CAN2`、`CAN3`、
`CAN4` 等，点击任意一项只会对对应的物理设备和通道执行握手测试。

如果旧版 `libcontrolcan.so` 没有导出 `VCI_FindUsbDevice2`，程序会依次尝试
`DeviceInd=0..15`，因此不依赖 `lsusb` 中设备显示的先后顺序。

### 4. 致远 ZY_USBCAN（USB）

需要 `libusbcan.so` 动态库。

```bash
mkdir -p zy
cp libusbcan.so ./zy/

# USB 权限（与创芯类似，根据实际 VID/PID 修改）
sudo tee /etc/udev/rules.d/99-zycan.rules << 'EOF'
SUBSYSTEM=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="a23c", MODE="0666"
EOF
sudo udevadm control --reload-rules
sudo udevadm trigger
```

---

## GPIO 与看门狗测试

程序默认只在检测到受支持的 GPIO 硬件时显示 GPIO/看门狗功能。

Linux 下满足以下任一条件时显示：

- 检测到 `/dev/hzx_gpio`。
- 检测到芯辰驱动节点 `/dev/xc_gpio`，或 BIOS/DMI 型号匹配芯辰主板列表。
- 在程序目录或系统模块目录找到 `sio_gpio.ko`。
- BIOS/DMI 主板型号包含 `U4282`，此时自动使用 TCA9554 GPIO 后端。
- BIOS/DMI 主板型号匹配 `SD64122`，此时使用双路 12V 电源后端。

Windows 下默认只为已支持的 `(C19,C43,C58,C81)`、`C110`、`C365`、
`TL670`、`C641` 研域主板和芯辰主板显示；BIOS/SMBIOS 识别到 `SD64122`
时自动选择双路 12V 电源控制，识别到 `U4282` 时自动切换到 TCA9554 GPIO
后端，设置 `windows_profile=seavo` 时显示信步规则。主板下拉框中的研域、
芯辰、信步规则均为动态读取：

- `YanyuGPIO.ini`：`[研域] C19/C110/C365/TL670/C641`
- `XinchenGPIO.ini`：`[芯辰] ...`，通过 `project_id` 指定 `PROJECT_IDENT`
- `SeavoGPIO.ini`：`[信步] ...`，通过 `端口:bit` 指定 I/O 映射

三份文件都支持多个数字 section；修改后重启软件即可在下拉框看到新规则。
其他主板默认隐藏，不会初始化 WinRing0。

不满足条件时，GUI 会隐藏右侧面板，TUI 会隐藏 GPIO 菜单。可以使用
`--gpio` 强制显示，或使用 `--no-gpio` 强制隐藏：

```bash
./COM_and_RJ45_TEST --gpio
./COM_and_RJ45_TEST --no-gpio
```

程序目录中的 `COM_and_CAN_TEST.ini` 可以作为部署兜底配置：

```ini
[GPIO]
# auto: 自动检测；show: 始终显示；hide: 始终隐藏
mode=auto

# Windows 型号识别兜底：
# c19_c43_c58_c81 / c110 / c365 / tl670 / c641 / u4282 / sd64122
# xinchen:ITX19D 等芯辰 37 个型号 / seavo / auto
windows_profile=auto
```

也可以使用环境变量 `COM_CAN_TEST_CONFIG=/path/to/file.ini` 指定其他配置文件。
优先级从高到低为：命令行参数、环境变量、配置文件、自动硬件检测。
在 Windows 界面中直接选择主板型号即可切换对应后端，例如选择
`U4282 (TCA9554 @ 0x40)` 使用 TCA9554，选择
`SD64122 (USB/RS232 12V)` 使用 I/O `0xA06`，选择 `[芯辰] ...` 使用芯辰
`libIoPort` SDK。

信步规则单独保存在 `SeavoGPIO.ini`，可以配置多个数字 section，每个
section 会生成一个下拉框规则，每个通道填写 `端口:bit`：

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

Windows 下拉框会自动出现 `[信步] SV1a-19024P-C(F8)` 和
`[信步] SV3b-64126-C (VR104-J6412)`；可继续增加 `[3]`、`[4]`。Linux 或
需要指定规则时设置 `windows_profile=seavo:2`。完整示例见
[seavo/README.md](seavo/README.md)。

芯辰 Windows 规则单独保存在 `XinchenGPIO.ini`，格式为：

```ini
[1]
name=ITX86M
project_id=27
```

研域 Windows 规则单独保存在 `YanyuGPIO.ini`，格式为：

```ini
[1]
name=C365
pins=10,36,23,37,80,86,81,87
driver=standard

[2]
name=C641 (GPIO1)
pins=7,3,2,6,4,0,5,1
driver=c641
```

支持该功能时，串口测试区域右侧会显示独立的“GPIO / 看门狗控制”面板，包含：

- 4 路数字输出和 4 路数字输入状态。
- 看门狗超时时间设置、启动、停止和手动/自动喂狗。

Linux 后端使用 `/dev/hzx_gpio` 和 `/dev/hzx_wdt`（或 `/dev/watchdog`）。
如果系统中有匹配内核的 `sio_gpio.ko`，程序会尝试自动加载。
芯辰 Linux 模式使用 `/dev/xc_gpio` 和 ioctl 类型 `'X'`，该示例驱动没有
看门狗接口。Linux 发布包会在 `xinchen/linux-driver` 附带驱动源码，需要按
目标内核和芯辰 FAE 提供的 `gpio_pin[8]` 参数重新编译 `sio_gpio.ko`。

Windows 后端使用项目内的 `libsiogpio` 和 WinRing0。Windows 构建会通过
`qmake` 自动把 `WinRing0x64.sys`、`WinRing0x86.sys` 复制到可执行文件目录；
运行时需要根据主板型号选择正确配置，并以管理员身份启动。
程序退出时会关闭 WinRing0 设备句柄、停止并删除其临时内核驱动服务，释放
`WinRing0*.sys`，不会继续占用原项目目录中的驱动文件。

U4282 后端通过信步 `SvApiLib` 访问 SMBus 地址 `0x40` 上的 TCA9554：

- DI1..DI4 对应 bit 7..4，只读并每 200 ms 刷新。
- DO1..DO4 对应 bit 3..0，点击即可翻转输出。
- Linux 必须以 root/sudo 运行，Windows 必须以管理员身份运行并安装厂商驱动。
- U4282 没有独立看门狗通道，因此看门狗区域会自动隐藏。

SD64122 后端复用同一个 Seavo `SvApiLib` 访问 I/O 端口 `0xA06`：

- bit 0：USB +12V 开关。
- bit 1：RS232 +12V 开关。
- 操作时保留寄存器其他位，写入后会回读校验。
- Linux 需要 root/sudo，Windows 需要管理员权限并安装随包附带的
  `SvIoCtrlx64.sys` 驱动。

芯辰 Windows 后端通过 `libIoPortx64.dll` 按 `PROJECT_IDENT` 初始化主板：

- DO1..DO4 映射为 JGPIO3/5/7/9，DI1..DI4 映射为 JGPIO4/6/8/10。
- 看门狗使用 `OpenWatchdogTimer`、`ModWatchdogTimer`、
  `WatchdogTimerKeepAlive`、`CloseWatchdogTimer`。
- Windows 包在根目录及 `xinchen/windows` 附带 `libIoPort`、`Wbhwdoct`、
  `WBHWDOCT` 驱动和 `VC_redist.x64.exe`。
- 芯辰和 WinRing0 不会同时初始化；切换主板型号时会先关闭旧后端。

详细说明见 [gpiowdt/README.md](gpiowdt/README.md)。
U4282 接入与配置说明见 [u4282/README.md](u4282/README.md)。
SD64122 接入说明见 [sd64122/README.md](sd64122/README.md)。
信步通用配置说明见 [seavo/README.md](seavo/README.md)。

---

## 串口测试配置

程序自动扫描可用串口，对每个串口执行三步握手协议：

```
发送方 → "YES\r\n"   等待 "OK1"
发送方 → "OK2\r\n"   等待 "OK3"
```

被测设备（DUT）需要运行以下逻辑：

```python
# Python 示例：串口 DUT
import serial, time
ser = serial.Serial('/dev/ttyXXX', 115200)
while True:
    data = ser.read()  # 收到 'Y' 开头
    if b'YES' in data:
        ser.write(b'OK1\r\n')
        time.sleep(0.05)
        ser.write(b'OK3\r\n')
```

---

## 诊断命令

```bash
# CAN 接口状态
ip link show can0
ip -details link show can0
cat /sys/class/net/can0/type

# 调试 CAN 帧
candump can0

# USB 设备
lsusb
lsusb -t

# 查看内核 CAN 日志
dmesg | grep -i can

# 检查串口
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

---

## 常见问题

| 问题 | 原因 | 解决 |
|---|---|---|
| `QLibrary::load()` 失败 | 缺少 `.so` 或路径不对 | 将 `libucan2.so`/`libcontrolcan.so`/`libusbcan.so` 放在可执行文件同级 |
| `libusb` 相关错误 | 未安装 libusb | `sudo apt install libusb-1.0-0-dev` |
| CAN socket 创建失败 | 未加载内核模块 | `sudo modprobe can can_raw` |
| USB 设备无权限 | 缺少 udev 规则 | 参考上方创建 `/etc/udev/rules.d/99-*.rules` |
| `QXcbConnection: Could not connect to display` | 无 X11 显示 | 改用 `QT_QPA_PLATFORM=offscreen` 或 `xvfb-run` |
