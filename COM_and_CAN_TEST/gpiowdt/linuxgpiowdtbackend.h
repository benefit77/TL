#ifndef LINUXGPIOWDTBACKEND_H
#define LINUXGPIOWDTBACKEND_H

#include "gpiowdtbackend.h"

class LinuxGpioWdtBackend : public GpioWdtBackend
{
public:
    LinuxGpioWdtBackend();
    ~LinuxGpioWdtBackend() override;

    bool initialize(QString *errorMessage = nullptr) override;
    void shutdown() override;

    bool isGpioReady() const override;
    bool isWatchdogReady() const override;
    bool supportsWatchdog() const override;
    QString gpioStatusText() const override;
    QString watchdogStatusText() const override;
    QString panelTitle() const override;
    QString gpioPinDisplayName(int pinIndex) const override;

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
    bool openGpioDevice();
    bool openWatchdogDevice();
    void closeGpioDevice();
    void closeWatchdogDevice();
    bool isXinchenProfile() const;
    const char *gpioDevicePath() const;
    unsigned long gpioIoctl(unsigned long direction, int command) const;
    bool loadDriverModule(QString *errorMessage);
    void unloadDriverModuleIfLoadedByUs();
    QString findModulePath() const;
    bool isModuleLoaded() const;

    int gpioFd;
    int watchdogFd;
    int activeProfile;
    bool moduleLoadedByUs;
    bool watchdogStarted;
    int currentTimeout;
    QString gpioStatus;
    QString watchdogStatus;
};

#endif // LINUXGPIOWDTBACKEND_H
