#ifndef GPIOWDTCONFIG_H
#define GPIOWDTCONFIG_H

#include <QString>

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

const GpioRuntimeConfig &gpioRuntimeConfig();

#endif // GPIOWDTCONFIG_H
