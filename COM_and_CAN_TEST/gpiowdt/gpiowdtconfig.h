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

struct XinchenGpioRuntimeConfig {
    QString id;
    QString displayName;
    QString nameToken;
    int projectId = -1;
    bool configured = false;
    QString errorMessage;
};

struct XinchenGpioProfileList {
    QList<XinchenGpioRuntimeConfig> profiles;
    QString errorMessage;
    QString sourceFile;
    bool builtInFallback = false;
};

struct YanyuGpioRuntimeConfig {
    QString id;
    QString displayName;
    QString nameToken;
    QString sourceName;
    int pins[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    bool c641 = false;
    bool configured = false;
    QString errorMessage;
};

struct YanyuGpioProfileList {
    QList<YanyuGpioRuntimeConfig> profiles;
    QString errorMessage;
    QString sourceFile;
    bool builtInFallback = false;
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

const XinchenGpioProfileList &xinchenGpioProfiles();
QStringList xinchenGpioBoardProfileNames();
int xinchenGpioProfileCount();
int xinchenGpioBoardProfileBaseIndex();
int xinchenCatalogProfileIndex(int profileIndex);
int xinchenCatalogProfileIndexForToken(const QString &normalizedToken);

const YanyuGpioProfileList &yanyuGpioProfiles();
QStringList yanyuGpioBoardProfileNames();
int yanyuGpioProfileCount();
int u4282BoardProfileIndex();
int sd64122BoardProfileIndex();

#endif // GPIOWDTCONFIG_H
