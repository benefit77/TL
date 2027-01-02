# 芯辰 libIoPort SDK

本目录文件来自：

`/home/benefit/project/gpio/芯辰/XC_GPIO_Demo-BAK-1207.rar`

包含芯辰提供的主要板卡 GPIO/看门狗运行库和 Windows 驱动：

- `libIoPortx86.dll` / `libIoPortx64.dll`
- `Wbhwdoct.dll` / `Wbhwdoct64.dll`
- `WBHWDOCT.sys` / `WBHWDOCT64.sys`
- `VC_redist.x64.exe`（芯辰 DLL 所需的 VC++ 2015-2022 Runtime 安装程序）
- `linux-driver/`（芯辰 `/dev/xc_gpio` 驱动源码与测试程序）

Windows 构建会把上述文件复制到 `gpiowdt.exe` 同一目录。程序根据自身位数加载对应的
`libIoPort` DLL，并通过 `PROJECT_IDENT` 初始化目标主板。

这些二进制文件由原厂商提供。重新发布或量产前需要确认厂商授权、Windows 驱动签名以及
Visual C++ Runtime 部署要求。
