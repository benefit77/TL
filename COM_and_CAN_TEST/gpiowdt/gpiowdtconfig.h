#ifndef GPIOWDTCONFIG_H
#define GPIOWDTCONFIG_H

#include <QString>

enum class GpioVisibilityMode {
    Auto,
    Show,
    Hide
};

enum class U4282GpioMode {
    Auto,
    Enabled,
    Disabled
};

struct GpioRuntimeConfig {
    GpioVisibilityMode visibilityMode;
    int forcedBoardProfile;
    U4282GpioMode u4282Mode;
    QString sourceFile;
};

const GpioRuntimeConfig &gpioRuntimeConfig();

#endif // GPIOWDTCONFIG_H
