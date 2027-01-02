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
    const int seavoCatalogIndex = seavoCatalogProfileIndexForToken(token);
    if (seavoCatalogIndex >= 0) {
        return seavoCatalogIndex;
    }
    if (token == QStringLiteral("seavo")
            || token == QStringLiteral("seavogpio")
            || token == QStringLiteral("seavocustom")) {
        return seavoCustomBoardProfileIndex();
    }

    if (token.contains(QStringLiteral("u4282"))) {
        return u4282BoardProfileIndex();
    }
    if (token.contains(QStringLiteral("sd64122"))) {
        return sd64122BoardProfileIndex();
    }

    bool numericToken = false;
    const int numericProfile = token.toInt(&numericToken);
    if (numericToken) {
        if (numericProfile >= 0 && numericProfile < yanyuGpioProfileCount()) {
            return numericProfile;
        }
        if (numericProfile == u4282BoardProfileIndex()) {
            return numericProfile;
        }
        if (numericProfile == sd64122BoardProfileIndex()) {
            return numericProfile;
        }
        if (numericProfile >= xinchenGpioBoardProfileBaseIndex()
                && numericProfile < xinchenGpioBoardProfileBaseIndex()
                   + xinchenGpioProfileCount()) {
            return numericProfile;
        }
        if (numericProfile >= seavoBoardProfileBaseIndex()
                && numericProfile < seavoBoardProfileBaseIndex()
                   + seavoBoardProfileCount()) {
            return numericProfile;
        }
    }

    const YanyuGpioProfileList &yanyu = yanyuGpioProfiles();
    for (int index = 0; index < yanyu.profiles.size(); ++index) {
        const YanyuGpioRuntimeConfig &profile = yanyu.profiles.at(index);
        const QString id = normalizedToken(profile.id);
        if (token == id || token == profile.nameToken
                || (!profile.nameToken.isEmpty()
                    && token.length() >= 3
                    && (token.contains(profile.nameToken)
                        || profile.nameToken.contains(token)))) {
            return index;
        }
    }

    const XinchenGpioProfileList &xinchen = xinchenGpioProfiles();
    const int xinchenTokenIndex = xinchenCatalogProfileIndexForToken(token);
    if (xinchenTokenIndex >= 0) {
        return xinchenTokenIndex;
    }
    for (int index = 0; index < xinchen.profiles.size(); ++index) {
        const XinchenGpioRuntimeConfig &profile = xinchen.profiles.at(index);
        const QString id = normalizedToken(profile.id);
        if (token == id || (!profile.nameToken.isEmpty()
                            && token.contains(profile.nameToken))) {
            return xinchenCatalogProfileIndex(index);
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

QStringList namedConfigCandidates(const QString &fileName,
                                  const char *environmentVariable)
{
    QStringList candidates;
    const QString explicitPath = QString::fromLocal8Bit(
                qgetenv(environmentVariable)).trimmed();
    if (!explicitPath.isEmpty()) {
        candidates.append(QFileInfo(explicitPath).absoluteFilePath());
    }

    const QString appImagePath = QString::fromLocal8Bit(
                qgetenv("APPIMAGE")).trimmed();
    if (!appImagePath.isEmpty()) {
        candidates.append(QFileInfo(appImagePath).absoluteDir()
                          .filePath(fileName));
    }

    const QString mainConfigPath = QString::fromLocal8Bit(
                qgetenv("COM_CAN_TEST_CONFIG")).trimmed();
    if (!mainConfigPath.isEmpty()) {
        candidates.append(QFileInfo(mainConfigPath).absoluteDir()
                          .filePath(fileName));
    }

    candidates.append(
                QCoreApplication::applicationDirPath()
                + QLatin1Char('/') + fileName);
    candidates.append(
                QDir::currentPath()
                + QLatin1Char('/') + fileName);

    QStringList unique;
    for (const QString &candidate : candidates) {
        const QString clean = QDir::cleanPath(QFileInfo(candidate).absoluteFilePath());
        if (!unique.contains(clean)) {
            unique.append(clean);
        }
    }
    return unique;
}

QStringList seavoConfigCandidates()
{
    return namedConfigCandidates(QStringLiteral("SeavoGPIO.ini"),
                                 "COM_CAN_TEST_SEAVO_CONFIG");
}

QStringList xinchenConfigCandidates()
{
    return namedConfigCandidates(QStringLiteral("XinchenGPIO.ini"),
                                 "COM_CAN_TEST_XINCHEN_CONFIG");
}

QStringList yanyuConfigCandidates()
{
    return namedConfigCandidates(QStringLiteral("YanyuGPIO.ini"),
                                 "COM_CAN_TEST_YANYU_CONFIG");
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

QStringList sortedIniGroups(QSettings &settings)
{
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
    return groups;
}

bool isNamedRuleGroup(const QString &name, const QString &prefix)
{
    if (name.startsWith(prefix + QLatin1Char('_'), Qt::CaseInsensitive)) {
        return true;
    }
    bool numeric = false;
    name.toInt(&numeric);
    return numeric;
}

QString namedRuleBaseName(const QString &groupName, const QString &prefix)
{
    if (groupName.startsWith(prefix + QLatin1Char('_'),
                             Qt::CaseInsensitive)) {
        const QString suffix = groupName.mid(prefix.size() + 1);
        return suffix.isEmpty() ? groupName : suffix;
    }
    bool numeric = false;
    groupName.toInt(&numeric);
    if (numeric) {
        return QStringLiteral("规则 %1").arg(groupName);
    }
    return groupName;
}

XinchenGpioProfileList builtInXinchenProfiles()
{
    XinchenGpioProfileList result;
    result.builtInFallback = true;
    for (int projectId = 0; projectId < xinchenProfileCount(); ++projectId) {
        XinchenGpioRuntimeConfig profile;
        profile.id = QString::number(projectId + 1);
        const QString name = xinchenBoardName(projectId);
        profile.displayName = QStringLiteral("[芯辰] %1").arg(name);
        profile.nameToken = normalizedToken(name);
        profile.projectId = projectId;
        profile.configured = true;
        result.profiles.append(profile);
    }
    return result;
}

XinchenGpioProfileList loadXinchenProfilesFromFile(const QString &candidate)
{
    XinchenGpioProfileList result;
    result.sourceFile = candidate;

    QSettings settings(candidate, QSettings::IniFormat);
    const QStringList groups = sortedIniGroups(settings);
    for (const QString &group : groups) {
        if (!isNamedRuleGroup(group, QStringLiteral("XinchenGPIO"))) {
            continue;
        }
        settings.beginGroup(group);
        const QString customName = settings.value(
                    QStringLiteral("name")).toString().trimmed();
        const QString baseName = customName.isEmpty()
                ? namedRuleBaseName(group, QStringLiteral("XinchenGPIO"))
                : customName;

        XinchenGpioRuntimeConfig profile;
        profile.id = group;
        profile.displayName = QStringLiteral("[芯辰] %1").arg(baseName);
        profile.nameToken = normalizedToken(baseName);

        bool projectOk = false;
        const int projectId = settings.value(
                    QStringLiteral("project_id"),
                    QStringLiteral("-1")).toInt(&projectOk);
        if (!projectOk || projectId < 0 || projectId > 255) {
            profile.errorMessage = QStringLiteral(
                        "[%1] project_id 必须是非负整数").arg(group);
        } else {
            profile.projectId = projectId;
            profile.configured = true;
        }
        settings.endGroup();
        result.profiles.append(profile);
    }
    if (result.profiles.isEmpty()) {
        result.errorMessage = QStringLiteral(
                    "%1 中未找到 [1]/[2] 或 [XinchenGPIO_*] 规则")
                .arg(candidate);
    }
    return result;
}

XinchenGpioProfileList loadXinchenGpioConfig()
{
    for (const QString &candidate : xinchenConfigCandidates()) {
        if (!QFileInfo::exists(candidate)) {
            continue;
        }
        return loadXinchenProfilesFromFile(candidate);
    }
    return builtInXinchenProfiles();
}

bool parsePinList(const QString &value, int pins[8], QString *errorMessage)
{
    QString normalized = value;
    normalized.replace(QLatin1Char(';'), QLatin1Char(','));
    normalized.replace(QLatin1Char(' '), QLatin1Char(','));
    normalized.replace(QLatin1Char('\t'), QLatin1Char(','));
    const QStringList parts = normalized.split(
                QLatin1Char(','), QString::SkipEmptyParts);
    if (parts.size() != 8) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("pins 必须包含 8 个引脚号");
        }
        return false;
    }
    for (int index = 0; index < 8; ++index) {
        bool ok = false;
        const int pin = parts.at(index).trimmed().toInt(&ok, 10);
        if (!ok || pin < 0 || pin > 255) {
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                            "pins[%1] 必须是 0-255：%2")
                        .arg(index).arg(parts.at(index));
            }
            return false;
        }
        pins[index] = pin;
    }
    return true;
}

YanyuGpioProfileList builtInYanyuProfiles()
{
    struct BuiltInRule {
        const char *name;
        int pins[8];
        bool c641;
    };
    const BuiltInRule rules[] = {
        { "(C19,C43,C58,C81)", { 10, 36, 23, 37, 80, 51, 81, 52 }, false },
        { "C110 v1.2",         { 52, 56, 55, 51, 47, 53, 50, 74 }, false },
        { "C365",              { 10, 36, 23, 37, 80, 86, 81, 87 }, false },
        { "TL670",             { 82, 36, 23, 37, 80, 86, 81, 87 }, false },
        { "C641 (GPIO1)",      {  7,  3,  2,  6,  4,  0,  5,  1 }, true  }
    };
    const int count = int(sizeof(rules) / sizeof(rules[0]));

    YanyuGpioProfileList result;
    result.builtInFallback = true;
    for (int index = 0; index < count; ++index) {
        YanyuGpioRuntimeConfig profile;
        profile.id = QString::number(index + 1);
        profile.displayName = QStringLiteral("[研域] %1")
                .arg(QString::fromLatin1(rules[index].name));
        profile.nameToken = normalizedToken(
                    QString::fromLatin1(rules[index].name));
        profile.sourceName = QString::fromLatin1(rules[index].name);
        for (int pin = 0; pin < 8; ++pin) {
            profile.pins[pin] = rules[index].pins[pin];
        }
        profile.c641 = rules[index].c641;
        profile.configured = true;
        result.profiles.append(profile);
    }
    return result;
}

YanyuGpioProfileList loadYanyuProfilesFromFile(const QString &candidate)
{
    YanyuGpioProfileList result;
    result.sourceFile = candidate;

    QSettings settings(candidate, QSettings::IniFormat);
    const QStringList groups = sortedIniGroups(settings);
    for (const QString &group : groups) {
        if (!isNamedRuleGroup(group, QStringLiteral("YanyuGPIO"))) {
            continue;
        }
        settings.beginGroup(group);
        const QString customName = settings.value(
                    QStringLiteral("name")).toString().trimmed();
        const QString baseName = customName.isEmpty()
                ? namedRuleBaseName(group, QStringLiteral("YanyuGPIO"))
                : customName;

        YanyuGpioRuntimeConfig profile;
        profile.id = group;
        profile.displayName = QStringLiteral("[研域] %1").arg(baseName);
        profile.nameToken = normalizedToken(baseName);
        profile.sourceName = baseName;

        QStringList errors;
        const QString pinsText = settings.value(
                    QStringLiteral("pins")).toString().trimmed();
        QString pinsError;
        if (pinsText.isEmpty()) {
            errors.append(QStringLiteral("缺少 pins"));
        } else if (!parsePinList(pinsText, profile.pins, &pinsError)) {
            errors.append(pinsError);
        }

        const QString driver = normalizedToken(settings.value(
                    QStringLiteral("driver"),
                    QStringLiteral("standard")).toString());
        if (driver == QStringLiteral("c641")
                || driver.contains(QStringLiteral("c641"))) {
            profile.c641 = true;
        } else if (driver == QStringLiteral("standard")
                   || driver == QStringLiteral("gpiozip")) {
            profile.c641 = false;
        } else {
            errors.append(QStringLiteral("driver 只能是 standard 或 c641"));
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
    if (result.profiles.isEmpty()) {
        result.errorMessage = QStringLiteral(
                    "%1 中未找到 [1]/[2] 或 [YanyuGPIO_*] 规则")
                .arg(candidate);
    }
    return result;
}

YanyuGpioProfileList loadYanyuGpioConfig()
{
    for (const QString &candidate : yanyuConfigCandidates()) {
        if (!QFileInfo::exists(candidate)) {
            continue;
        }
        return loadYanyuProfilesFromFile(candidate);
    }
    return builtInYanyuProfiles();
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

const XinchenGpioProfileList &xinchenGpioProfiles()
{
    static const XinchenGpioProfileList config = loadXinchenGpioConfig();
    return config;
}

const YanyuGpioProfileList &yanyuGpioProfiles()
{
    static const YanyuGpioProfileList config = loadYanyuGpioConfig();
    return config;
}

QStringList xinchenGpioBoardProfileNames()
{
    QStringList names;
    const XinchenGpioProfileList &config = xinchenGpioProfiles();
    for (const XinchenGpioRuntimeConfig &profile : config.profiles) {
        names.append(profile.displayName);
    }
    return names;
}

int xinchenGpioProfileCount()
{
    return xinchenGpioProfiles().profiles.size();
}

QStringList yanyuGpioBoardProfileNames()
{
    QStringList names;
    const YanyuGpioProfileList &config = yanyuGpioProfiles();
    for (const YanyuGpioRuntimeConfig &profile : config.profiles) {
        names.append(profile.displayName);
    }
    return names;
}

int yanyuGpioProfileCount()
{
    return yanyuGpioProfiles().profiles.size();
}

int u4282BoardProfileIndex()
{
    return yanyuGpioProfileCount();
}

int sd64122BoardProfileIndex()
{
    return yanyuGpioProfileCount() + 1;
}

int xinchenGpioBoardProfileBaseIndex()
{
    return yanyuGpioProfileCount() + 2;
}

int xinchenCatalogProfileIndex(int profileIndex)
{
    if (profileIndex < 0 || profileIndex >= xinchenGpioProfileCount()) {
        return -1;
    }
    return xinchenGpioBoardProfileBaseIndex() + profileIndex;
}

int xinchenCatalogProfileIndexForToken(const QString &token)
{
    const XinchenGpioProfileList &config = xinchenGpioProfiles();
    for (int index = 0; index < config.profiles.size(); ++index) {
        const XinchenGpioRuntimeConfig &profile = config.profiles.at(index);
        const QStringList identifiers = QStringList()
                << normalizedToken(profile.id)
                << profile.nameToken;
        for (const QString &id : identifiers) {
            if (id.isEmpty()) {
                continue;
            }
            if (token == QStringLiteral("xinchen") + id
                    || token == QStringLiteral("xinchengpio") + id) {
                return xinchenCatalogProfileIndex(index);
            }
        }
    }
    return -1;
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
    return xinchenGpioBoardProfileBaseIndex() + xinchenGpioProfileCount();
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
