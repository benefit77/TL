#include "gpiowdtconfig.h"
#include "xinchenprofiles.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStringList>
#include <algorithm>

namespace {

QString normalizedToken(const QString &value)
{
    QString result;
    for (const QChar character : value) {
        if (character.isLetterOrNumber()) {
            result.append(character.toLower());
        }
    }
    return result;
}

int parseBoardProfile(const QString &value)
{
    const QString token = normalizedToken(value);
    if (token.isEmpty() || token == QStringLiteral("auto")) {
        return -1;
    }
    if (token == QStringLiteral("0")
            || token == QStringLiteral("c19")
            || token == QStringLiteral("c43")
            || token == QStringLiteral("c58")
            || token == QStringLiteral("c81")
            || token.contains(QStringLiteral("c19c43c58c81"))) {
        return 0;
    }
    if (token == QStringLiteral("1")
            || token.contains(QStringLiteral("c110"))) {
        return 1;
    }
    if (token == QStringLiteral("2")
            || token.contains(QStringLiteral("c365"))) {
        return 2;
    }
    if (token == QStringLiteral("3")
            || token.contains(QStringLiteral("tl670"))) {
        return 3;
    }
    if (token == QStringLiteral("4")
            || token.contains(QStringLiteral("c641"))) {
        return 4;
    }
    if (token == QStringLiteral("5")
            || token.contains(QStringLiteral("u4282"))) {
        return 5;
    }
    if (token == QStringLiteral("6")
            || token.contains(QStringLiteral("sd64122"))) {
        return 6;
    }
    const int seavoCatalogIndex = seavoCatalogProfileIndexForToken(token);
    if (seavoCatalogIndex >= 0) {
        return seavoCatalogIndex;
    }
    if (token == QStringLiteral("seavo")
            || token == QStringLiteral("seavogpio")
            || token == QStringLiteral("seavocustom")) {
        return seavoCustomBoardProfileIndex();
    }
    for (int projectId = 0; projectId < xinchenProfileCount(); ++projectId) {
        const QString boardName = xinchenBoardName(projectId).toLower();
        if (!boardName.isEmpty() && token.contains(boardName)) {
            return 7 + projectId;
        }
    }
    return -1;
}

bool parseSeavoChannel(const QString &value,
                       SeavoGpioChannelConfig *channel,
                       QString *errorMessage)
{
    const QString trimmed = value.trimmed();
    int separator = trimmed.indexOf(QLatin1Char(':'));
    if (separator < 0) {
        separator = trimmed.indexOf(QLatin1Char(','));
    }
    if (separator <= 0 || separator >= trimmed.size() - 1) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("格式应为 端口:位，例如 0xA06:2");
        }
        return false;
    }

    const QString portText = trimmed.left(separator).trimmed();
    const QString bitText = trimmed.mid(separator + 1).trimmed();
    bool portOk = false;
    int portBase = 10;
    QString numericPort = portText;
    if (numericPort.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive)) {
        numericPort = numericPort.mid(2);
        portBase = 16;
    }
    const uint parsedPort = numericPort.toUInt(&portOk, portBase);
    if (!portOk || parsedPort > 0xFFFF) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("I/O 端口无效：%1").arg(portText);
        }
        return false;
    }

    bool bitOk = false;
    const int parsedBit = bitText.toInt(&bitOk, 10);
    if (!bitOk || parsedBit < 0 || parsedBit > 7) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("bit 必须是 0-7：%1").arg(bitText);
        }
        return false;
    }

    channel->port = static_cast<quint16>(parsedPort);
    channel->bit = parsedBit;
    return true;
}

bool isSeavoGroupName(const QString &name)
{
    if (name.compare(QStringLiteral("SeavoGPIO"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    if (name.startsWith(QStringLiteral("SeavoGPIO_"), Qt::CaseInsensitive)) {
        return true;
    }
    bool numeric = false;
    name.toInt(&numeric);
    return numeric;
}

QString seavoProfileBaseName(const QString &groupName)
{
    if (groupName.compare(QStringLiteral("SeavoGPIO"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("自定义 I/O GPIO");
    }
    if (groupName.startsWith(QStringLiteral("SeavoGPIO_"),
                             Qt::CaseInsensitive)) {
        const QString suffix = groupName.mid(QStringLiteral("SeavoGPIO_").size());
        return suffix.isEmpty() ? groupName : suffix;
    }
    bool numeric = false;
    groupName.toInt(&numeric);
    if (numeric) {
        return QStringLiteral("规则 %1").arg(groupName);
    }
    return groupName;
}

QStringList configCandidates()
{
    QStringList candidates;
    const QString explicitPath =
            QString::fromLocal8Bit(qgetenv("COM_CAN_TEST_CONFIG")).trimmed();
    if (!explicitPath.isEmpty()) {
        candidates.append(QFileInfo(explicitPath).absoluteFilePath());
    }

    candidates.append(
                QCoreApplication::applicationDirPath()
                + QStringLiteral("/COM_and_CAN_TEST.ini"));
    candidates.append(
                QDir::currentPath()
                + QStringLiteral("/COM_and_CAN_TEST.ini"));

    QStringList unique;
    for (const QString &candidate : candidates) {
        if (!unique.contains(candidate)) {
            unique.append(candidate);
        }
    }
    return unique;
}

QStringList seavoConfigCandidates()
{
    QStringList candidates;
    const QString explicitPath = QString::fromLocal8Bit(
                qgetenv("COM_CAN_TEST_SEAVO_CONFIG")).trimmed();
    if (!explicitPath.isEmpty()) {
        candidates.append(QFileInfo(explicitPath).absoluteFilePath());
    }

    const QString appImagePath = QString::fromLocal8Bit(
                qgetenv("APPIMAGE")).trimmed();
    if (!appImagePath.isEmpty()) {
        candidates.append(QFileInfo(appImagePath).absoluteDir()
                          .filePath(QStringLiteral("SeavoGPIO.ini")));
    }

    const QString mainConfigPath = QString::fromLocal8Bit(
                qgetenv("COM_CAN_TEST_CONFIG")).trimmed();
    if (!mainConfigPath.isEmpty()) {
        candidates.append(QFileInfo(mainConfigPath).absoluteDir()
                          .filePath(QStringLiteral("SeavoGPIO.ini")));
    }

    candidates.append(
                QCoreApplication::applicationDirPath()
                + QStringLiteral("/SeavoGPIO.ini"));
    candidates.append(
                QDir::currentPath()
                + QStringLiteral("/SeavoGPIO.ini"));

    QStringList unique;
    for (const QString &candidate : candidates) {
        const QString clean = QDir::cleanPath(QFileInfo(candidate).absoluteFilePath());
        if (!unique.contains(clean)) {
            unique.append(clean);
        }
    }
    return unique;
}

GpioRuntimeConfig loadConfig()
{
    GpioRuntimeConfig result;
    result.visibilityMode = GpioVisibilityMode::Auto;
    result.forcedBoardProfile = -1;

    for (const QString &candidate : configCandidates()) {
        if (!QFileInfo::exists(candidate)) {
            continue;
        }

        QSettings settings(candidate, QSettings::IniFormat);
        settings.beginGroup(QStringLiteral("GPIO"));

        const QString mode = normalizedToken(
                    settings.value(QStringLiteral("mode"),
                                   QStringLiteral("auto")).toString());
        if (mode == QStringLiteral("show")
                || mode == QStringLiteral("on")
                || mode == QStringLiteral("true")
                || mode == QStringLiteral("1")) {
            result.visibilityMode = GpioVisibilityMode::Show;
        } else if (mode == QStringLiteral("hide")
                   || mode == QStringLiteral("off")
                   || mode == QStringLiteral("false")
                   || mode == QStringLiteral("0")) {
            result.visibilityMode = GpioVisibilityMode::Hide;
        }

        const QString profile = settings.value(
                    QStringLiteral("windows_profile"),
                    QStringLiteral("auto")).toString();
        result.forcedBoardProfile = parseBoardProfile(profile);
        settings.endGroup();
        result.sourceFile = candidate;
        break;
    }
    return result;
}

SeavoGpioProfileList loadSeavoProfilesFromFile(const QString &candidate)
{
    SeavoGpioProfileList result;
    result.sourceFile = candidate;

    QSettings settings(candidate, QSettings::IniFormat);
    QStringList groups = settings.childGroups();
    std::sort(groups.begin(), groups.end(),
              [](const QString &left, const QString &right) {
        bool leftNumeric = false;
        bool rightNumeric = false;
        const int leftNumber = left.toInt(&leftNumeric);
        const int rightNumber = right.toInt(&rightNumeric);
        if (leftNumeric && rightNumeric) {
            return leftNumber < rightNumber;
        }
        if (leftNumeric != rightNumeric) {
            return leftNumeric;
        }
        return left.compare(right, Qt::CaseInsensitive) < 0;
    });

    const QString keys[] = {
        QStringLiteral("out1"),
        QStringLiteral("out2"),
        QStringLiteral("out3"),
        QStringLiteral("out4"),
        QStringLiteral("in1"),
        QStringLiteral("in2"),
        QStringLiteral("in3"),
        QStringLiteral("in4")
    };

    for (const QString &group : groups) {
        if (!isSeavoGroupName(group)) {
            continue;
        }
        settings.beginGroup(group);
        bool hasAnyChannel = false;
        for (const QString &key : keys) {
            if (settings.contains(key)) {
                hasAnyChannel = true;
                break;
            }
        }
        if (!hasAnyChannel) {
            settings.endGroup();
            continue;
        }

        SeavoGpioRuntimeConfig profile;
        profile.id = group;
        const QString customName = settings.value(
                    QStringLiteral("name")).toString().trimmed();
        const QString profileBaseName =
                customName.isEmpty()
                ? seavoProfileBaseName(group)
                : customName;
        profile.displayName = QStringLiteral("[信步] %1")
                .arg(profileBaseName);
        profile.nameToken = normalizedToken(profileBaseName);

        SeavoGpioChannelConfig *channels[8] = {
            &profile.outputs[0],
            &profile.outputs[1],
            &profile.outputs[2],
            &profile.outputs[3],
            &profile.inputs[0],
            &profile.inputs[1],
            &profile.inputs[2],
            &profile.inputs[3]
        };

        QStringList errors;
        for (int index = 0; index < 8; ++index) {
            const QString value = settings.value(keys[index]).toString().trimmed();
            if (value.isEmpty()) {
                errors.append(QStringLiteral("缺少 %1").arg(keys[index]));
                continue;
            }

            QString channelError;
            if (!parseSeavoChannel(value, channels[index], &channelError)) {
                errors.append(QStringLiteral("%1=%2：%3")
                              .arg(keys[index], value, channelError));
            }
        }
        settings.endGroup();

        if (errors.isEmpty()) {
            profile.configured = true;
        } else {
            profile.errorMessage = QStringLiteral("[%1] 配置无效：%2")
                    .arg(group, errors.join(QStringLiteral("；")));
        }
        result.profiles.append(profile);
    }
    return result;
}

SeavoGpioProfileList loadSeavoGpioConfig()
{
    const QStringList separateCandidates = seavoConfigCandidates();
    for (const QString &candidate : separateCandidates) {
        if (!QFileInfo::exists(candidate)) {
            continue;
        }
        SeavoGpioProfileList result = loadSeavoProfilesFromFile(candidate);
        if (result.profiles.isEmpty()) {
            result.errorMessage = QStringLiteral(
                        "%1 中未找到 [1]/[2] 或 [SeavoGPIO] 规则")
                    .arg(candidate);
        }
        return result;
    }

    // 兼容旧版本：规则仍放在 COM_and_CAN_TEST.ini 的情况。
    for (const QString &candidate : configCandidates()) {
        if (!QFileInfo::exists(candidate)) {
            continue;
        }
        SeavoGpioProfileList result = loadSeavoProfilesFromFile(candidate);
        if (!result.profiles.isEmpty()) {
            return result;
        }
    }

    SeavoGpioProfileList result;
    result.errorMessage = QStringLiteral(
                "未找到 SeavoGPIO.ini，"
                "请在程序目录提供 [1]/[2] 信步 GPIO 规则");
    return result;
}

} // namespace

const GpioRuntimeConfig &gpioRuntimeConfig()
{
    static const GpioRuntimeConfig config = loadConfig();
    return config;
}

const SeavoGpioProfileList &seavoGpioProfiles()
{
    static const SeavoGpioProfileList config = loadSeavoGpioConfig();
    return config;
}

QStringList seavoGpioBoardProfileNames()
{
    QStringList names;
    const SeavoGpioProfileList &config = seavoGpioProfiles();
    for (const SeavoGpioRuntimeConfig &profile : config.profiles) {
        names.append(profile.displayName);
    }
    return names;
}

int seavoBoardProfileCount()
{
    return seavoGpioProfiles().profiles.size();
}

int seavoBoardProfileBaseIndex()
{
    return 7 + xinchenProfileCount();
}

int seavoCatalogProfileIndex(int profileIndex)
{
    if (profileIndex < 0 || profileIndex >= seavoBoardProfileCount()) {
        return -1;
    }
    return seavoBoardProfileBaseIndex() + profileIndex;
}

int seavoCatalogProfileIndexForToken(const QString &token)
{
    const SeavoGpioProfileList &config = seavoGpioProfiles();
    for (int index = 0; index < config.profiles.size(); ++index) {
        const SeavoGpioRuntimeConfig &profile = config.profiles.at(index);
        const QStringList identifiers = QStringList()
                << normalizedToken(profile.id)
                << profile.nameToken;
        for (const QString &id : identifiers) {
            if (id.isEmpty()) {
                continue;
            }
            if (token == QStringLiteral("seavo") + id
                    || token == QStringLiteral("seavogpio") + id) {
                return seavoCatalogProfileIndex(index);
            }
        }
    }
    return -1;
}

int seavoSelectedBoardProfileIndex()
{
    if (seavoBoardProfileCount() <= 0) {
        return seavoBoardProfileBaseIndex();
    }
    const int configured = gpioRuntimeConfig().forcedBoardProfile;
    if (configured >= seavoBoardProfileBaseIndex()
            && configured < seavoBoardProfileBaseIndex()
               + seavoBoardProfileCount()) {
        return configured;
    }
    return seavoBoardProfileBaseIndex();
}

int seavoCustomBoardProfileIndex()
{
    return seavoBoardProfileBaseIndex();
}
