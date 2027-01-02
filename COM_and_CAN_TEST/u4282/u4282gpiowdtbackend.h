#ifndef U4282GPIOWDTBACKEND_H
#define U4282GPIOWDTBACKEND_H

#include "../gpiowdt/gpiowdtbackend.h"

class Tca9554;

class U4282GpioWdtBackend : public GpioWdtBackend
{
public:
    U4282GpioWdtBackend();
    ~U4282GpioWdtBackend() override;

    bool initialize(QString *errorMessage = nullptr) override;
    void shutdown() override;

    bool isGpioReady() const override;
    bool isWatchdogReady() const override;
    bool supportsWatchdog() const override;
    QString gpioStatusText() const override;
    QString watchdogStatusText() const override;
    QString gpioPinDisplayName(int pinIndex) const override;
    QString panelTitle() const override;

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
    Tca9554 *m_io;
    QString m_gpioStatus;
    QString m_watchdogStatus;
};

std::unique_ptr<GpioWdtBackend> createU4282GpioWdtBackend();
QString u4282GpioBoardProfileName();

#endif // U4282GPIOWDTBACKEND_H
