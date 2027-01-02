#include "sd64122gpiowdtbackend.h"

#include "../libpathhelper.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QStringList>

#if defined(Q_OS_WIN)
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

const unsigned short kPowerIoPort = 0xA06;
const int kPowerControlCount = 2;

#if defined(Q_OS_WIN)
typedef BOOL (WINAPI *SdInitFunction)();
typedef void (WINAPI *SdUninitFunction)();
typedef BOOL (WINAPI *SdIoReadFunction)(WORD port, PBYTE value);
typedef BOOL (WINAPI *SdIoWriteFunction)(WORD port, BYTE value);
#else
typedef bool (*SdInitFunction)();
typedef void (*SdUninitFunction)();
typedef unsigned char (*SdIoReadFunction)(unsigned short port);
typedef void (*SdIoWriteFunction)(unsigned short port, unsigned char value);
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
            << QStringLiteral("COM_and_CAN_TEST/svapilib/windows/SvApiLibx64.dll")
            << QStringLiteral("svapilib/windows/SvApiLibx64.dll");
#else
    const QStringList relativePaths = QStringList()
            << QStringLiteral("COM_and_CAN_TEST/svapilib/linux/libSvApi.so")
            << QStringLiteral("svapilib/linux/libSvApi.so");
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
            << QStringLiteral("svapilib/windows")
            << QStringLiteral("sd64122/windows")
            << QStringLiteral("seavo/windows")
            << QStringLiteral("svapilib")
            << QStringLiteral("sd64122")
            << QStringLiteral("seavo");
#else
    const QStringList names = QStringList()
            << QStringLiteral("libSvApi.so");
    const QStringList subDirs = QStringList()
            << QStringLiteral("svapilib/linux")
            << QStringLiteral("sd64122/linux")
            << QStringLiteral("seavo/linux")
            << QStringLiteral("svapilib")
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

struct Sd64122VendorApi
{
    QLibrary *library = nullptr;
    SdInitFunction initialize = nullptr;
    SdUninitFunction uninitialize = nullptr;
    SdIoReadFunction ioRead = nullptr;
    SdIoWriteFunction ioWrite = nullptr;

    ~Sd64122VendorApi()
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
                            "找不到 SvApiLibx64.dll（需要放在 svapilib/windows 或程序目录）");
            }
#else
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                            "找不到 libSvApi.so（需要放在 svapilib/linux 或程序目录）");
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

Sd64122GpioWdtBackend::Sd64122GpioWdtBackend()
    : m_vendor(nullptr)
    , m_ready(false)
    , m_watchdogStatus(QStringLiteral(
                       "不可用: SD64122 使用 12V 电源控制，不含看门狗"))
{
}

Sd64122GpioWdtBackend::~Sd64122GpioWdtBackend()
{
    shutdown();
}

bool Sd64122GpioWdtBackend::initialize(QString *errorMessage)
{
    shutdown();

#if !defined(Q_OS_WIN)
    if (::geteuid() != 0) {
        m_gpioStatus = QStringLiteral(
                    "不可用: 需要 root 权限访问 SD64122 的 I/O 端口，请用 sudo 运行");
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        return false;
    }
#endif

    m_vendor = new Sd64122VendorApi;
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

    unsigned char current = 0;
    if (!readPort(&current)) {
        m_vendor->uninitialize();
        m_vendor->unload();
        delete m_vendor;
        m_vendor = nullptr;
        m_gpioStatus = QStringLiteral(
                    "不可用: 无法读取 SD64122 I/O 端口 0xA06");
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        return false;
    }

    m_ready = true;
    m_gpioStatus = QStringLiteral(
                "SD64122 已连接（USB+12V / RS232+12V @ I/O 0xA06）");
    return true;
}

void Sd64122GpioWdtBackend::shutdown()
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

bool Sd64122GpioWdtBackend::isGpioReady() const
{
    return m_ready;
}

bool Sd64122GpioWdtBackend::isWatchdogReady() const
{
    return false;
}

bool Sd64122GpioWdtBackend::supportsGpio() const
{
    return false;
}

bool Sd64122GpioWdtBackend::supportsWatchdog() const
{
    return false;
}

bool Sd64122GpioWdtBackend::supportsPowerControl() const
{
    return true;
}

QString Sd64122GpioWdtBackend::gpioStatusText() const
{
    return m_gpioStatus;
}

QString Sd64122GpioWdtBackend::watchdogStatusText() const
{
    return m_watchdogStatus;
}

QString Sd64122GpioWdtBackend::panelTitle() const
{
    return QStringLiteral("SD64122 12V 电源控制");
}

bool Sd64122GpioWdtBackend::setGpioLevel(int, bool)
{
    return false;
}

int Sd64122GpioWdtBackend::getGpioLevel(int)
{
    return -1;
}

int Sd64122GpioWdtBackend::powerControlCount() const
{
    return kPowerControlCount;
}

QString Sd64122GpioWdtBackend::powerControlName(int index) const
{
    if (index == 0) {
        return QStringLiteral("USB +12V");
    }
    if (index == 1) {
        return QStringLiteral("RS232 +12V");
    }
    return QString();
}

bool Sd64122GpioWdtBackend::getPowerState(int index)
{
    if (!m_ready || index < 0 || index >= kPowerControlCount) {
        return false;
    }
    unsigned char value = 0;
    if (!readPort(&value)) {
        return false;
    }
    return ((value >> index) & 0x01) != 0;
}

bool Sd64122GpioWdtBackend::setPowerState(int index, bool on)
{
    if (!m_ready || index < 0 || index >= kPowerControlCount) {
        return false;
    }

    unsigned char value = 0;
    if (!readPort(&value)) {
        return false;
    }

    if (on) {
        value |= static_cast<unsigned char>(1U << index);
    } else {
        value &= static_cast<unsigned char>(~(1U << index));
    }
    if (!writePort(value)) {
        return false;
    }

    unsigned char verified = 0;
    if (!readPort(&verified)) {
        return false;
    }
    return ((verified >> index) & 0x01) == (on ? 1U : 0U);
}

bool Sd64122GpioWdtBackend::readPort(unsigned char *value)
{
    if (!m_vendor || !m_vendor->ioRead || !value) {
        return false;
    }
#if defined(Q_OS_WIN)
    return m_vendor->ioRead(kPowerIoPort, value) != FALSE;
#else
    *value = m_vendor->ioRead(kPowerIoPort);
    return true;
#endif
}

bool Sd64122GpioWdtBackend::writePort(unsigned char value)
{
    if (!m_vendor || !m_vendor->ioWrite) {
        return false;
    }
#if defined(Q_OS_WIN)
    return m_vendor->ioWrite(kPowerIoPort, value) != FALSE;
#else
    m_vendor->ioWrite(kPowerIoPort, value);
    return true;
#endif
}

bool Sd64122GpioWdtBackend::setWatchdogTimeout(int)
{
    return false;
}

int Sd64122GpioWdtBackend::watchdogTimeout() const
{
    return 0;
}

bool Sd64122GpioWdtBackend::startWatchdog()
{
    return false;
}

bool Sd64122GpioWdtBackend::stopWatchdog()
{
    return false;
}

bool Sd64122GpioWdtBackend::feedWatchdog()
{
    return false;
}

int Sd64122GpioWdtBackend::maxWatchdogTimeout() const
{
    return 0;
}

QStringList Sd64122GpioWdtBackend::boardProfiles() const
{
    return QStringList() << sd64122BoardProfileName();
}

int Sd64122GpioWdtBackend::defaultBoardProfile() const
{
    return 0;
}

bool Sd64122GpioWdtBackend::setBoardProfile(int profileIndex)
{
    return profileIndex == 0;
}

int Sd64122GpioWdtBackend::boardProfile() const
{
    return 0;
}

std::unique_ptr<GpioWdtBackend> createSd64122GpioWdtBackend()
{
    return std::unique_ptr<GpioWdtBackend>(new Sd64122GpioWdtBackend());
}

QString sd64122BoardProfileName()
{
    return QStringLiteral("SD64122 (USB/RS232 12V)");
}
