#ifndef GPIOWDTCONFIG_H
#define GPIOWDTCONFIG_H

#include <QList>
#include <QStringList>
#include <QString>
#include <QtGlobal>

enum class GpioVisibilityMode {
    Auto,
    Show,
    Hide
};

struct GpioRuntimeConfig {
    GpioVisibilityMode visibilityMode;
    int forcedBoardProfile;
    QString sourceFile;
};

struct SeavoGpioChannelConfig {
    quint16 port = 0;
    int bit = -1;

    bool isValid() const { return bit >= 0 && bit <= 7; }
};

struct SeavoGpioRuntimeConfig {
    QString id;
    QString displayName;
    QString nameToken;
    SeavoGpioChannelConfig outputs[4];
    SeavoGpioChannelConfig inputs[4];
    bool configured = false;
    QString errorMessage;
};

struct SeavoGpioProfileList {
    QList<SeavoGpioRuntimeConfig> profiles;
    QString errorMessage;
    QString sourceFile;
};

const GpioRuntimeConfig &gpioRuntimeConfig();
const SeavoGpioProfileList &seavoGpioProfiles();
QStringList seavoGpioBoardProfileNames();
int seavoBoardProfileCount();
int seavoBoardProfileBaseIndex();
int seavoCatalogProfileIndex(int profileIndex);
int seavoCatalogProfileIndexForToken(const QString &normalizedToken);
int seavoSelectedBoardProfileIndex();
int seavoCustomBoardProfileIndex();

#endif // GPIOWDTCONFIG_H
