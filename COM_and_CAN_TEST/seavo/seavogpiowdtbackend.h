#ifndef SEAVOGPIOWDTBACKEND_H
#define SEAVOGPIOWDTBACKEND_H

#include "../gpiowdt/gpiowdtbackend.h"
#include "../gpiowdt/gpiowdtconfig.h"

struct SeavoVendorApi;

class SeavoGpioWdtBackend : public GpioWdtBackend
{
public:
    SeavoGpioWdtBackend();
    ~SeavoGpioWdtBackend() override;

    bool initialize(QString *errorMessage = nullptr) override;
    void shutdown() override;

    bool isGpioReady() const override;
    bool isWatchdogReady() const override;
    bool supportsGpio() const override;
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
    bool readPort(quint16 port, unsigned char *value);
    bool writePort(quint16 port, unsigned char value);
    bool writeBit(const SeavoGpioChannelConfig &channel, bool high);
    int readBit(const SeavoGpioChannelConfig &channel);
    static QString formatChannel(const SeavoGpioChannelConfig &channel);

    SeavoVendorApi *m_vendor;
    SeavoGpioRuntimeConfig m_config;
    int m_activeProfile;
    bool m_ready;
    QString m_gpioStatus;
    QString m_watchdogStatus;
};

std::unique_ptr<GpioWdtBackend> createSeavoGpioWdtBackend();
std::unique_ptr<GpioWdtBackend> createSeavoGpioWdtBackendForProfile(int profileIndex);
QString seavoCustomGpioBoardProfileName();
bool isSeavoGpioSelected();

#endif // SEAVOGPIOWDTBACKEND_H
