#ifndef GPIOWDTWINDOW_H
#define GPIOWDTWINDOW_H

#include <QWidget>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QTimer>
#include <QElapsedTimer>

#include "gpiowdtbackend.h"

class QGroupBox;

class GpioWdtWindow : public QWidget
{
    Q_OBJECT
public:
    explicit GpioWdtWindow(QWidget *parent = nullptr);
    ~GpioWdtWindow();

private slots:
    // GPIO
    void onOutButtonClicked();
    void updateInputs();
    void onPowerButtonClicked();

    // WDT
    void onSetTimeoutClicked();
    void onStartWdtClicked();
    void onStopWdtClicked();
    void onFeedDogClicked();
    void updateWdtStatus();

private:
    // ==== GPIO ====
    void setupUi();
    void refreshDeviceStatus();
    void setupBoardProfileSelector();
    void applyBoardProfileSelection(int profileIndex);
    void refreshBackendUi();
    void refreshPowerStatus();
    void initOutputs();
    bool setGpioLevel(int pinIndex, bool high);
    int  getGpioLevel(int pinIndex);

    static const int MAX_GPIO = 8;
    static const int MAX_POWER = 4;
    std::unique_ptr<GpioWdtBackend> backend;
    QTimer *pollTimer = nullptr;

    QPushButton *btnOut[MAX_GPIO] = {nullptr};
    QLabel      *lblIn[MAX_GPIO] = {nullptr};
    QLabel      *lblOutName[4] = {nullptr, nullptr, nullptr, nullptr};
    QLabel      *lblInName[4] = {nullptr, nullptr, nullptr, nullptr};
    QLabel      *gpioStatusLabel = nullptr;
    QGroupBox   *gpioGroup = nullptr;

    // ==== 12V 电源 ====
    QPushButton *btnPowerOn[MAX_POWER] = {nullptr, nullptr, nullptr, nullptr};
    QPushButton *btnPowerOff[MAX_POWER] = {nullptr, nullptr, nullptr, nullptr};
    QLabel      *lblPowerName[MAX_POWER] = {nullptr, nullptr, nullptr, nullptr};
    QLabel      *lblPowerState[MAX_POWER] = {nullptr, nullptr, nullptr, nullptr};
    QLabel      *powerStatusLabel = nullptr;
    QGroupBox   *powerGroup = nullptr;

    // ==== WDT ====
    int  getWdtTimeout();
    bool setWdtTimeout(int seconds);
    bool startWdt();
    bool stopWdt();
    bool feedDog();

    QTimer *wdtTimer = nullptr;
    QElapsedTimer lastFeedTime;

    int currentTimeout = 60;
    bool watchdogStarted = false;

    QSpinBox   *timeoutSpinBox = nullptr;
    QPushButton *btnSetTimeout = nullptr;
    QPushButton *btnStartWdt   = nullptr;
    QPushButton *btnStopWdt    = nullptr;
    QPushButton *btnFeedDog    = nullptr;
    QCheckBox   *autoFeedCheck = nullptr;
    QLabel      *wdtStatusLabel = nullptr;
    QComboBox   *boardProfileCombo = nullptr;
    QGroupBox   *wdtGroup = nullptr;
};

#endif // GPIOWDTWINDOW_H
