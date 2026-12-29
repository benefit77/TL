#include "sd64122detector.h"

#include "gpiowdt/gpiowdtconfig.h"
#include "gpiowdt/gpiowdtmachine.h"

bool isSd64122Machine()
{
    const GpioRuntimeConfig &config = gpioRuntimeConfig();
    if (config.forcedBoardProfile >= 0) {
        return config.forcedBoardProfile == 6;
    }

    return normalizedGpioMachineIdentity().contains(QStringLiteral("SD64122"));
}
