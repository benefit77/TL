#ifndef GPIOWDTBACKEND_H
#define GPIOWDTBACKEND_H

#include <QString>
#include <QStringList>
#include <memory>

class GpioWdtBackend
{
public:
    virtual ~GpioWdtBackend() {}

    virtual bool initialize(QString *errorMessage = nullptr) = 0;
    virtual void shutdown() = 0;

    virtual bool isGpioReady() const = 0;
    virtual bool isWatchdogReady() const = 0;
    virtual bool supportsGpio() const { return true; }
    virtual bool supportsWatchdog() const { return true; }
    virtual bool supportsPowerControl() const { return false; }
    virtual QString gpioStatusText() const = 0;
    virtual QString watchdogStatusText() const = 0;
    virtual QString panelTitle() const
    {
        return QStringLiteral("GPIO 与看门狗");
    }
    virtual QString gpioPinDisplayName(int pinIndex) const
    {
        return QStringLiteral("GPIO%1").arg(pinIndex + 1);
    }

    virtual bool setGpioLevel(int pinIndex, bool high) = 0;
    virtual int getGpioLevel(int pinIndex) = 0;

    virtual int powerControlCount() const { return 0; }
    virtual QString powerControlName(int) const { return QString(); }
    virtual bool getPowerState(int) { return false; }
    virtual bool setPowerState(int, bool) { return false; }

    virtual bool setWatchdogTimeout(int seconds) = 0;
    virtual int watchdogTimeout() const = 0;
    virtual bool startWatchdog() = 0;
    virtual bool stopWatchdog() = 0;
    virtual bool feedWatchdog() = 0;

    virtual int maxWatchdogTimeout() const = 0;
    virtual QStringList boardProfiles() const = 0;
    virtual int defaultBoardProfile() const = 0;
    virtual bool setBoardProfile(int profileIndex) = 0;
    virtual int boardProfile() const = 0;
};

std::unique_ptr<GpioWdtBackend> createGpioWdtBackend();
std::unique_ptr<GpioWdtBackend> createGpioWdtBackendForProfile(int profileIndex);
QStringList availableGpioBoardProfiles();
int defaultGpioBoardProfileIndex();
bool isGpioWdtHardwareAvailable();

#endif // GPIOWDTBACKEND_H
