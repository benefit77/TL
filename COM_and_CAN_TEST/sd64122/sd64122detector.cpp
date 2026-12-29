#include "sd64122detector.h"

#include "gpiowdt/gpiowdtconfig.h"
#include "gpiowdt/gpiowdtmachine.h"

bool isSd64122Machine()
{
    const GpioRuntimeConfig &config = gpioRuntimeConfig();
    if (config.sd64122Mode == Sd64122GpioMode::Enabled) {
        return true;
    }
    if (config.sd64122Mode == Sd64122GpioMode::Disabled) {
        return false;
    }
    if (config.forcedBoardProfile >= 0) {
        return config.forcedBoardProfile == 6;
    }

    return normalizedGpioMachineIdentity().contains(QStringLiteral("SD64122"));
}
