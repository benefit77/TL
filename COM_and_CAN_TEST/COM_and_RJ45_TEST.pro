QT       += core gui
QT       += serialport

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++11

contains(CONFIG, windows_xp) {
    TARGET = COM_and_RJ45_TEST_XP
    DEFINES += COM_CAN_TEST_WINDOWS_XP _WIN32_WINNT=0x0501 WINVER=0x0501
    QMAKE_CFLAGS += -std=gnu99
    QMAKE_LFLAGS += -Wl,--major-subsystem-version=5,--minor-subsystem-version=1
}

# ⚠️ 重要：不要添加 -static、-static-libgcc、-static-libstdc++ 等静态链接标志！
# 这些标志会使 EXE 使用静态 MinGW 运行时，而 Qt DLL 使用动态运行时，
# 两个不同的运行时堆管理器会导致堆损坏 (HEAP_CORRUPTION)，程序启动后几秒崩溃。
# 使用 windeployqt 部署依赖的 DLL 即可（会自动包含 libgcc_s_seh-1.dll 等）。

DEFINES += QT_DEPRECATED_WARNINGS
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000

# 只保留实际需要的源文件（删除 canthread.cpp）
SOURCES += \
    main.cpp \
    mainwindow.cpp \
    terminalapp.cpp \
    gpiowdt/gpiowdtconfig.cpp \
    gpiowdt/gpiowdtmachine.cpp \
    gpiowdt/gpiowdtwindow.cpp \
    gpiowdt/xinchenprofiles.cpp \
    libucan2/LibUcan2Loader.cpp \
    seavo/seavogpiowdtbackend.cpp \
    sd64122/sd64122detector.cpp \
    sd64122/sd64122gpiowdtbackend.cpp \
    u4282/tca9554.cpp \
    u4282/u4282detector.cpp \
    u4282/u4282gpiowdtbackend.cpp

HEADERS += \
    cx/ChuangXinCan.h \
    zy/ZhiYuanCan.h \
    gpiowdt/gpiowdtbackend.h \
    gpiowdt/gpiowdtconfig.h \
    gpiowdt/gpiowdtmachine.h \
    gpiowdt/gpiowdtwindow.h \
    gpiowdt/xinchenprofiles.h \
    terminalapp.h \
    seavo/seavogpiowdtbackend.h \
    sd64122/sd64122detector.h \
    sd64122/sd64122gpiowdtbackend.h \
    u4282/tca9554.h \
    u4282/u4282detector.h \
    u4282/u4282gpiowdtbackend.h \
    libucan2/api.h \
    libucan2/LibUcan2Loader.h \
    libpathhelper.h \
    mainwindow.h

FORMS += \
    mainwindow.ui

GPIO_RUNTIME_CONFIG = $$PWD/COM_and_CAN_TEST.ini
SEAVO_GPIO_CONFIG = $$PWD/SeavoGPIO.ini
XINCHEN_GPIO_CONFIG = $$PWD/XinchenGPIO.ini
YANYU_GPIO_CONFIG = $$PWD/YanyuGPIO.ini
DISTFILES += \
    $$GPIO_RUNTIME_CONFIG \
    $$SEAVO_GPIO_CONFIG \
    $$XINCHEN_GPIO_CONFIG \
    $$YANYU_GPIO_CONFIG

win32 {
    DEFINES += _CRT_SECURE_NO_WARNINGS
    DESTDIR = $$OUT_PWD

    # logo.ico is optional because it is not tracked in this repository.
    exists($$PWD/logo.ico) {
        RC_ICONS = logo.ico
    }

    INCLUDEPATH += \
        $$PWD/gpiowdt/third_party/libsiogpio/include

    SOURCES += \
        gpiowdt/windowsgpiowdtbackend.cpp \
        gpiowdt/third_party/libsiogpio/src/libsiogpio.c \
        gpiowdt/third_party/libsiogpio/src/libsiogpio_internal.c \
        gpiowdt/third_party/libsiogpio/src/sio_common.c \
        gpiowdt/third_party/libsiogpio/src/sio_it8xxx.c \
        gpiowdt/third_party/libsiogpio/src/sio_nct6xxx.c \
        gpiowdt/third_party/libsiogpio/src/winring0.c

    HEADERS += \
        gpiowdt/windowsgpiowdtbackend.h \
        gpiowdt/third_party/libsiogpio/include/libsiogpio.h \
        gpiowdt/third_party/libsiogpio/include/libsiogpio_internal.h \
        gpiowdt/third_party/libsiogpio/include/sio_common.h \
        gpiowdt/third_party/libsiogpio/include/sio_it8xxx.h \
        gpiowdt/third_party/libsiogpio/include/sio_nct6xxx.h \
        gpiowdt/third_party/libsiogpio/include/winring0.h

    LIBS += -ladvapi32

    !contains(CONFIG, windows_xp) {
        WINDOWS_RUNTIME_FILES = \
            $$PWD/gpiowdt/third_party/winring0/WinRing0x64.sys \
            $$PWD/gpiowdt/third_party/winring0/WinRing0x86.sys \
            $$PWD/svapilib/windows/SvApiLibx64.dll \
            $$PWD/svapilib/windows/SvIoCtrl.sys \
            $$PWD/svapilib/windows/SvIoCtrlx64.sys \
            $$PWD/gpiowdt/third_party/xinchen/libIoPortx64.dll \
            $$PWD/gpiowdt/third_party/xinchen/libIoPortx86.dll \
            $$PWD/gpiowdt/third_party/xinchen/Wbhwdoct.dll \
            $$PWD/gpiowdt/third_party/xinchen/Wbhwdoct64.dll \
            $$PWD/gpiowdt/third_party/xinchen/WBHWDOCT.sys \
            $$PWD/gpiowdt/third_party/xinchen/WBHWDOCT64.sys \
            $$PWD/gpiowdt/third_party/xinchen/VC_redist.x64.exe

        for(runtimeFile, WINDOWS_RUNTIME_FILES) {
            QMAKE_POST_LINK += $$QMAKE_COPY_FILE $$shell_quote($$runtimeFile) $$shell_quote($$OUT_PWD) $$escape_expand(\\n\\t)
        }
    }
}

# libusb（同星 CAN 在 Linux 上需要）
unix:!android {
    LIBS += -lusb-1.0
}

unix:!macx {
    SOURCES += \
        gpiowdt/linuxgpiowdtbackend.cpp

    HEADERS += \
        gpiowdt/linuxgpiowdtbackend.h
}

# LIBS += -L$$PWD/cx -lControlCAN    # 保持屏蔽
# LIBS += -L$$PWD/zy -lControlCAN    # 保持屏蔽

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
