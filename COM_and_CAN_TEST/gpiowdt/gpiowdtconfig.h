#ifndef GPIOWDTCONFIG_H
#define GPIOWDTCONFIG_H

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
    SeavoGpioChannelConfig outputs[4];
    SeavoGpioChannelConfig inputs[4];
    bool configured = false;
    QString errorMessage;
    QString sourceFile;
};

const GpioRuntimeConfig &gpioRuntimeConfig();
const SeavoGpioRuntimeConfig &seavoGpioRuntimeConfig();
int seavoCustomBoardProfileIndex();

#endif // GPIOWDTCONFIG_H
