#include "tca9554.h"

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

const int kDiBits[Tca9554::kDiCount] = { 7, 6, 5, 4 };
const int kDoBits[Tca9554::kDoCount] = { 3, 2, 1, 0 };

#if defined(Q_OS_WIN)
typedef BOOL (WINAPI *TcaInitFunction)();
typedef void (WINAPI *TcaUninitFunction)();
typedef unsigned char (WINAPI *TcaSmbReadFunction)(
        unsigned char address, unsigned char offset, unsigned char *data);
typedef unsigned char (WINAPI *TcaSmbWriteFunction)(
        unsigned char address, unsigned char offset, unsigned char value);
#else
typedef bool (*TcaInitFunction)();
typedef void (*TcaUninitFunction)();
typedef unsigned char (*TcaSmbReadFunction)(
        unsigned char address, unsigned char offset);
typedef void (*TcaSmbWriteFunction)(
        unsigned char address, unsigned char offset, unsigned char value);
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
            << QStringLiteral("u4282/windows")
            << QStringLiteral("sd64122/windows")
            << QStringLiteral("seavo/windows")
            << QStringLiteral("svapilib")
            << QStringLiteral("u4282")
            << QStringLiteral("sd64122")
            << QStringLiteral("seavo");
#else
    const QStringList names = QStringList()
            << QStringLiteral("libSvApi.so");
    const QStringList subDirs = QStringList()
            << QStringLiteral("svapilib/linux")
            << QStringLiteral("u4282/linux")
            << QStringLiteral("sd64122/linux")
            << QStringLiteral("seavo/linux")
            << QStringLiteral("svapilib")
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

struct TcaVendorApi
{
    QLibrary *library = nullptr;
    TcaInitFunction initialize = nullptr;
    TcaUninitFunction uninitialize = nullptr;
    TcaSmbReadFunction smbRead = nullptr;
    TcaSmbWriteFunction smbWrite = nullptr;

    ~TcaVendorApi()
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
#else
        const char *initName = "SvApiLibInit";
        const char *uninitName = "SvApiLibUnInit";
#endif

        const bool symbolsReady =
                resolveFunction(library, initName, &initialize)
                && resolveFunction(library, uninitName, &uninitialize)
                && resolveFunction(library, "SvSmbReadByte", &smbRead)
                && resolveFunction(library, "SvSmbWriteByte", &smbWrite);
        if (!symbolsReady) {
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                            "SvApiLib 缺少初始化或 SMBus 导出函数");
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
        smbRead = nullptr;
        smbWrite = nullptr;
        if (library) {
            if (library->isLoaded()) {
                library->unload();
            }
            delete library;
            library = nullptr;
        }
    }
};

int Tca9554::diBit(int index)
{
    return (index >= 0 && index < kDiCount) ? kDiBits[index] : -1;
}

int Tca9554::doBit(int index)
{
    return (index >= 0 && index < kDoCount) ? kDoBits[index] : -1;
}

Tca9554::Tca9554(unsigned char address)
    : m_address(address)
    , m_open(false)
    , m_vendor(nullptr)
{
}

Tca9554::~Tca9554()
{
    close();
    delete m_vendor;
    m_vendor = nullptr;
}

bool Tca9554::open(QString *errorMessage)
{
    if (m_open) {
        return true;
    }

#if !defined(Q_OS_WIN)
    // The vendor library touches /dev/mem and I/O ports. Guard before loading
    // or initializing it so a non-root run cannot crash.
    if (::geteuid() != 0) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                        "需要 root 权限访问 U4282 的 SMBus，请用 sudo 运行");
        }
        return false;
    }
#endif

    if (!m_vendor) {
        m_vendor = new TcaVendorApi;
    }
    if (!m_vendor->load(errorMessage)) {
        return false;
    }

    if (!m_vendor->initialize()) {
        m_vendor->unload();
        if (errorMessage) {
#if defined(Q_OS_WIN)
            *errorMessage = QStringLiteral(
                        "初始化 SvApiLib 失败（请以管理员身份运行并确认驱动已安装）");
#else
            *errorMessage = QStringLiteral(
                        "初始化 SvApiLib 失败（请用 root/sudo 运行）");
#endif
        }
        return false;
    }

    m_open = true;
    return true;
}

void Tca9554::close()
{
    if (m_open && m_vendor && m_vendor->uninitialize) {
        m_vendor->uninitialize();
    }
    m_open = false;
    if (m_vendor) {
        m_vendor->unload();
    }
}

unsigned char Tca9554::readReg(unsigned char reg)
{
    if (!m_open || !m_vendor || !m_vendor->smbRead) {
        return 0xFF;
    }
#if defined(Q_OS_WIN)
    unsigned char data = 0xFF;
    m_vendor->smbRead(m_address, reg, &data);
    return data;
#else
    return m_vendor->smbRead(m_address, reg);
#endif
}

void Tca9554::writeReg(unsigned char reg, unsigned char value)
{
    if (!m_open || !m_vendor || !m_vendor->smbWrite) {
        return;
    }
#if defined(Q_OS_WIN)
    m_vendor->smbWrite(m_address, reg, value);
#else
    m_vendor->smbWrite(m_address, reg, value);
#endif
}

int Tca9554::readBit(unsigned char reg, int bit)
{
    if (!m_open || bit < 0 || bit > 7) {
        return -1;
    }
    return (readReg(reg) >> bit) & 0x01;
}

bool Tca9554::configureDirections(QString *errorMessage)
{
    if (!m_open) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("TCA9554 设备未打开");
        }
        return false;
    }

    // DI1..DI4 (bit7..bit4) are inputs, DO1..DO4 (bit3..bit0) are outputs.
    writeReg(RegConfig, 0xF0);
    const unsigned char actualConfig = readReg(RegConfig);
    if (actualConfig != 0xF0) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                        "未检测到 SMBus 0x40 上的 TCA9554（配置寄存器回读 0x%1）")
                    .arg(actualConfig, 2, 16, QChar('0'))
                    .toUpper();
        }
        return false;
    }
    return true;
}

bool Tca9554::writeDo(int index, int value, QString *errorMessage)
{
    const int bit = doBit(index);
    if (!m_open || bit < 0) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无效的 DO 通道或设备未打开");
        }
        return false;
    }

    unsigned char config = readReg(RegConfig);
    if (config & (1U << bit)) {
        config &= static_cast<unsigned char>(~(1U << bit));
        writeReg(RegConfig, config);
    }

    unsigned char output = readReg(RegOutput);
    if (value) {
        output |= static_cast<unsigned char>(1U << bit);
    } else {
        output &= static_cast<unsigned char>(~(1U << bit));
    }
    writeReg(RegOutput, output);
    return true;
}

int Tca9554::readDo(int index)
{
    const int bit = doBit(index);
    if (!m_open || bit < 0) {
        return -1;
    }
    return readBit(RegOutput, bit);
}

int Tca9554::readDi(int index)
{
    const int bit = diBit(index);
    if (!m_open || bit < 0) {
        return -1;
    }

    unsigned char config = readReg(RegConfig);
    if (!(config & (1U << bit))) {
        config |= static_cast<unsigned char>(1U << bit);
        writeReg(RegConfig, config);
    }
    return readBit(RegInput, bit);
}

int Tca9554::readRegister(int reg)
{
    if (!m_open || reg < 0 || reg > 0xFF) {
        return -1;
    }
    return readReg(static_cast<unsigned char>(reg));
}
