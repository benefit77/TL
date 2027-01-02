#include "seavogpiowdtbackend.h"

#include "../libpathhelper.h"
#include "../gpiowdt/gpiowdtmachine.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QList>
#include <QLibrary>
#include <QStringList>

#if defined(Q_OS_WIN)
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

#if defined(Q_OS_WIN)
typedef BOOL (WINAPI *SeavoInitFunction)();
typedef void (WINAPI *SeavoUninitFunction)();
typedef BOOL (WINAPI *SeavoIoReadFunction)(WORD port, PBYTE value);
typedef BOOL (WINAPI *SeavoIoWriteFunction)(WORD port, BYTE value);
#else
typedef bool (*SeavoInitFunction)();
typedef void (*SeavoUninitFunction)();
typedef unsigned char (*SeavoIoReadFunction)(unsigned short port);
typedef void (*SeavoIoWriteFunction)(unsigned short port, unsigned char value);
#endif

template<typename Function>
bool resolveFunction(QLibrary *library, const char *name, Function *target)
{
    *target = reinterpret_cast<Function>(library->resolve(name));
    return *target != nullptr;
}

QStringList vendorLibraryFallbacks()
{
    QStringList candidates;
#if defined(Q_OS_WIN)
    const QStringList relativePaths = QStringList()
            << QStringLiteral("COM_and_CAN_TEST/u4282/windows/SvApiLibx64.dll")
            << QStringLiteral("U4282/TCA9554_GPIO_GUI/win32/SvApiLibx64.dll");
#else
    const QStringList relativePaths = QStringList()
            << QStringLiteral("U4282/TCA_GPIO_RW/TCA_GPIO_RW/libSvApi.so");
#endif

    const QStringList roots = QStringList()
            << QCoreApplication::applicationDirPath()
            << QDir::currentPath();
    for (const QString &root : roots) {
        QDir current(root);
        for (int depth = 0; depth < 6; ++depth) {
            for (const QString &relativePath : relativePaths) {
                candidates.append(current.filePath(relativePath));
            }
            if (!current.cdUp()) {
                break;
            }
        }
    }
    return candidates;
}

QString findVendorLibrary()
{
#if defined(Q_OS_WIN)
    const QStringList names = QStringList()
            << QStringLiteral("SvApiLibx64.dll")
            << QStringLiteral("SvApiLib.dll");
    const QStringList subDirs = QStringList()
            << QStringLiteral("u4282/windows")
            << QStringLiteral("sd64122/windows")
            << QStringLiteral("seavo/windows")
            << QStringLiteral("svapilib/windows")
            << QStringLiteral("u4282")
            << QStringLiteral("sd64122")
            << QStringLiteral("seavo");
#else
    const QStringList names = QStringList()
            << QStringLiteral("libSvApi.so");
    const QStringList subDirs = QStringList()
            << QStringLiteral("u4282/linux")
            << QStringLiteral("sd64122/linux")
            << QStringLiteral("seavo/linux")
            << QStringLiteral("svapilib/linux")
            << QStringLiteral("u4282")
            << QStringLiteral("sd64122")
            << QStringLiteral("seavo");
#endif

    for (const QString &name : names) {
        for (const QString &subDir : subDirs) {
            const QString path = findLibFile(name, subDir);
            if (!path.isEmpty()) {
                return path;
            }
        }
        const QString rootPath = findLibFile(name);
        if (!rootPath.isEmpty()) {
            return rootPath;
        }
    }

    for (const QString &candidate : vendorLibraryFallbacks()) {
        if (QFileInfo::exists(candidate)) {
            return QFileInfo(candidate).absoluteFilePath();
        }
    }
    return QString();
}

} // namespace

struct SeavoVendorApi
{
    QLibrary *library = nullptr;
    SeavoInitFunction initialize = nullptr;
    SeavoUninitFunction uninitialize = nullptr;
    SeavoIoReadFunction ioRead = nullptr;
    SeavoIoWriteFunction ioWrite = nullptr;

    ~SeavoVendorApi()
    {
        unload();
    }

    bool load(QString *errorMessage)
    {
        if (library) {
            return true;
        }

        const QString path = findVendorLibrary();
        if (path.isEmpty()) {
#if defined(Q_OS_WIN)
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                            "找不到 SvApiLibx64.dll（需要放在 seavo/windows、"
                            "u4282/windows 或程序目录）");
            }
#else
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                            "找不到 libSvApi.so（需要放在 seavo/linux、"
                            "u4282/linux 或程序目录）");
            }
#endif
            return false;
        }

        library = new QLibrary(path);
        if (!library->load()) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("加载 %1 失败: %2")
                        .arg(path, library->errorString());
            }
            unload();
            return false;
        }

#if defined(Q_OS_WIN)
        const char *initName = "SvApiLibInitialize";
        const char *uninitName = "SvApiLibUnInitialize";
        const char *readName = "SvReadIoPortByteEx";
        const char *writeName = "SvWriteIoPortByteEx";
#else
        const char *initName = "SvApiLibInit";
        const char *uninitName = "SvApiLibUnInit";
        const char *readName = "SvIoRead8";
        const char *writeName = "SvIoWrite8";
#endif

        const bool symbolsReady =
                resolveFunction(library, initName, &initialize)
                && resolveFunction(library, uninitName, &uninitialize)
                && resolveFunction(library, readName, &ioRead)
                && resolveFunction(library, writeName, &ioWrite);
        if (!symbolsReady) {
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                            "SvApiLib 缺少初始化或 I/O 端口导出函数");
            }
            unload();
            return false;
        }
        return true;
    }

    void unload()
    {
        initialize = nullptr;
        uninitialize = nullptr;
        ioRead = nullptr;
        ioWrite = nullptr;
        if (library) {
            if (library->isLoaded()) {
                library->unload();
            }
            delete library;
            library = nullptr;
        }
    }
};

SeavoGpioWdtBackend::SeavoGpioWdtBackend()
    : m_vendor(nullptr)
    , m_activeProfile(0)
    , m_ready(false)
    , m_watchdogStatus(QStringLiteral(
                       "不可用: 信步 I/O GPIO 模式不提供看门狗控制"))
{
}

SeavoGpioWdtBackend::~SeavoGpioWdtBackend()
{
    shutdown();
}

bool SeavoGpioWdtBackend::initialize(QString *errorMessage)
{
    shutdown();
    const SeavoGpioProfileList &profiles = seavoGpioProfiles();
    if (m_activeProfile < 0 || m_activeProfile >= profiles.profiles.size()) {
        m_gpioStatus = QStringLiteral("不可用: %1")
                .arg(profiles.errorMessage.isEmpty()
                     ? QStringLiteral("没有可用的 [SeavoGPIO] 规则")
                     : profiles.errorMessage);
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        return false;
    }

    m_config = profiles.profiles.at(m_activeProfile);
    if (!m_config.configured) {
        m_gpioStatus = QStringLiteral("不可用: %1")
                .arg(m_config.errorMessage);
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        return false;
    }

#if !defined(Q_OS_WIN)
    if (::geteuid() != 0) {
        m_gpioStatus = QStringLiteral(
                    "不可用: 需要 root 权限访问信步 I/O 端口，请用 sudo 运行");
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        return false;
    }
#endif

    m_vendor = new SeavoVendorApi;
    QString error;
    if (!m_vendor->load(&error)) {
        m_gpioStatus = QStringLiteral("不可用: %1").arg(error);
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        delete m_vendor;
        m_vendor = nullptr;
        return false;
    }

    if (!m_vendor->initialize()) {
        m_vendor->unload();
        delete m_vendor;
        m_vendor = nullptr;
#if defined(Q_OS_WIN)
        m_gpioStatus = QStringLiteral(
                    "不可用: 初始化 SvApiLib 失败（请以管理员身份运行并确认驱动已安装）");
#else
        m_gpioStatus = QStringLiteral(
                    "不可用: 初始化 SvApiLib 失败（请用 root/sudo 运行）");
#endif
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        return false;
    }

    QList<quint16> checkedPorts;
    for (int index = 0; index < 4; ++index) {
        const SeavoGpioChannelConfig *channels[2] = {
            &m_config.outputs[index],
            &m_config.inputs[index]
        };
        for (const SeavoGpioChannelConfig *channel : channels) {
            if (checkedPorts.contains(channel->port)) {
                continue;
            }
            unsigned char value = 0;
            if (!readPort(channel->port, &value)) {
                m_vendor->uninitialize();
                m_vendor->unload();
                delete m_vendor;
                m_vendor = nullptr;
                m_gpioStatus = QStringLiteral(
                            "不可用: 无法读取信步 I/O 端口 0x%1")
                        .arg(channel->port, 3, 16, QChar('0'))
                        .toUpper();
                if (errorMessage) {
                    *errorMessage = m_gpioStatus;
                }
                return false;
            }
            checkedPorts.append(channel->port);
        }
    }

    m_ready = true;
    m_gpioStatus = QStringLiteral("%1 已连接").arg(m_config.displayName);
    return true;
}

void SeavoGpioWdtBackend::shutdown()
{
    m_ready = false;
    if (m_vendor) {
        if (m_vendor->initialize) {
            m_vendor->uninitialize();
        }
        m_vendor->unload();
        delete m_vendor;
        m_vendor = nullptr;
    }
}

bool SeavoGpioWdtBackend::isGpioReady() const
{
    return m_ready;
}

bool SeavoGpioWdtBackend::isWatchdogReady() const
{
    return false;
}

bool SeavoGpioWdtBackend::supportsGpio() const
{
    return true;
}

bool SeavoGpioWdtBackend::supportsWatchdog() const
{
    return false;
}

QString SeavoGpioWdtBackend::gpioStatusText() const
{
    return m_gpioStatus;
}

QString SeavoGpioWdtBackend::watchdogStatusText() const
{
    return m_watchdogStatus;
}

QString SeavoGpioWdtBackend::formatChannel(
        const SeavoGpioChannelConfig &channel)
{
    const QString port = QString::number(channel.port, 16)
            .toUpper()
            .rightJustified(3, QLatin1Char('0'));
    return QStringLiteral("0x%1:%2")
            .arg(port)
            .arg(channel.bit);
}

QString SeavoGpioWdtBackend::gpioPinDisplayName(int pinIndex) const
{
    if (pinIndex < 0 || pinIndex >= 8) {
        return QStringLiteral("--");
    }
    const SeavoGpioChannelConfig &channel = (pinIndex & 1) == 0
            ? m_config.inputs[pinIndex / 2]
            : m_config.outputs[(pinIndex - 1) / 2];
    return channel.isValid()
            ? formatChannel(channel)
            : QStringLiteral("未配置");
}

QString SeavoGpioWdtBackend::panelTitle() const
{
    return m_config.displayName.isEmpty()
            ? QStringLiteral("信步 I/O GPIO（自定义）")
            : m_config.displayName;
}

bool SeavoGpioWdtBackend::readPort(quint16 port, unsigned char *value)
{
    if (!m_vendor || !m_vendor->ioRead || !value) {
        return false;
    }
#if defined(Q_OS_WIN)
    return m_vendor->ioRead(port, value) != FALSE;
#else
    *value = m_vendor->ioRead(port);
    return true;
#endif
}

bool SeavoGpioWdtBackend::writePort(quint16 port, unsigned char value)
{
    if (!m_vendor || !m_vendor->ioWrite) {
        return false;
    }
#if defined(Q_OS_WIN)
    return m_vendor->ioWrite(port, value) != FALSE;
#else
    m_vendor->ioWrite(port, value);
    return true;
#endif
}

bool SeavoGpioWdtBackend::writeBit(
        const SeavoGpioChannelConfig &channel, bool high)
{
    unsigned char value = 0;
    if (!readPort(channel.port, &value)) {
        return false;
    }
    if (high) {
        value |= static_cast<unsigned char>(1U << channel.bit);
    } else {
        value &= static_cast<unsigned char>(~(1U << channel.bit));
    }
    if (!writePort(channel.port, value)) {
        return false;
    }

    unsigned char verified = 0;
    if (!readPort(channel.port, &verified)) {
        return false;
    }
    return ((verified >> channel.bit) & 0x01U) == (high ? 1U : 0U);
}

int SeavoGpioWdtBackend::readBit(const SeavoGpioChannelConfig &channel)
{
    unsigned char value = 0;
    if (!readPort(channel.port, &value)) {
        return -1;
    }
    return (value >> channel.bit) & 0x01;
}

bool SeavoGpioWdtBackend::setGpioLevel(int pinIndex, bool high)
{
    if (!isGpioReady() || pinIndex < 0 || pinIndex >= 8
            || (pinIndex & 1) == 0) {
        return false;
    }
    return writeBit(m_config.outputs[(pinIndex - 1) / 2], high);
}

int SeavoGpioWdtBackend::getGpioLevel(int pinIndex)
{
    if (!isGpioReady() || pinIndex < 0 || pinIndex >= 8) {
        return -1;
    }
    if ((pinIndex & 1) == 0) {
        return readBit(m_config.inputs[pinIndex / 2]);
    }
    return readBit(m_config.outputs[(pinIndex - 1) / 2]);
}

bool SeavoGpioWdtBackend::setWatchdogTimeout(int)
{
    return false;
}

int SeavoGpioWdtBackend::watchdogTimeout() const
{
    return 0;
}

bool SeavoGpioWdtBackend::startWatchdog()
{
    return false;
}

bool SeavoGpioWdtBackend::stopWatchdog()
{
    return false;
}

bool SeavoGpioWdtBackend::feedWatchdog()
{
    return false;
}

int SeavoGpioWdtBackend::maxWatchdogTimeout() const
{
    return 0;
}

QStringList SeavoGpioWdtBackend::boardProfiles() const
{
    return seavoGpioBoardProfileNames();
}

int SeavoGpioWdtBackend::defaultBoardProfile() const
{
    return qBound(0, seavoSelectedBoardProfileIndex()
                  - seavoBoardProfileBaseIndex(),
                  qMax(0, seavoBoardProfileCount() - 1));
}

bool SeavoGpioWdtBackend::setBoardProfile(int profileIndex)
{
    if (profileIndex < 0 || profileIndex >= seavoBoardProfileCount()) {
        return false;
    }
    if (profileIndex != m_activeProfile) {
        shutdown();
        m_activeProfile = profileIndex;
    }
    return true;
}

int SeavoGpioWdtBackend::boardProfile() const
{
    return m_activeProfile;
}

std::unique_ptr<GpioWdtBackend> createSeavoGpioWdtBackend()
{
    return std::unique_ptr<GpioWdtBackend>(new SeavoGpioWdtBackend());
}

std::unique_ptr<GpioWdtBackend> createSeavoGpioWdtBackendForProfile(int profileIndex)
{
    SeavoGpioWdtBackend *backend = new SeavoGpioWdtBackend();
    if (!backend->setBoardProfile(profileIndex)) {
        delete backend;
        return std::unique_ptr<GpioWdtBackend>();
    }
    return std::unique_ptr<GpioWdtBackend>(backend);
}

QString seavoCustomGpioBoardProfileName()
{
    const QStringList names = seavoGpioBoardProfileNames();
    return names.isEmpty()
            ? QStringLiteral("[信步] 自定义 I/O GPIO")
            : names.first();
}

bool isSeavoGpioSelected()
{
    if (seavoBoardProfileCount() <= 0) {
        return false;
    }
    const int configured = gpioRuntimeConfig().forcedBoardProfile;
    const int base = seavoBoardProfileBaseIndex();
    const int count = seavoBoardProfileCount();
    if (configured >= 0) {
        return configured >= base && configured < base + count;
    }

    const QString identity = normalizedGpioMachineIdentity();
    return identity.contains(QStringLiteral("SV1A19024"))
            || identity.contains(QStringLiteral("SV3B64126"))
            || identity.contains(QStringLiteral("VR104J6412"));
}
