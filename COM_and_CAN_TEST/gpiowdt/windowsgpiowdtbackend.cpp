#include "windowsgpiowdtbackend.h"

#include "gpiowdtconfig.h"
#include "libsiogpio.h"
#include "winring0.h"
#include "sd64122/sd64122detector.h"
#include "sd64122/sd64122gpiowdtbackend.h"
#include "u4282/u4282detector.h"
#include "u4282/u4282gpiowdtbackend.h"

#include <QByteArray>
#include <QStringList>
#include <windows.h>
#include <vector>

namespace {

const int kMaxGpio = 8;
const int kGpioIndexPort = 0xA00;
const int kGpioDataPort = 0xA02;
const unsigned char kC641GpioSelect = 0x03;
const int kSioIndexPort = 0x2E;
const int kSioDataPort = 0x2F;

struct BoardProfile
{
    const char *name;
    unsigned char gpioPins[kMaxGpio];
    bool customC641;
};

/*
 * Pin arrays are copied from the per-board arrays in gpio.zip so that
 * gpiowdt's existing 0..7 pin indices keep the same meaning on Windows.
 */
const BoardProfile kBoardProfiles[] = {
    { "(C19,C43,C58,C81)", { 10, 36, 23, 37, 80, 51, 81, 52 }, false },
    { "C110 v1.2",         { 52, 56, 55, 51, 47, 53, 50, 74 }, false },
    { "C365",              { 10, 36, 23, 37, 80, 86, 81, 87 }, false },
    { "TL670",             { 82, 36, 23, 37, 80, 86, 81, 87 }, false },
    { "C641 (GPIO1)",      {  7,  3,  2,  6,  4,  0,  5,  1 }, true  }
};

const int kBoardProfileCount = int(sizeof(kBoardProfiles) / sizeof(kBoardProfiles[0]));

const unsigned char kC641InputBits[] = { 7, 2, 4, 5 };
const unsigned char kC641OutputBits[] = { 3, 6, 0, 1 };

QString readBiosValue(const wchar_t *valueName)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"HARDWARE\\DESCRIPTION\\System\\BIOS",
                      0,
                      KEY_READ,
                      &key) != ERROR_SUCCESS) {
        return QString();
    }

    DWORD type = 0;
    DWORD size = 0;
    const LONG queryResult = RegQueryValueExW(
                key, valueName, nullptr, &type, nullptr, &size);
    if (queryResult != ERROR_SUCCESS
            || (type != REG_SZ && type != REG_EXPAND_SZ)
            || size == 0) {
        RegCloseKey(key);
        return QString();
    }

    std::vector<wchar_t> buffer(
                (size + sizeof(wchar_t) - 1) / sizeof(wchar_t) + 1,
                L'\0');
    DWORD readSize = size;
    const LONG readResult = RegQueryValueExW(
                key,
                valueName,
                nullptr,
                &type,
                reinterpret_cast<LPBYTE>(buffer.data()),
                &readSize);
    RegCloseKey(key);
    if (readResult != ERROR_SUCCESS) {
        return QString();
    }

    int length = static_cast<int>(readSize / sizeof(wchar_t));
    while (length > 0 && buffer[static_cast<size_t>(length - 1)] == L'\0') {
        --length;
    }
    return QString::fromWCharArray(buffer.data(), length).trimmed();
}

QString normalizedBoardIdentity()
{
    const QStringList values = QStringList()
            << readBiosValue(L"BaseBoardProduct")
            << readBiosValue(L"BaseBoardVersion")
            << readBiosValue(L"SystemProductName")
            << readBiosValue(L"SystemSKU");

    QString normalized;
    for (const QString &value : values) {
        for (const QChar character : value) {
            if (character.isLetterOrNumber()) {
                normalized.append(character.toUpper());
            }
        }
        normalized.append(QLatin1Char('|'));
    }
    return normalized;
}

int detectedBoardProfile()
{
    const int configuredProfile = gpioRuntimeConfig().forcedBoardProfile;
    if (configuredProfile >= 0) {
        return configuredProfile;
    }

    const QString identity = normalizedBoardIdentity();
    if (identity.contains(QStringLiteral("C19"))
            || identity.contains(QStringLiteral("C43"))
            || identity.contains(QStringLiteral("C58"))
            || identity.contains(QStringLiteral("C81"))) {
        return 0;
    }
    if (identity.contains(QStringLiteral("C110"))) {
        return 1;
    }
    if (identity.contains(QStringLiteral("C365"))) {
        return 2;
    }
    if (identity.contains(QStringLiteral("TL670"))) {
        return 3;
    }
    if (identity.contains(QStringLiteral("C641"))) {
        return 4;
    }
    return -1;
}

unsigned char c641InputBit(int pinIndex)
{
    return kC641InputBits[pinIndex / 2];
}

unsigned char c641OutputBit(int pinIndex)
{
    return kC641OutputBits[pinIndex / 2];
}

unsigned char sioRead(unsigned char reg)
{
    winring0_WriteToIoPortByte(kSioIndexPort, reg);
    return winring0_ReadFromIOPortByte(kSioDataPort);
}

void sioWrite(unsigned char reg, unsigned char value)
{
    winring0_WriteToIoPortByte(kSioIndexPort, reg);
    winring0_WriteToIoPortByte(kSioDataPort, value);
}

} // namespace

WindowsGpioWdtBackend::WindowsGpioWdtBackend()
    : activeProfile(0)
    , winRing0Ready(false)
    , libSioReady(false)
    , watchdogStarted(false)
    , currentTimeout(60)
{
}

WindowsGpioWdtBackend::~WindowsGpioWdtBackend()
{
    shutdown();
}

bool WindowsGpioWdtBackend::initialize(QString *errorMessage)
{
    closeDevices();

    if (!winring0_Init()) {
        gpioStatus = QStringLiteral("WinRing0 初始化失败");
        watchdogStatus = gpioStatus;
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                        "无法初始化 WinRing0。请以管理员身份运行，并确认 "
                        "WinRing0x64.sys/WinRing0x86.sys 与程序位于同一目录。");
        }
        return false;
    }
    winRing0Ready = true;

    if (!isC641Profile()) {
        if (!libsiogpio_Init()) {
            winring0_Deinit();
            winRing0Ready = false;
            gpioStatus = QStringLiteral("未检测到受支持的 IT8xxx/NCT6xxx Super I/O");
            watchdogStatus = gpioStatus;
            if (errorMessage) {
                *errorMessage = gpioStatus;
            }
            return false;
        }
        libSioReady = true;
        gpioStatus = QStringLiteral("GPIO 已连接（%1 / %2）")
                .arg(QString::fromLatin1(kBoardProfiles[activeProfile].name),
                     QStringLiteral("WinRing0"));
        watchdogStatus = QStringLiteral("看门狗可用（libsiogpio）");
    } else {
        gpioStatus = QStringLiteral("GPIO 已连接（C641 GPIO1 / WinRing0）");
        /*
         * The C641 Linux driver uses the common ITE-compatible register
         * layout because the vendor supplied only GPIO documentation. Keep
         * this warning visible until it has been verified on real hardware.
         */
        watchdogStatus = QStringLiteral("看门狗可用（C641 兼容寄存器，需实机确认）");
    }

    return true;
}

void WindowsGpioWdtBackend::shutdown()
{
    if (watchdogStarted) {
        stopWatchdog();
    }
    closeDevices();
}

bool WindowsGpioWdtBackend::isGpioReady() const
{
    return winRing0Ready && (isC641Profile() || libSioReady);
}

bool WindowsGpioWdtBackend::isWatchdogReady() const
{
    return isGpioReady();
}

QString WindowsGpioWdtBackend::gpioStatusText() const
{
    return gpioStatus;
}

QString WindowsGpioWdtBackend::watchdogStatusText() const
{
    return watchdogStatus;
}

bool WindowsGpioWdtBackend::setGpioLevel(int pinIndex, bool high)
{
    if (!isGpioReady() || pinIndex < 0 || pinIndex >= kMaxGpio) {
        return false;
    }
    if ((pinIndex & 1) == 0) {
        return false;
    }

    if (isC641Profile()) {
        return setC641GpioLevel(pinIndex, high);
    }

    const unsigned char physicalPin = kBoardProfiles[activeProfile].gpioPins[pinIndex];
    libsiogpio_GPIO_SetOutput(physicalPin, high ? 1 : 0);
    return true;
}

int WindowsGpioWdtBackend::getGpioLevel(int pinIndex)
{
    if (!isGpioReady() || pinIndex < 0 || pinIndex >= kMaxGpio) {
        return -1;
    }

    if (isC641Profile()) {
        return getC641GpioLevel(pinIndex);
    }

    const unsigned char physicalPin = kBoardProfiles[activeProfile].gpioPins[pinIndex];
    return libsiogpio_GPIO_GetInput(physicalPin) ? 1 : 0;
}

bool WindowsGpioWdtBackend::setWatchdogTimeout(int seconds)
{
    if (!isWatchdogReady() || seconds <= 0 || seconds > maxWatchdogTimeout()) {
        return false;
    }

    currentTimeout = seconds;
    if (isC641Profile() && watchdogStarted) {
        setC641Watchdog(currentTimeout, true);
    } else if (!isC641Profile()) {
        libsiogpio_Watchdog_SetTimeout(static_cast<uint8_t>(seconds));
    }
    watchdogStatus = watchdogStarted
            ? QStringLiteral("运行中，超时 %1 秒").arg(seconds)
            : QStringLiteral("超时已设为 %1 秒（尚未启动）").arg(seconds);
    return true;
}

int WindowsGpioWdtBackend::watchdogTimeout() const
{
    return currentTimeout;
}

bool WindowsGpioWdtBackend::startWatchdog()
{
    if (!isWatchdogReady()) {
        return false;
    }

    if (isC641Profile()) {
        setC641Watchdog(currentTimeout, true);
    } else {
        libsiogpio_Watchdog_SetTimeout(static_cast<uint8_t>(currentTimeout));
        libsiogpio_Watchdog_StartTimer();
    }
    watchdogStarted = true;
    watchdogStatus = QStringLiteral("运行中，超时 %1 秒").arg(currentTimeout);
    return true;
}

bool WindowsGpioWdtBackend::stopWatchdog()
{
    if (!isWatchdogReady()) {
        return false;
    }

    if (isC641Profile()) {
        setC641Watchdog(currentTimeout, false);
    } else {
        libsiogpio_Watchdog_StopTimer();
    }
    watchdogStarted = false;
    watchdogStatus = QStringLiteral("已停止");
    return true;
}

bool WindowsGpioWdtBackend::feedWatchdog()
{
    if (!isWatchdogReady() || !watchdogStarted) {
        return false;
    }

    if (isC641Profile()) {
        setC641Watchdog(currentTimeout, true);
    } else {
        libsiogpio_Watchdog_RefreshTimer();
    }
    watchdogStatus = QStringLiteral("已喂狗，超时 %1 秒").arg(currentTimeout);
    return true;
}

int WindowsGpioWdtBackend::maxWatchdogTimeout() const
{
    return 255;
}

QStringList WindowsGpioWdtBackend::boardProfiles() const
{
    QStringList result;
    for (int i = 0; i < kBoardProfileCount; ++i) {
        result << QString::fromLatin1(kBoardProfiles[i].name);
    }
    return result;
}

int WindowsGpioWdtBackend::defaultBoardProfile() const
{
    const int profile = detectedBoardProfile();
    return profile >= 0 && profile < kBoardProfileCount ? profile : 0;
}

bool WindowsGpioWdtBackend::setBoardProfile(int profileIndex)
{
    if (profileIndex < 0 || profileIndex >= kBoardProfileCount) {
        return false;
    }

    const bool wasReady = winRing0Ready;
    if (profileIndex == activeProfile) {
        return true;
    }
    if (wasReady) {
        shutdown();
    }

    activeProfile = profileIndex;
    return true;
}

int WindowsGpioWdtBackend::boardProfile() const
{
    return activeProfile;
}

bool WindowsGpioWdtBackend::isC641Profile() const
{
    return activeProfile >= 0
            && activeProfile < kBoardProfileCount
            && kBoardProfiles[activeProfile].customC641;
}

bool WindowsGpioWdtBackend::setC641GpioLevel(int pinIndex, bool high)
{
    if ((pinIndex & 1) == 0) {
        return false;
    }

    winring0_WriteToIoPortByte(kGpioIndexPort, kC641GpioSelect);
    unsigned char value = winring0_ReadFromIOPortByte(kGpioDataPort);
    const unsigned char bit = c641OutputBit(pinIndex);
    value = high ? (value | (1U << bit)) : (value & ~(1U << bit));
    winring0_WriteToIoPortByte(kGpioIndexPort, kC641GpioSelect);
    winring0_WriteToIoPortByte(kGpioDataPort, value);
    return true;
}

int WindowsGpioWdtBackend::getC641GpioLevel(int pinIndex)
{
    winring0_WriteToIoPortByte(kGpioIndexPort, kC641GpioSelect);
    const unsigned char value = winring0_ReadFromIOPortByte(kGpioDataPort);
    const unsigned char bit = (pinIndex & 1) == 0
            ? c641InputBit(pinIndex)
            : c641OutputBit(pinIndex);
    return (value >> bit) & 1U;
}

void WindowsGpioWdtBackend::setC641Watchdog(int seconds, bool enabled)
{
    seconds = qBound(1, seconds, 255);

    winring0_WriteToIoPortByte(kSioIndexPort, 0x87);
    winring0_WriteToIoPortByte(kSioIndexPort, 0x87);

    /* Select LDN 7, matching gpio.zip/C641/Linux-WDT-GPIO/sio_gpio.c. */
    sioWrite(0x07, 0x07);

    unsigned char value = sioRead(0x72);
    sioWrite(0x72, value & ~(1U << 5));
    sioWrite(0x73, static_cast<unsigned char>(seconds));

    value = sioRead(0x71);
    value = enabled ? (value | 1U) : (value & ~1U);
    sioWrite(0x71, value);

    winring0_WriteToIoPortByte(kSioIndexPort, 0xAA);
}

void WindowsGpioWdtBackend::closeDevices()
{
    if (libSioReady) {
        libsiogpio_Deinit();
        libSioReady = false;
        winRing0Ready = false;
    } else if (winRing0Ready) {
        winring0_Deinit();
        winRing0Ready = false;
    }
    watchdogStarted = false;
}

std::unique_ptr<GpioWdtBackend> createGpioWdtBackend()
{
    return createGpioWdtBackendForProfile(defaultGpioBoardProfileIndex());
}

QStringList availableGpioBoardProfiles()
{
    QStringList result;
    for (int i = 0; i < kBoardProfileCount; ++i) {
        result << QString::fromLatin1(kBoardProfiles[i].name);
    }
    result << u4282GpioBoardProfileName();
    result << sd64122BoardProfileName();
    return result;
}

int defaultGpioBoardProfileIndex()
{
    if (isU4282GpioMachine()) {
        return kBoardProfileCount;
    }
    if (isSd64122Machine()) {
        return kBoardProfileCount + 1;
    }

    const int profile = detectedBoardProfile();
    return profile >= 0 && profile < kBoardProfileCount ? profile : 0;
}

std::unique_ptr<GpioWdtBackend> createGpioWdtBackendForProfile(int profileIndex)
{
    if (profileIndex == kBoardProfileCount) {
        return createU4282GpioWdtBackend();
    }
    if (profileIndex == kBoardProfileCount + 1) {
        return createSd64122GpioWdtBackend();
    }
    if (profileIndex < 0 || profileIndex >= kBoardProfileCount) {
        return std::unique_ptr<GpioWdtBackend>();
    }

    WindowsGpioWdtBackend *backend = new WindowsGpioWdtBackend();
    if (!backend->setBoardProfile(profileIndex)) {
        delete backend;
        return std::unique_ptr<GpioWdtBackend>();
    }
    return std::unique_ptr<GpioWdtBackend>(backend);
}

bool isGpioWdtHardwareAvailable()
{
    if (isU4282GpioMachine() || isSd64122Machine()) {
        return true;
    }
    // Windows 版按主板型号白名单决定是否显示 GPIO 功能。未识别的主板
    // 默认隐藏，避免无关主板或没有对应 GPIO 接口的机器加载 WinRing0。
    const int profile = detectedBoardProfile();
    return profile >= 0 && profile < kBoardProfileCount;
}
