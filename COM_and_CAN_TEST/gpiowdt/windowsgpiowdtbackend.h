#ifndef WINDOWSGPIOWDTBACKEND_H
#define WINDOWSGPIOWDTBACKEND_H

#include "gpiowdtbackend.h"

class WindowsGpioWdtBackend : public GpioWdtBackend
{
public:
    WindowsGpioWdtBackend();
    ~WindowsGpioWdtBackend() override;

    bool initialize(QString *errorMessage = nullptr) override;
    void shutdown() override;

    bool isGpioReady() const override;
    bool isWatchdogReady() const override;
    QString gpioStatusText() const override;
    QString watchdogStatusText() const override;

    bool setGpioLevel(int pinIndex, bool high) override;
    int getGpioLevel(int pinIndex) override;

    bool setWatchdogTimeout(int seconds) override;
    int watchdogTimeout() const override;
    bool startWatchdog() override;
    bool stopWatchdog() override;
    bool feedWatchdog() override;

    int maxWatchdogTimeout() const override;
    QStringList boardProfiles() const override;
    int defaultBoardProfile() const override;
    bool setBoardProfile(int profileIndex) override;
    int boardProfile() const override;

private:
    bool isC641Profile() const;
    bool setC641GpioLevel(int pinIndex, bool high);
    int getC641GpioLevel(int pinIndex);
    void setC641Watchdog(int seconds, bool enabled);
    void closeDevices();

    int activeProfile;
    bool winRing0Ready;
    bool libSioReady;
    bool watchdogStarted;
    int currentTimeout;
    QString gpioStatus;
    QString watchdogStatus;
};

#endif // WINDOWSGPIOWDTBACKEND_H
