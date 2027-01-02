#ifndef SD64122GPIOWDTBACKEND_H
#define SD64122GPIOWDTBACKEND_H

#include "../gpiowdt/gpiowdtbackend.h"

struct Sd64122VendorApi;

class Sd64122GpioWdtBackend : public GpioWdtBackend
{
public:
    Sd64122GpioWdtBackend();
    ~Sd64122GpioWdtBackend() override;

    bool initialize(QString *errorMessage = nullptr) override;
    void shutdown() override;

    bool isGpioReady() const override;
    bool isWatchdogReady() const override;
    bool supportsGpio() const override;
    bool supportsWatchdog() const override;
    bool supportsPowerControl() const override;
    QString gpioStatusText() const override;
    QString watchdogStatusText() const override;
    QString panelTitle() const override;

    bool setGpioLevel(int pinIndex, bool high) override;
    int getGpioLevel(int pinIndex) override;

    int powerControlCount() const override;
    QString powerControlName(int index) const override;
    bool getPowerState(int index) override;
    bool setPowerState(int index, bool on) override;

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
    bool readPort(unsigned char *value);
    bool writePort(unsigned char value);

    Sd64122VendorApi *m_vendor;
    bool m_ready;
    QString m_gpioStatus;
    QString m_watchdogStatus;
};

std::unique_ptr<GpioWdtBackend> createSd64122GpioWdtBackend();
QString sd64122BoardProfileName();

#endif // SD64122GPIOWDTBACKEND_H
