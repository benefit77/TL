#include "linuxgpiowdtbackend.h"

#include "gpiowdtconfig.h"
#include "u4282/u4282detector.h"
#include "u4282/u4282gpiowdtbackend.h"
#include "sd64122/sd64122detector.h"
#include "sd64122/sd64122gpiowdtbackend.h"
#include "seavo/seavogpiowdtbackend.h"
#include "gpiowdtmachine.h"
#include "xinchenprofiles.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSysInfo>
#include <QThread>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/watchdog.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {

const int kMaxGpio = 8;
const char kHzxGpioDevice[] = "/dev/hzx_gpio";
const char kXinchenGpioDevice[] = "/dev/xc_gpio";
const char kWdtDevice[] = "/dev/hzx_wdt";
const char kStandardWdtDevice[] = "/dev/watchdog";

const unsigned char kGpioCommandLow = 0;
const unsigned char kGpioCommandHigh = 1;
const unsigned char kGpioCommandGet = 2;

QString errnoText()
{
    return QString::fromLocal8Bit(strerror(errno));
}

QString findLinuxGpioModulePath()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates;
    candidates << appDir + QStringLiteral("/sio_gpio.ko")
               << appDir + QStringLiteral("/../lib/sio_gpio.ko");

    QFile moduleFile(QStringLiteral("/lib/modules/%1/extra/sio_gpio.ko")
                     .arg(QSysInfo::kernelVersion()));
    candidates << moduleFile.fileName();
    candidates << QStringLiteral("/lib/modules/%1/kernel/drivers/gpio/sio_gpio.ko")
                  .arg(QSysInfo::kernelVersion());

    for (const QString &candidate : candidates) {
        if (QFileInfo::exists(candidate)) {
            return QFileInfo(candidate).absoluteFilePath();
        }
    }
    return QString();
}

bool xinchenLinuxBoardDetected()
{
    const int forced = gpioRuntimeConfig().forcedBoardProfile;
    if (forced >= xinchenGpioBoardProfileBaseIndex()
            && forced < xinchenGpioBoardProfileBaseIndex()
               + xinchenGpioProfileCount()) {
        return true;
    }
    return detectXinchenProjectId(
                normalizedGpioMachineIdentity().toUpper()) >= 0;
}

int defaultLinuxGpioProfile()
{
    if (QFileInfo::exists(QString::fromLatin1(kHzxGpioDevice))) {
        return 0;
    }
    if (QFileInfo::exists(QString::fromLatin1(kXinchenGpioDevice))
            || xinchenLinuxBoardDetected()) {
        return 1;
    }
    return 0;
}

int xinchenLinuxGpioIndex(int pinIndex)
{
    return (pinIndex & 1) == 0 ? pinIndex + 1 : pinIndex - 1;
}

} // namespace

LinuxGpioWdtBackend::LinuxGpioWdtBackend()
    : gpioFd(-1)
    , watchdogFd(-1)
    , activeProfile(defaultLinuxGpioProfile())
    , moduleLoadedByUs(false)
    , watchdogStarted(false)
    , currentTimeout(60)
{
}

LinuxGpioWdtBackend::~LinuxGpioWdtBackend()
{
    shutdown();
}

bool LinuxGpioWdtBackend::initialize(QString *errorMessage)
{
    shutdown();

    QString moduleError;
    bool gpioOpened = openGpioDevice();
    const QString gpioPath = QString::fromLatin1(gpioDevicePath());
    const bool gpioNodeExists = QFileInfo::exists(gpioPath);

    if (!gpioOpened && !gpioNodeExists && !isModuleLoaded()) {
        if (loadDriverModule(&moduleError)) {
            for (int attempt = 0; attempt < 20 && !openGpioDevice(); ++attempt) {
                QThread::msleep(100);
            }
        }
    } else if (!gpioOpened && isModuleLoaded()) {
        for (int attempt = 0; attempt < 20 && !openGpioDevice(); ++attempt) {
            QThread::msleep(100);
        }
    }

    if (!isGpioReady()) {
        const QString error = moduleError.isEmpty()
                ? QStringLiteral("无法打开 %1（需要 root 权限或正确的设备规则）")
                      .arg(gpioPath)
                : moduleError;
        gpioStatus = QStringLiteral("不可用: %1").arg(error);
    }

    const bool customWdtExists = !isXinchenProfile()
            && QFileInfo::exists(QString::fromLatin1(kWdtDevice));
    const bool standardWdtExists = !isXinchenProfile()
            && QFileInfo::exists(QString::fromLatin1(kStandardWdtDevice));
    if (isXinchenProfile()) {
        watchdogStatus = QStringLiteral("不可用: 芯辰 Linux 驱动未提供看门狗接口");
    } else if (customWdtExists || standardWdtExists) {
        watchdogStatus = customWdtExists
                ? QStringLiteral("可用: %1（启动时打开）").arg(QString::fromLatin1(kWdtDevice))
                : QStringLiteral("可用: %1（启动时打开）").arg(QString::fromLatin1(kStandardWdtDevice));
    } else {
        watchdogStatus = QStringLiteral("不可用: 找不到 /dev/hzx_wdt 或 /dev/watchdog");
    }

    if (errorMessage && !isGpioReady() && !isWatchdogReady()) {
        *errorMessage = gpioStatus;
    }
    return isGpioReady() || isWatchdogReady();
}

void LinuxGpioWdtBackend::shutdown()
{
    if (watchdogStarted) {
        stopWatchdog();
    }
    closeWatchdogDevice();
    closeGpioDevice();
    unloadDriverModuleIfLoadedByUs();
}

bool LinuxGpioWdtBackend::isGpioReady() const
{
    return gpioFd >= 0;
}

bool LinuxGpioWdtBackend::isWatchdogReady() const
{
    return !isXinchenProfile()
            && (QFileInfo::exists(QString::fromLatin1(kWdtDevice))
                || QFileInfo::exists(QString::fromLatin1(kStandardWdtDevice)));
}

bool LinuxGpioWdtBackend::supportsWatchdog() const
{
    return !isXinchenProfile();
}

QString LinuxGpioWdtBackend::gpioStatusText() const
{
    return gpioStatus;
}

QString LinuxGpioWdtBackend::watchdogStatusText() const
{
    return watchdogStatus;
}

QString LinuxGpioWdtBackend::panelTitle() const
{
    return isXinchenProfile()
            ? QStringLiteral("芯辰 JGPIO（无看门狗）")
            : QStringLiteral("GPIO 与看门狗");
}

QString LinuxGpioWdtBackend::gpioPinDisplayName(int pinIndex) const
{
    if (isXinchenProfile()) {
        return QStringLiteral("JGPIO%1")
                .arg(xinchenLinuxGpioIndex(pinIndex) + 3);
    }
    return QStringLiteral("GPIO%1").arg(pinIndex + 1);
}

bool LinuxGpioWdtBackend::openGpioDevice()
{
    if (gpioFd >= 0) {
        return true;
    }

    const char *devicePath = gpioDevicePath();
    gpioFd = open(devicePath, O_RDWR);
    if (gpioFd < 0) {
        return false;
    }

    gpioStatus = QStringLiteral("%1 已连接").arg(QString::fromLatin1(devicePath));
    return true;
}

bool LinuxGpioWdtBackend::openWatchdogDevice()
{
    if (isXinchenProfile()) {
        watchdogStatus = QStringLiteral("不可用: 芯辰 Linux 驱动未提供看门狗接口");
        return false;
    }
    if (watchdogFd >= 0) {
        return true;
    }

    const char *device = QFileInfo::exists(QString::fromLatin1(kWdtDevice))
            ? kWdtDevice
            : kStandardWdtDevice;
    watchdogFd = open(device, O_RDWR);
    if (watchdogFd < 0) {
        watchdogStatus = QStringLiteral("无法打开 %1: %2")
                .arg(QString::fromLatin1(device), errnoText());
        return false;
    }

    watchdogStatus = QStringLiteral("%1 已打开").arg(QString::fromLatin1(device));
    return true;
}

void LinuxGpioWdtBackend::closeGpioDevice()
{
    if (gpioFd >= 0) {
        ::close(gpioFd);
        gpioFd = -1;
    }
}

void LinuxGpioWdtBackend::closeWatchdogDevice()
{
    if (watchdogFd < 0) {
        return;
    }

    const ssize_t ignored = write(watchdogFd, "V", 1);
    Q_UNUSED(ignored);
    ::close(watchdogFd);
    watchdogFd = -1;
}

bool LinuxGpioWdtBackend::isXinchenProfile() const
{
    return activeProfile == 1;
}

const char *LinuxGpioWdtBackend::gpioDevicePath() const
{
    return isXinchenProfile() ? kXinchenGpioDevice : kHzxGpioDevice;
}

unsigned long LinuxGpioWdtBackend::gpioIoctl(unsigned long direction,
                                            int command) const
{
    const unsigned char type = isXinchenProfile() ? 'X' : 'H';
    return _IOC(direction, type, command, sizeof(int));
}

bool LinuxGpioWdtBackend::setGpioLevel(int pinIndex, bool high)
{
    if (gpioFd < 0 || pinIndex < 0 || pinIndex >= kMaxGpio) {
        return false;
    }

    int argument = isXinchenProfile()
            ? xinchenLinuxGpioIndex(pinIndex)
            : pinIndex;
    const unsigned long request = gpioIoctl(
                _IOC_WRITE | _IOC_READ,
                high ? kGpioCommandHigh : kGpioCommandLow);
    return ioctl(gpioFd, request, &argument) == 0;
}

int LinuxGpioWdtBackend::getGpioLevel(int pinIndex)
{
    if (gpioFd < 0 || pinIndex < 0 || pinIndex >= kMaxGpio) {
        return -1;
    }

    int argument = isXinchenProfile()
            ? xinchenLinuxGpioIndex(pinIndex)
            : pinIndex;
    if (ioctl(gpioFd, gpioIoctl(_IOC_READ, kGpioCommandGet), &argument) < 0) {
        return -1;
    }
    return argument & 0xFF;
}

bool LinuxGpioWdtBackend::setWatchdogTimeout(int seconds)
{
    if (!isWatchdogReady() || seconds <= 0 || seconds > maxWatchdogTimeout()) {
        return false;
    }

    /*
     * Opening a Linux watchdog usually starts it. Store the requested timeout
     * here and apply it only when startWatchdog() is explicitly called.
     */
    if (watchdogStarted && watchdogFd >= 0) {
        int appliedTimeout = seconds;
        if (ioctl(watchdogFd, WDIOC_SETTIMEOUT, &appliedTimeout) < 0) {
            watchdogStatus = QStringLiteral("设置超时失败: %1").arg(errnoText());
            return false;
        }
        seconds = appliedTimeout > 0 ? appliedTimeout : seconds;
    }
    currentTimeout = seconds;
    watchdogStatus = watchdogStarted
            ? QStringLiteral("运行中，超时 %1 秒").arg(seconds)
            : QStringLiteral("将在启动时使用 %1 秒超时").arg(seconds);
    return true;
}

int LinuxGpioWdtBackend::watchdogTimeout() const
{
    return currentTimeout;
}

bool LinuxGpioWdtBackend::startWatchdog()
{
    if (!openWatchdogDevice()) {
        return false;
    }

    int timeout = currentTimeout;
    if (ioctl(watchdogFd, WDIOC_SETTIMEOUT, &timeout) < 0) {
        watchdogStatus = QStringLiteral("设置超时失败: %1").arg(errnoText());
        closeWatchdogDevice();
        return false;
    }
    currentTimeout = timeout > 0 ? timeout : currentTimeout;

    int options = WDIOS_ENABLECARD;
    if (ioctl(watchdogFd, WDIOC_SETOPTIONS, &options) < 0) {
        watchdogStatus = QStringLiteral("启动失败: %1").arg(errnoText());
        int disable = WDIOS_DISABLECARD;
        ioctl(watchdogFd, WDIOC_SETOPTIONS, &disable);
        closeWatchdogDevice();
        return false;
    }

    int dummy = 0;
    ioctl(watchdogFd, WDIOC_KEEPALIVE, &dummy);
    watchdogStarted = true;
    watchdogStatus = QStringLiteral("运行中，超时 %1 秒").arg(currentTimeout);
    return true;
}

bool LinuxGpioWdtBackend::stopWatchdog()
{
    if (watchdogFd < 0) {
        watchdogStarted = false;
        return isWatchdogReady();
    }

    int options = WDIOS_DISABLECARD;
    const bool ok = ioctl(watchdogFd, WDIOC_SETOPTIONS, &options) == 0;
    if (ok) {
        watchdogStarted = false;
        watchdogStatus = QStringLiteral("已停止");
        closeWatchdogDevice();
    } else {
        watchdogStatus = QStringLiteral("停止失败，可能已被 nowayout 锁定");
    }
    return ok;
}

bool LinuxGpioWdtBackend::feedWatchdog()
{
    if (watchdogFd < 0) {
        return false;
    }

    int dummy = 0;
    if (ioctl(watchdogFd, WDIOC_KEEPALIVE, &dummy) < 0) {
        watchdogStatus = QStringLiteral("喂狗失败: %1").arg(errnoText());
        return false;
    }
    watchdogStatus = QStringLiteral("已喂狗，超时 %1 秒").arg(currentTimeout);
    return true;
}

int LinuxGpioWdtBackend::maxWatchdogTimeout() const
{
    return 600;
}

QStringList LinuxGpioWdtBackend::boardProfiles() const
{
    return QStringList()
            << QStringLiteral("[gpio.zip] /dev/hzx_gpio")
            << QStringLiteral("[芯辰] /dev/xc_gpio（无看门狗）");
}

int LinuxGpioWdtBackend::defaultBoardProfile() const
{
    return defaultLinuxGpioProfile();
}

bool LinuxGpioWdtBackend::setBoardProfile(int profileIndex)
{
    if (profileIndex < 0 || profileIndex > 1) {
        return false;
    }
    if (profileIndex != activeProfile) {
        shutdown();
        activeProfile = profileIndex;
    }
    return true;
}

int LinuxGpioWdtBackend::boardProfile() const
{
    return activeProfile;
}

bool LinuxGpioWdtBackend::loadDriverModule(QString *errorMessage)
{
    const QString modulePath = findModulePath();
    if (modulePath.isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("找不到 sio_gpio.ko");
        }
        return false;
    }

    QProcess insmod;
    insmod.start(QStringLiteral("insmod"), QStringList() << modulePath);
    if (!insmod.waitForFinished(3000)
            || insmod.exitStatus() != QProcess::NormalExit
            || insmod.exitCode() != 0) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("insmod 失败: %1")
                    .arg(QString::fromLocal8Bit(insmod.readAllStandardError()).trimmed());
        }
        return false;
    }

    moduleLoadedByUs = true;
    return true;
}

void LinuxGpioWdtBackend::unloadDriverModuleIfLoadedByUs()
{
    if (!moduleLoadedByUs) {
        return;
    }

    QProcess rmmod;
    rmmod.start(QStringLiteral("rmmod"), QStringList() << QStringLiteral("sio_gpio"));
    rmmod.waitForFinished(3000);
    moduleLoadedByUs = false;
}

QString LinuxGpioWdtBackend::findModulePath() const
{
    return findLinuxGpioModulePath();
}

bool LinuxGpioWdtBackend::isModuleLoaded() const
{
    QFile file(QStringLiteral("/proc/modules"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        if (line.split(' ').value(0) == QByteArrayLiteral("sio_gpio")) {
            return true;
        }
    }
    return false;
}

std::unique_ptr<GpioWdtBackend> createGpioWdtBackend()
{
    return createGpioWdtBackendForProfile(defaultGpioBoardProfileIndex());
}

QStringList availableGpioBoardProfiles()
{
    if (isU4282GpioMachine()) {
        return QStringList() << u4282GpioBoardProfileName();
    }
    if (isSd64122Machine()) {
        return QStringList() << sd64122BoardProfileName();
    }
    if (isSeavoGpioSelected()) {
        const QStringList names = seavoGpioBoardProfileNames();
        return names.isEmpty()
                ? QStringList() << seavoCustomGpioBoardProfileName()
                : names;
    }
    return QStringList()
            << (defaultLinuxGpioProfile() == 1
                ? QStringLiteral("[芯辰] /dev/xc_gpio（无看门狗）")
                : QStringLiteral("[gpio.zip] /dev/hzx_gpio"));
}

int defaultGpioBoardProfileIndex()
{
    if (isSeavoGpioSelected() && seavoBoardProfileCount() > 0) {
        return qBound(0, seavoSelectedBoardProfileIndex()
                      - seavoBoardProfileBaseIndex(),
                      seavoBoardProfileCount() - 1);
    }
    return 0;
}

std::unique_ptr<GpioWdtBackend> createGpioWdtBackendForProfile(int profileIndex)
{
    if (isSeavoGpioSelected()) {
        if (profileIndex < 0 || profileIndex >= seavoBoardProfileCount()) {
            return std::unique_ptr<GpioWdtBackend>();
        }
        return createSeavoGpioWdtBackendForProfile(profileIndex);
    }
    if (profileIndex != 0) {
        return std::unique_ptr<GpioWdtBackend>();
    }
    if (isU4282GpioMachine()) {
        return createU4282GpioWdtBackend();
    }
    if (isSd64122Machine()) {
        return createSd64122GpioWdtBackend();
    }
    LinuxGpioWdtBackend *backend = new LinuxGpioWdtBackend();
    backend->setBoardProfile(defaultLinuxGpioProfile());
    return std::unique_ptr<GpioWdtBackend>(backend);
}

bool isGpioWdtHardwareAvailable()
{
    return isU4282GpioMachine()
            || isSd64122Machine()
            || isSeavoGpioSelected()
            || QFileInfo::exists(QString::fromLatin1(kHzxGpioDevice))
            || QFileInfo::exists(QString::fromLatin1(kXinchenGpioDevice))
            || xinchenLinuxBoardDetected()
            || !findLinuxGpioModulePath().isEmpty();
}
