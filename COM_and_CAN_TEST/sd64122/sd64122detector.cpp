#include "sd64122detector.h"

#include "gpiowdt/gpiowdtconfig.h"
#include "gpiowdt/gpiowdtmachine.h"

bool isSd64122Machine()
{
    const GpioRuntimeConfig &config = gpioRuntimeConfig();
    if (config.forcedBoardProfile >= 0) {
        return config.forcedBoardProfile == sd64122BoardProfileIndex();
    }

    return normalizedGpioMachineIdentity().contains(QStringLiteral("SD64122"));
}
