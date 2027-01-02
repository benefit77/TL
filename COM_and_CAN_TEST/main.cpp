#include "mainwindow.h"
#include "terminalapp.h"
#include "gpiowdt/gpiowdtbackend.h"
#include "gpiowdt/gpiowdtconfig.h"

#include <QApplication>
#include <QCoreApplication>
#include <QByteArray>
#include <cstdio>
#include <cstring>

namespace {

void discardTerminalQtMessages(QtMsgType,
                               const QMessageLogContext &,
                               const QString &)
{
}

} // namespace

int main(int argc, char *argv[])
{
    bool terminalMode = false;
    bool forceGui = false;
    int gpioOverride = 0; // 0=自动，1=强制显示，-1=强制隐藏
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--tui") == 0
                || std::strcmp(argv[i], "--terminal") == 0) {
            terminalMode = true;
            forceGui = false;
        }
        if (std::strcmp(argv[i], "--gui") == 0) {
            forceGui = true;
            terminalMode = false;
        }
        if (std::strcmp(argv[i], "--no-gpio") == 0) {
            gpioOverride = -1;
        }
        if (std::strcmp(argv[i], "--gpio") == 0) {
            gpioOverride = 1;
        }
        if (std::strcmp(argv[i], "--help") == 0
                || std::strcmp(argv[i], "-h") == 0) {
            std::printf(
                "COM/CAN/GPIO 测试工具\n"
                "用法:\n"
                "  %s             自动选择界面（WSL2/无显示环境进入终端）\n"
                "  %s --tui       启动终端交互模式（--terminal 同义）\n"
                "  %s --gui       强制启动图形界面\n"
                "  %s --no-gpio   强制隐藏 GPIO 与看门狗功能\n"
                "  %s --gpio      强制显示 GPIO 与看门狗功能\n"
                "  %s --help      显示帮助\n",
                argv[0], argv[0], argv[0], argv[0], argv[0], argv[0]);
            return 0;
        }
    }
    if (gpioOverride == 0 && !qgetenv("COM_CAN_TEST_NO_GPIO").isEmpty()) {
        const QString value = QString::fromLocal8Bit(
                    qgetenv("COM_CAN_TEST_NO_GPIO")).trimmed().toLower();
        if (value == QStringLiteral("1")
                || value == QStringLiteral("true")
                || value == QStringLiteral("yes")) {
            gpioOverride = -1;
        }
    }
#ifdef COM_CAN_TEST_WINDOWS_XP
    // Windows XP 变体只保证串口测试可用，隐藏依赖现代驱动的主板 GPIO 面板。
    gpioOverride = -1;
#endif

    // Server Live 等没有图形环境的 Linux 系统自动使用终端模式。
    const QByteArray qtPlatform = qgetenv("QT_QPA_PLATFORM").trimmed().toLower();
    const bool offscreenPlatform = (qtPlatform == QByteArrayLiteral("offscreen"));
#ifdef Q_OS_WIN
    const bool hasDisplay = !offscreenPlatform;
    const bool isWsl = false;
#else
    const bool hasDisplay = !offscreenPlatform
            && (!qtPlatform.isEmpty()
                || !qgetenv("DISPLAY").isEmpty()
                || !qgetenv("WAYLAND_DISPLAY").isEmpty());
    const bool isWsl = !qgetenv("WSL_DISTRO_NAME").isEmpty()
            || !qgetenv("WSL_INTEROP").isEmpty();
#endif
    const auto shouldShowGpio = [&]() {
        if (gpioOverride > 0) {
            return true;
        }
        if (gpioOverride < 0) {
            return false;
        }

        const GpioRuntimeConfig &config = gpioRuntimeConfig();
        if (config.visibilityMode == GpioVisibilityMode::Show) {
            return true;
        }
        if (config.visibilityMode == GpioVisibilityMode::Hide) {
            return false;
        }
        return isGpioWdtHardwareAvailable();
    };
    if (terminalMode || !hasDisplay || (isWsl && !forceGui)) {
        qInstallMessageHandler(discardTerminalQtMessages);
        QCoreApplication app(argc, argv);
        return runTerminalMode(shouldShowGpio());
    }

    QApplication a(argc, argv);
    MainWindow w(nullptr, shouldShowGpio());
    w.show();
    return a.exec();
}
