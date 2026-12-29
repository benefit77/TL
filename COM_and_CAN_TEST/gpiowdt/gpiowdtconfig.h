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

enum class Sd64122GpioMode {
    Auto,
    Enabled,
    Disabled
};

struct GpioRuntimeConfig {
    GpioVisibilityMode visibilityMode;
    int forcedBoardProfile;
    U4282GpioMode u4282Mode;
    Sd64122GpioMode sd64122Mode;
    QString sourceFile;
};

const GpioRuntimeConfig &gpioRuntimeConfig();

#endif // GPIOWDTCONFIG_H
