#include "gpiowdtconfig.h"
#include "xinchenprofiles.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStringList>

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
    if (token == QStringLiteral("seavo")
            || token.contains(QStringLiteral("seavogpio"))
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

SeavoGpioRuntimeConfig loadSeavoGpioConfig()
{
    SeavoGpioRuntimeConfig result;

    for (const QString &candidate : configCandidates()) {
        if (!QFileInfo::exists(candidate)) {
            continue;
        }

        result.sourceFile = candidate;
        QSettings settings(candidate, QSettings::IniFormat);
        settings.beginGroup(QStringLiteral("SeavoGPIO"));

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
        SeavoGpioChannelConfig *channels[8] = {
            &result.outputs[0],
            &result.outputs[1],
            &result.outputs[2],
            &result.outputs[3],
            &result.inputs[0],
            &result.inputs[1],
            &result.inputs[2],
            &result.inputs[3]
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
            result.configured = true;
        } else {
            result.errorMessage = QStringLiteral("[SeavoGPIO] 配置无效：%1")
                    .arg(errors.join(QStringLiteral("；")));
        }
        break;
    }

    if (!result.configured && result.errorMessage.isEmpty()) {
        result.errorMessage = QStringLiteral(
                    "未找到 [SeavoGPIO] 配置，请复制并修改 COM_and_CAN_TEST.ini");
    }
    return result;
}

} // namespace

const GpioRuntimeConfig &gpioRuntimeConfig()
{
    static const GpioRuntimeConfig config = loadConfig();
    return config;
}

const SeavoGpioRuntimeConfig &seavoGpioRuntimeConfig()
{
    static const SeavoGpioRuntimeConfig config = loadSeavoGpioConfig();
    return config;
}

int seavoCustomBoardProfileIndex()
{
    return 7 + xinchenProfileCount();
}
