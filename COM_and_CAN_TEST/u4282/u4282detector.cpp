#include "u4282detector.h"

#include "gpiowdt/gpiowdtconfig.h"
#include "gpiowdt/gpiowdtmachine.h"

bool isU4282GpioMachine()
{
    const GpioRuntimeConfig &config = gpioRuntimeConfig();
    if (config.forcedBoardProfile >= 0) {
        return config.forcedBoardProfile == 5;
    }

    return normalizedGpioMachineIdentity().contains(QStringLiteral("U4282"));
}
