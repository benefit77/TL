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
    for (int projectId = 0; projectId < xinchenProfileCount(); ++projectId) {
        const QString boardName = xinchenBoardName(projectId).toLower();
        if (!boardName.isEmpty() && token.contains(boardName)) {
            return 7 + projectId;
        }
    }
    return -1;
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

} // namespace

const GpioRuntimeConfig &gpioRuntimeConfig()
{
    static const GpioRuntimeConfig config = loadConfig();
    return config;
}
