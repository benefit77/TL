#include "windowsgpiowdtbackend.h"

#include "../libpathhelper.h"
#include "gpiowdtconfig.h"
#include "libsiogpio.h"
#include "winring0.h"
#include "xinchenprofiles.h"
#include "seavo/seavogpiowdtbackend.h"
#include "sd64122/sd64122detector.h"
#include "sd64122/sd64122gpiowdtbackend.h"
#include "u4282/u4282detector.h"
#include "u4282/u4282gpiowdtbackend.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QLibrary>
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

const unsigned char kC641InputBits[] = { 7, 2, 4, 5 };
const unsigned char kC641OutputBits[] = { 3, 6, 0, 1 };
const int kXinchenDirectionOutput = 0;
const int kXinchenDirectionInput = 1;
const int kXinchenTimerSeconds = 0;

int windowsProfileCount()
{
    return yanyuGpioProfileCount() + xinchenGpioProfileCount();
}

QString windowsProfileName(int internalProfile)
{
    if (internalProfile >= 0 && internalProfile < yanyuGpioProfileCount()) {
        return yanyuGpioProfiles().profiles.at(internalProfile).displayName;
    }
    const int xinchenIndex = internalProfile - yanyuGpioProfileCount();
    if (xinchenIndex >= 0 && xinchenIndex < xinchenGpioProfileCount()) {
        return xinchenGpioProfiles().profiles.at(xinchenIndex).displayName;
    }
    return QString();
}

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
    const int yanyuCount = yanyuGpioProfileCount();
    const int xinchenCount = xinchenGpioProfileCount();
    const int xinchenBase = xinchenGpioBoardProfileBaseIndex();

    const int configuredProfile = gpioRuntimeConfig().forcedBoardProfile;
    if (configuredProfile >= 0) {
        if (configuredProfile < yanyuCount) {
            return configuredProfile;
        }
        if (configuredProfile >= xinchenBase
                && configuredProfile < xinchenBase + xinchenCount) {
            return yanyuCount + (configuredProfile - xinchenBase);
        }
        return -1;
    }

    const QString identity = normalizedBoardIdentity();
    const YanyuGpioProfileList &yanyu = yanyuGpioProfiles();
    for (int index = 0; index < yanyu.profiles.size(); ++index) {
        const YanyuGpioRuntimeConfig &profile = yanyu.profiles.at(index);
        QString token;
        for (const QChar character : profile.sourceName) {
            if (character.isLetterOrNumber()) {
                token.append(character.toUpper());
            } else {
                if (token.size() >= 3 && identity.contains(token)) {
                    return index;
                }
                token.clear();
            }
        }
        if (token.size() >= 3 && identity.contains(token)) {
            return index;
        }
    }

    const int xinchenProjectId = detectXinchenProjectId(identity);
    if (xinchenProjectId >= 0) {
        const XinchenGpioProfileList &xinchen = xinchenGpioProfiles();
        for (int index = 0; index < xinchen.profiles.size(); ++index) {
            if (xinchen.profiles.at(index).projectId == xinchenProjectId) {
                return yanyuCount + index;
            }
        }
        if (xinchenProjectId < xinchen.profiles.size()) {
            return yanyuCount + xinchenProjectId;
        }
    }

    const XinchenGpioProfileList &xinchen = xinchenGpioProfiles();
    for (int index = 0; index < xinchen.profiles.size(); ++index) {
        const QString nameToken = xinchen.profiles.at(index).nameToken;
        if (!nameToken.isEmpty() && identity.contains(nameToken)) {
            return yanyuCount + index;
        }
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

int xinchenGpioIndex(int pinIndex)
{
    /*
     * gpiowdt alternates DI/DO. 芯辰 JGPIO numbers alternate IN/OUT as
     * PIN4/PIN6/PIN8/PIN10 and PIN3/PIN5/PIN7/PIN9.
     */
    return (pinIndex & 1) == 0 ? pinIndex + 1 : pinIndex - 1;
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

using XinchenInitFunction = int (*)(void **, int, unsigned char);
using XinchenDeinitFunction = int (*)(void **);
using XinchenDirectionFunction = int (*)(void **, int, int);
using XinchenSetLevelFunction = int (*)(void **, int, unsigned char);
using XinchenGetLevelFunction = int (*)(void **, int, unsigned char *);
using XinchenOpenWatchdogFunction = int (*)(void **, unsigned char *);
using XinchenModifyWatchdogFunction = int (*)(void **, int, unsigned char);
using XinchenWatchdogKeepAliveFunction = int (*)(void **);
using XinchenCloseWatchdogFunction = int (*)(void **);

QString findXinchenLibrary()
{
#ifdef _WIN64
    const QString libraryName = QStringLiteral("libIoPortx64.dll");
#else
    const QString libraryName = QStringLiteral("libIoPortx86.dll");
#endif

    QString path = findLibFile(libraryName, QStringLiteral("xinchen/windows"));
    if (path.isEmpty()) {
        path = findLibFile(libraryName, QStringLiteral("xinchen"));
    }
    if (path.isEmpty()) {
        path = findLibFile(libraryName);
    }
    if (!path.isEmpty()) {
        return path;
    }

    const QStringList relativeCandidates = QStringList()
            << QStringLiteral("COM_and_CAN_TEST/gpiowdt/third_party/xinchen/")
               + libraryName
            << QStringLiteral("gpiowdt/third_party/xinchen/") + libraryName;
    const QStringList roots = QStringList()
            << QCoreApplication::applicationDirPath()
            << QDir::currentPath();
    for (const QString &root : roots) {
        QDir current(root);
        for (int depth = 0; depth < 6; ++depth) {
            for (const QString &relative : relativeCandidates) {
                const QString candidate = current.filePath(relative);
                if (QFileInfo::exists(candidate)) {
                    return QFileInfo(candidate).absoluteFilePath();
                }
            }
            if (!current.cdUp()) {
                break;
            }
        }
    }
    return QString();
}

} // namespace

struct XinchenRuntime
{
    QLibrary library;
    void *handle;
    XinchenInitFunction init;
    XinchenDeinitFunction deinit;
    XinchenDirectionFunction setDirection;
    XinchenSetLevelFunction setLevel;
    XinchenGetLevelFunction getLevel;
    XinchenOpenWatchdogFunction openWatchdog;
    XinchenModifyWatchdogFunction modifyWatchdog;
    XinchenWatchdogKeepAliveFunction keepAlive;
    XinchenCloseWatchdogFunction closeWatchdog;

    XinchenRuntime()
        : handle(nullptr)
        , init(nullptr)
        , deinit(nullptr)
        , setDirection(nullptr)
        , setLevel(nullptr)
        , getLevel(nullptr)
        , openWatchdog(nullptr)
        , modifyWatchdog(nullptr)
        , keepAlive(nullptr)
        , closeWatchdog(nullptr)
    {
    }
};

WindowsGpioWdtBackend::WindowsGpioWdtBackend()
    : activeProfile(0)
    , winRing0Ready(false)
    , libSioReady(false)
    , watchdogStarted(false)
    , currentTimeout(60)
    , xinchen(new XinchenRuntime)
{
}

WindowsGpioWdtBackend::~WindowsGpioWdtBackend()
{
    shutdown();
}

bool WindowsGpioWdtBackend::initialize(QString *errorMessage)
{
    closeDevices();
    if (isXinchenProfile()) {
        return initializeXinchen(errorMessage);
    }
    return initializeWinRing0(errorMessage);
}

bool WindowsGpioWdtBackend::initializeWinRing0(QString *errorMessage)
{
    const YanyuGpioProfileList &yanyuProfiles = yanyuGpioProfiles();
    if (activeProfile < 0 || activeProfile >= yanyuProfiles.profiles.size()
            || !yanyuProfiles.profiles.at(activeProfile).configured) {
        gpioStatus = QStringLiteral("不可用: %1")
                .arg(activeProfile >= 0
                     && activeProfile < yanyuProfiles.profiles.size()
                     ? yanyuProfiles.profiles.at(activeProfile).errorMessage
                     : QStringLiteral("研域主板配置索引无效"));
        watchdogStatus = gpioStatus;
        if (errorMessage) {
            *errorMessage = gpioStatus;
        }
        return false;
    }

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
                .arg(windowsProfileName(activeProfile),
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

bool WindowsGpioWdtBackend::initializeXinchen(QString *errorMessage)
{
    closeXinchen();
    xinchen.reset(new XinchenRuntime());

    const QString libraryPath = findXinchenLibrary();
    if (libraryPath.isEmpty()) {
        gpioStatus = QStringLiteral(
                    "芯辰 SDK 加载失败：找不到 libIoPort DLL");
        watchdogStatus = gpioStatus;
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                        "找不到芯辰 libIoPortx64.dll/libIoPortx86.dll，"
                        "请将 xinchen/windows 目录保持完整");
        }
        closeXinchen();
        return false;
    }

    xinchen->library.setFileName(libraryPath);
    if (!xinchen->library.load()) {
        gpioStatus = QStringLiteral("芯辰 SDK 加载失败：%1")
                .arg(xinchen->library.errorString());
        watchdogStatus = gpioStatus;
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法加载 %1: %2")
                    .arg(xinchen->library.fileName(), xinchen->library.errorString());
        }
        closeXinchen();
        return false;
    }

    xinchen->init = reinterpret_cast<XinchenInitFunction>(
                xinchen->library.resolve("libIoPortInit"));
    xinchen->deinit = reinterpret_cast<XinchenDeinitFunction>(
                xinchen->library.resolve("libIoPortDeinit"));
    xinchen->setDirection = reinterpret_cast<XinchenDirectionFunction>(
                xinchen->library.resolve("SetGpioPinDerection"));
    xinchen->setLevel = reinterpret_cast<XinchenSetLevelFunction>(
                xinchen->library.resolve("SetGpioPinLevel"));
    xinchen->getLevel = reinterpret_cast<XinchenGetLevelFunction>(
                xinchen->library.resolve("GetGpioPinLevel"));
    xinchen->openWatchdog = reinterpret_cast<XinchenOpenWatchdogFunction>(
                xinchen->library.resolve("OpenWatchdogTimer"));
    xinchen->modifyWatchdog = reinterpret_cast<XinchenModifyWatchdogFunction>(
                xinchen->library.resolve("ModWatchdogTimer"));
    xinchen->keepAlive = reinterpret_cast<XinchenWatchdogKeepAliveFunction>(
                xinchen->library.resolve("WatchdogTimerKeepAlive"));
    xinchen->closeWatchdog = reinterpret_cast<XinchenCloseWatchdogFunction>(
                xinchen->library.resolve("CloseWatchdogTimer"));

    if (!xinchen->init || !xinchen->deinit || !xinchen->setDirection
            || !xinchen->setLevel || !xinchen->getLevel
            || !xinchen->openWatchdog || !xinchen->modifyWatchdog
            || !xinchen->keepAlive || !xinchen->closeWatchdog) {
        gpioStatus = QStringLiteral("芯辰 SDK 接口不完整，请检查 DLL 版本");
        watchdogStatus = gpioStatus;
        if (errorMessage) {
            *errorMessage = gpioStatus;
        }
        closeXinchen();
        return false;
    }

    const int xinchenIndex = activeProfile - yanyuGpioProfileCount();
    const XinchenGpioProfileList &xinchenProfiles = xinchenGpioProfiles();
    if (xinchenIndex < 0 || xinchenIndex >= xinchenProfiles.profiles.size()) {
        gpioStatus = QStringLiteral("不可用: 芯辰配置索引无效");
        watchdogStatus = gpioStatus;
        if (errorMessage) {
            *errorMessage = gpioStatus;
        }
        closeXinchen();
        return false;
    }
    const XinchenGpioRuntimeConfig &profile =
            xinchenProfiles.profiles.at(xinchenIndex);
    if (!profile.configured) {
        gpioStatus = QStringLiteral("不可用: %1").arg(profile.errorMessage);
        watchdogStatus = gpioStatus;
        if (errorMessage) {
            *errorMessage = gpioStatus;
        }
        closeXinchen();
        return false;
    }

    const int projectId = profile.projectId;
    const int initResult = xinchen->init(&xinchen->handle, projectId, 0);
    if (initResult != 0 || xinchen->handle == nullptr) {
        gpioStatus = QStringLiteral(
                    "芯辰初始化失败（%1，ID=%2，返回码=%3）")
                .arg(windowsProfileName(activeProfile))
                .arg(projectId)
                .arg(initResult);
        watchdogStatus = gpioStatus;
        if (errorMessage) {
            *errorMessage = QStringLiteral("%1，错误码 %2")
                    .arg(gpioStatus).arg(initResult);
        }
        closeXinchen();
        return false;
    }

    for (int pinIndex = 0; pinIndex < kMaxGpio; ++pinIndex) {
        const int direction = (pinIndex & 1) == 0
                ? kXinchenDirectionInput
                : kXinchenDirectionOutput;
        const int result = xinchen->setDirection(
                    &xinchen->handle, xinchenGpioIndex(pinIndex), direction);
        if (result != 0) {
            gpioStatus = QStringLiteral(
                        "芯辰 GPIO%1 方向配置失败，返回码=%2")
                    .arg(xinchenGpioIndex(pinIndex) + 3)
                    .arg(result);
            watchdogStatus = gpioStatus;
            if (errorMessage) {
                *errorMessage = QStringLiteral("JGPIO %1 方向配置错误码 %2")
                        .arg(xinchenGpioIndex(pinIndex) + 3).arg(result);
            }
            closeXinchen();
            return false;
        }
    }

    gpioStatus = QStringLiteral("GPIO 已连接（%1 / 芯辰 SDK）")
            .arg(windowsProfileName(activeProfile));
    watchdogStatus = QStringLiteral("看门狗可用（芯辰 SDK）");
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
    if (isXinchenProfile()) {
        return xinchen && xinchen->handle != nullptr
                && xinchen->library.isLoaded();
    }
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

QString WindowsGpioWdtBackend::panelTitle() const
{
    return isXinchenProfile()
            ? QStringLiteral("芯辰 GPIO 与看门狗")
            : QStringLiteral("GPIO 与看门狗");
}

QString WindowsGpioWdtBackend::gpioPinDisplayName(int pinIndex) const
{
    if (isXinchenProfile() && pinIndex >= 0 && pinIndex < kMaxGpio) {
        return QStringLiteral("JGPIO%1")
                .arg(xinchenGpioIndex(pinIndex) + 3);
    }
    return QStringLiteral("GPIO%1").arg(pinIndex + 1);
}

bool WindowsGpioWdtBackend::setGpioLevel(int pinIndex, bool high)
{
    if (!isGpioReady() || pinIndex < 0 || pinIndex >= kMaxGpio) {
        return false;
    }
    if ((pinIndex & 1) == 0) {
        return false;
    }

    if (isXinchenProfile()) {
        return setXinchenGpioLevel(pinIndex, high);
    }
    if (isC641Profile()) {
        return setC641GpioLevel(pinIndex, high);
    }

    const YanyuGpioProfileList &yanyuProfiles = yanyuGpioProfiles();
    if (activeProfile < 0 || activeProfile >= yanyuProfiles.profiles.size()
            || !yanyuProfiles.profiles.at(activeProfile).configured) {
        return false;
    }
    const unsigned char physicalPin = static_cast<unsigned char>(
                yanyuProfiles.profiles.at(activeProfile).pins[pinIndex]);
    libsiogpio_GPIO_SetOutput(physicalPin, high ? 1 : 0);
    return true;
}

int WindowsGpioWdtBackend::getGpioLevel(int pinIndex)
{
    if (!isGpioReady() || pinIndex < 0 || pinIndex >= kMaxGpio) {
        return -1;
    }

    if (isXinchenProfile()) {
        return getXinchenGpioLevel(pinIndex);
    }
    if (isC641Profile()) {
        return getC641GpioLevel(pinIndex);
    }

    const YanyuGpioProfileList &yanyuProfiles = yanyuGpioProfiles();
    if (activeProfile < 0 || activeProfile >= yanyuProfiles.profiles.size()
            || !yanyuProfiles.profiles.at(activeProfile).configured) {
        return -1;
    }
    const unsigned char physicalPin = static_cast<unsigned char>(
                yanyuProfiles.profiles.at(activeProfile).pins[pinIndex]);
    return libsiogpio_GPIO_GetInput(physicalPin) ? 1 : 0;
}

bool WindowsGpioWdtBackend::setWatchdogTimeout(int seconds)
{
    if (!isWatchdogReady() || seconds <= 0 || seconds > maxWatchdogTimeout()) {
        return false;
    }

    const int previousTimeout = currentTimeout;
    currentTimeout = seconds;
    if (isXinchenProfile()) {
        if (watchdogStarted) {
            const int result = xinchen->modifyWatchdog(
                        &xinchen->handle,
                        kXinchenTimerSeconds,
                        static_cast<unsigned char>(seconds));
            if (result != 0) {
                currentTimeout = previousTimeout;
                watchdogStatus = QStringLiteral("芯辰看门狗超时修改失败，错误码 %1")
                        .arg(result);
                return false;
            }
        }
    } else if (isC641Profile() && watchdogStarted) {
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

    if (isXinchenProfile()) {
        if (!startXinchenWatchdog()) {
            return false;
        }
    } else if (isC641Profile()) {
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

    if (isXinchenProfile()) {
        if (!stopXinchenWatchdog()) {
            return false;
        }
    } else if (isC641Profile()) {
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

    if (isXinchenProfile()) {
        if (!feedXinchenWatchdog()) {
            return false;
        }
    } else if (isC641Profile()) {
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
    for (int i = 0; i < windowsProfileCount(); ++i) {
        result << windowsProfileName(i);
    }
    return result;
}

int WindowsGpioWdtBackend::defaultBoardProfile() const
{
    const int profile = detectedBoardProfile();
    return profile >= 0 && profile < windowsProfileCount() ? profile : 0;
}

bool WindowsGpioWdtBackend::setBoardProfile(int profileIndex)
{
    if (profileIndex < 0 || profileIndex >= windowsProfileCount()) {
        return false;
    }

    if (profileIndex == activeProfile) {
        return true;
    }
    shutdown();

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
            && activeProfile < yanyuGpioProfileCount()
            && yanyuGpioProfiles().profiles.at(activeProfile).c641;
}

bool WindowsGpioWdtBackend::isXinchenProfile() const
{
    return activeProfile >= yanyuGpioProfileCount()
            && activeProfile < windowsProfileCount();
}

bool WindowsGpioWdtBackend::setXinchenGpioLevel(int pinIndex, bool high)
{
    if (!xinchen || !xinchen->setLevel) {
        return false;
    }
    return xinchen->setLevel(
                &xinchen->handle,
                xinchenGpioIndex(pinIndex),
                high ? 1 : 0) == 0;
}

int WindowsGpioWdtBackend::getXinchenGpioLevel(int pinIndex)
{
    if (!xinchen || !xinchen->getLevel) {
        return -1;
    }

    unsigned char value = 0;
    if (xinchen->getLevel(
                &xinchen->handle,
                xinchenGpioIndex(pinIndex),
                &value) != 0) {
        return -1;
    }
    return value ? 1 : 0;
}

bool WindowsGpioWdtBackend::startXinchenWatchdog()
{
    if (!xinchen || !xinchen->openWatchdog || !xinchen->modifyWatchdog
            || !xinchen->closeWatchdog) {
        return false;
    }

    unsigned char counter = static_cast<unsigned char>(currentTimeout);
    int result = xinchen->openWatchdog(&xinchen->handle, &counter);
    if (result != 0) {
        watchdogStatus = QStringLiteral("芯辰看门狗启动失败，错误码 %1").arg(result);
        return false;
    }
    if (counter > 0) {
        currentTimeout = counter;
    }

    result = xinchen->modifyWatchdog(
                &xinchen->handle,
                kXinchenTimerSeconds,
                static_cast<unsigned char>(currentTimeout));
    if (result != 0) {
        xinchen->closeWatchdog(&xinchen->handle);
        watchdogStatus = QStringLiteral("芯辰看门狗模式设置失败，错误码 %1").arg(result);
        return false;
    }
    return true;
}

bool WindowsGpioWdtBackend::stopXinchenWatchdog()
{
    if (!xinchen || !xinchen->closeWatchdog) {
        return isWatchdogReady();
    }

    const int result = xinchen->closeWatchdog(&xinchen->handle);
    if (result != 0) {
        watchdogStatus = QStringLiteral("芯辰看门狗停止失败，错误码 %1").arg(result);
        return false;
    }
    return true;
}

bool WindowsGpioWdtBackend::feedXinchenWatchdog()
{
    if (!xinchen || !xinchen->keepAlive) {
        return false;
    }

    const int result = xinchen->keepAlive(&xinchen->handle);
    if (result != 0) {
        watchdogStatus = QStringLiteral("芯辰看门狗喂狗失败，错误码 %1").arg(result);
        return false;
    }
    return true;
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
    closeXinchen();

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

void WindowsGpioWdtBackend::closeXinchen()
{
    if (!xinchen) {
        return;
    }
    if (xinchen->handle && xinchen->deinit) {
        xinchen->deinit(&xinchen->handle);
        xinchen->handle = nullptr;
    }
    if (xinchen->library.isLoaded()) {
        xinchen->library.unload();
    }
    xinchen.reset();
}

std::unique_ptr<GpioWdtBackend> createGpioWdtBackend()
{
    return createGpioWdtBackendForProfile(defaultGpioBoardProfileIndex());
}

QStringList availableGpioBoardProfiles()
{
    QStringList result;
    result << yanyuGpioBoardProfileNames();
    result << u4282GpioBoardProfileName();
    result << sd64122BoardProfileName();
    result << xinchenGpioBoardProfileNames();
    result << seavoGpioBoardProfileNames();
    return result;
}

int defaultGpioBoardProfileIndex()
{
    if (isU4282GpioMachine()) {
        return u4282BoardProfileIndex();
    }
    if (isSd64122Machine()) {
        return sd64122BoardProfileIndex();
    }
    if (isSeavoGpioSelected()) {
        return seavoSelectedBoardProfileIndex();
    }

    const int profile = detectedBoardProfile();
    const int yanyuCount = yanyuGpioProfileCount();
    if (profile >= yanyuCount && profile < windowsProfileCount()) {
        return xinchenGpioBoardProfileBaseIndex()
                + (profile - yanyuCount);
    }
    return profile >= 0 && profile < yanyuCount ? profile : 0;
}

std::unique_ptr<GpioWdtBackend> createGpioWdtBackendForProfile(int profileIndex)
{
    if (profileIndex == u4282BoardProfileIndex()) {
        return createU4282GpioWdtBackend();
    }
    if (profileIndex == sd64122BoardProfileIndex()) {
        return createSd64122GpioWdtBackend();
    }
    const int seavoBase = seavoBoardProfileBaseIndex();
    if (profileIndex >= seavoBase
            && profileIndex < seavoBase + seavoBoardProfileCount()) {
        return createSeavoGpioWdtBackendForProfile(profileIndex - seavoBase);
    }

    int internalProfile = -1;
    const int yanyuCount = yanyuGpioProfileCount();
    const int xinchenBase = xinchenGpioBoardProfileBaseIndex();
    if (profileIndex >= 0 && profileIndex < yanyuCount) {
        internalProfile = profileIndex;
    } else if (profileIndex >= xinchenBase
               && profileIndex < xinchenBase + xinchenGpioProfileCount()) {
        internalProfile = yanyuCount + (profileIndex - xinchenBase);
    }
    if (internalProfile < 0) {
        return std::unique_ptr<GpioWdtBackend>();
    }

    WindowsGpioWdtBackend *backend = new WindowsGpioWdtBackend();
    if (!backend->setBoardProfile(internalProfile)) {
        delete backend;
        return std::unique_ptr<GpioWdtBackend>();
    }
    return std::unique_ptr<GpioWdtBackend>(backend);
}

bool isGpioWdtHardwareAvailable()
{
    if (isU4282GpioMachine() || isSd64122Machine()
            || isSeavoGpioSelected()) {
        return true;
    }
    // Windows 版按主板型号白名单决定是否显示 GPIO 功能。未识别的主板
    // 默认隐藏，避免无关主板或没有对应 GPIO 接口的机器加载 WinRing0。
    const int profile = detectedBoardProfile();
    return profile >= 0 && profile < windowsProfileCount();
}
