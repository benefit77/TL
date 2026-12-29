#include "u4282detector.h"

#include "gpiowdt/gpiowdtconfig.h"

#include <QFile>
#include <QString>
#include <QStringList>

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vector>
#endif

namespace {

QString normalizedIdentityText(const QString &value)
{
    QString result;
    for (const QChar character : value) {
        if (character.isLetterOrNumber()) {
            result.append(character.toUpper());
        }
    }
    return result;
}

#ifdef Q_OS_WIN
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

QString machineIdentity()
{
    const wchar_t *names[] = {
        L"BaseBoardProduct",
        L"BaseBoardVersion",
        L"SystemProductName",
        L"SystemVersion",
        L"SystemSKU",
        L"SystemFamily"
    };

    QStringList values;
    for (const wchar_t *name : names) {
        values.append(readBiosValue(name));
    }
    return values.join(QLatin1Char('|'));
}
#else
QString machineIdentity()
{
    const char *files[] = {
        "board_name",
        "board_version",
        "board_vendor",
        "product_name",
        "product_family",
        "product_sku",
        "product_version",
        "bios_version",
        "sys_vendor"
    };

    QStringList values;
    for (const char *name : files) {
        QFile file(QStringLiteral("/sys/class/dmi/id/")
                   + QString::fromLatin1(name));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }
        values.append(QString::fromUtf8(file.readAll()).trimmed());
    }
    return values.join(QLatin1Char('|'));
}
#endif

} // namespace

bool isU4282GpioMachine()
{
    const GpioRuntimeConfig &config = gpioRuntimeConfig();
    if (config.u4282Mode == U4282GpioMode::Enabled) {
        return true;
    }
    if (config.u4282Mode == U4282GpioMode::Disabled) {
        return false;
    }
    if (config.forcedBoardProfile >= 0) {
        return config.forcedBoardProfile == 5;
    }

    return normalizedIdentityText(machineIdentity())
            .contains(QStringLiteral("U4282"));
}
