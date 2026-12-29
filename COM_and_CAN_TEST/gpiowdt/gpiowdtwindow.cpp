#include "gpiowdtwindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QFrame>
#include <QFont>
#include <QDebug>

// GPIO 引脚映射 (0~7 对应驱动中的 GPIO1~GPIO8)
// 输出引脚: 索引 1,3,5,7 -> GPIO2, GPIO4, GPIO6, GPIO8
// 输入引脚: 索引 0,2,4,6 -> GPIO1, GPIO3, GPIO5, GPIO7
static const int OUTPUT_PINS[] = {1, 3, 5, 7};
static const int INPUT_PINS[]  = {0, 2, 4, 6};

// ======================================================================
// 构造函数
// ======================================================================
GpioWdtWindow::GpioWdtWindow(QWidget *parent)
    : QWidget(parent)
    , backend(createGpioWdtBackend())
{
    setupUi();
    setupBoardProfileSelector();

    QString errorMessage;
    if (!backend->initialize(&errorMessage)) {
        qWarning() << "Hardware backend initialization failed:" << errorMessage;
    }
    refreshBackendUi();

    // 定时轮询 GPIO 输入状态
    pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &GpioWdtWindow::updateInputs);
    pollTimer->start(200);

    // 看门狗状态更新定时器 (1 秒)
    wdtTimer = new QTimer(this);
    connect(wdtTimer, &QTimer::timeout, this, &GpioWdtWindow::updateWdtStatus);
    wdtTimer->start(1000);

#ifdef Q_OS_WIN
    resize(700, 520);
#else
    resize(650, 450);
#endif
}

GpioWdtWindow::~GpioWdtWindow()
{
    backend->shutdown();
}

// ======================================================================
// UI 布局
// ======================================================================
void GpioWdtWindow::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 10);
    mainLayout->setSpacing(15);

#ifdef Q_OS_WIN
    QGroupBox *profileGroup = new QGroupBox("Windows 主板配置", this);
    QHBoxLayout *profileLayout = new QHBoxLayout(profileGroup);
    profileLayout->addWidget(new QLabel("主板型号:", this));
    boardProfileCombo = new QComboBox(profileGroup);
    boardProfileCombo->addItems(availableGpioBoardProfiles());
    boardProfileCombo->setCurrentIndex(defaultGpioBoardProfileIndex());
    profileLayout->addWidget(boardProfileCombo, 1);
    mainLayout->addWidget(profileGroup);
#endif

    // ================== GPIO 组 ==================
    gpioGroup = new QGroupBox("GPIO 控制", this);
    QVBoxLayout *gpioMainLayout = new QVBoxLayout(gpioGroup);

    QGridLayout *gpioGrid = new QGridLayout();
    gpioGrid->setHorizontalSpacing(40);

    gpioGrid->addWidget(new QLabel("<b>输出 (DO)</b>"), 0, 0, 1, 2, Qt::AlignCenter);
    gpioGrid->addWidget(new QLabel("<b>输入 (DI)</b>"), 0, 2, 1, 2, Qt::AlignCenter);

    // 输出按钮 (对应 GPIO2,4,6,8)
    for (int i = 0; i < 4; ++i) {
        int pinIndex = OUTPUT_PINS[i];
        QString label = QString("OUT%1 (%2)")
                .arg(i + 1)
                .arg(backend->gpioPinDisplayName(pinIndex));
        lblOutName[i] = new QLabel(label);
        gpioGrid->addWidget(lblOutName[i], i+1, 0);

        QPushButton *btn = new QPushButton("-", this);
        btn->setFixedSize(100, 32);
        btn->setProperty("gpio_index", pinIndex);
        btn->setStyleSheet(
            "QPushButton { background-color: #dcdcdc; border: 1px solid #8f8f91; font-size: 14px; }"
            "QPushButton:pressed { background-color: #a0a0a0; }"
            );
        connect(btn, &QPushButton::clicked, this, &GpioWdtWindow::onOutButtonClicked);
        gpioGrid->addWidget(btn, i+1, 1);
        btnOut[i] = btn;
    }

    // 输入标签 (对应 GPIO1,3,5,7)
    for (int i = 0; i < 4; ++i) {
        int pinIndex = INPUT_PINS[i];
        QString label = QString("IN%1 (%2)")
                .arg(i + 1)
                .arg(backend->gpioPinDisplayName(pinIndex));
        lblInName[i] = new QLabel(label);
        gpioGrid->addWidget(lblInName[i], i+1, 2);

        QLabel *lbl = new QLabel("-", this);
        lbl->setFixedSize(80, 32);
        lbl->setAlignment(Qt::AlignCenter);
        lbl->setStyleSheet(
            "background-color: #e0e0e0; border-radius: 4px; font-size: 14px;"
            );
        gpioGrid->addWidget(lbl, i+1, 3);
        lblIn[i] = lbl;
    }

    gpioMainLayout->addLayout(gpioGrid);

    gpioStatusLabel = new QLabel("GPIO 设备状态: 就绪", this);
    gpioStatusLabel->setStyleSheet("color: #333; padding: 2px;");
    gpioMainLayout->addWidget(gpioStatusLabel);

    mainLayout->addWidget(gpioGroup);
    gpioGroup->setVisible(backend->supportsGpio());

    // ================== SD64122 12V 电源组 ==================
    powerGroup = new QGroupBox("12V 电源控制", this);
    QGridLayout *powerGrid = new QGridLayout(powerGroup);
    powerGrid->setHorizontalSpacing(12);

    for (int i = 0; i < MAX_POWER; ++i) {
        lblPowerName[i] = new QLabel(QStringLiteral("电源通道"), powerGroup);
        lblPowerState[i] = new QLabel(QStringLiteral("--"), powerGroup);
        lblPowerState[i]->setAlignment(Qt::AlignCenter);
        lblPowerState[i]->setMinimumWidth(96);
        lblPowerState[i]->setStyleSheet(
                    "background-color: #e0e0e0; border-radius: 4px; padding: 4px;");

        btnPowerOn[i] = new QPushButton(QStringLiteral("开启"), powerGroup);
        btnPowerOff[i] = new QPushButton(QStringLiteral("关闭"), powerGroup);
        btnPowerOn[i]->setProperty("power_index", i);
        btnPowerOn[i]->setProperty("power_on", true);
        btnPowerOff[i]->setProperty("power_index", i);
        btnPowerOff[i]->setProperty("power_on", false);
        connect(btnPowerOn[i], &QPushButton::clicked,
                this, &GpioWdtWindow::onPowerButtonClicked);
        connect(btnPowerOff[i], &QPushButton::clicked,
                this, &GpioWdtWindow::onPowerButtonClicked);

        powerGrid->addWidget(lblPowerName[i], i, 0);
        powerGrid->addWidget(lblPowerState[i], i, 1);
        powerGrid->addWidget(btnPowerOn[i], i, 2);
        powerGrid->addWidget(btnPowerOff[i], i, 3);
    }

    powerStatusLabel = new QLabel(QStringLiteral("12V 电源状态: 未初始化"), powerGroup);
    powerGrid->addWidget(powerStatusLabel, MAX_POWER, 0, 1, 4);
    mainLayout->addWidget(powerGroup);
    powerGroup->setVisible(backend->supportsPowerControl());

    // ================== 看门狗组 ==================
    wdtGroup = new QGroupBox("看门狗控制", this);
    QVBoxLayout *wdtLayout = new QVBoxLayout(wdtGroup);

    QHBoxLayout *timeoutRow = new QHBoxLayout();
    timeoutRow->addWidget(new QLabel("超时时间 (秒):", this));
    timeoutSpinBox = new QSpinBox(this);
    const int maxTimeout = qMax(10, backend->maxWatchdogTimeout());
    timeoutSpinBox->setRange(10, maxTimeout);
    timeoutSpinBox->setValue(qMin(60, maxTimeout));
    timeoutRow->addWidget(timeoutSpinBox);

    btnSetTimeout = new QPushButton("设置", this);
    btnSetTimeout->setFixedWidth(80);
    connect(btnSetTimeout, &QPushButton::clicked, this, &GpioWdtWindow::onSetTimeoutClicked);
    timeoutRow->addWidget(btnSetTimeout);
    timeoutRow->addStretch();
    wdtLayout->addLayout(timeoutRow);

    QHBoxLayout *ctrlRow = new QHBoxLayout();
    btnStartWdt = new QPushButton("启动看门狗", this);
    btnStopWdt  = new QPushButton("停止看门狗", this);
    btnFeedDog  = new QPushButton("手动喂狗", this);

    btnStartWdt->setFixedSize(120, 32);
    btnStopWdt->setFixedSize(120, 32);
    btnFeedDog->setFixedSize(120, 32);

    connect(btnStartWdt, &QPushButton::clicked, this, &GpioWdtWindow::onStartWdtClicked);
    connect(btnStopWdt,  &QPushButton::clicked, this, &GpioWdtWindow::onStopWdtClicked);
    connect(btnFeedDog,  &QPushButton::clicked, this, &GpioWdtWindow::onFeedDogClicked);

    ctrlRow->addWidget(btnStartWdt);
    ctrlRow->addWidget(btnStopWdt);
    ctrlRow->addWidget(btnFeedDog);
    ctrlRow->addStretch();

    autoFeedCheck = new QCheckBox("自动喂狗 (超时/2)", this);
    ctrlRow->addWidget(autoFeedCheck);

    wdtLayout->addLayout(ctrlRow);

    wdtStatusLabel = new QLabel("看门狗状态: 未启动", this);
    wdtStatusLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    wdtStatusLabel->setStyleSheet("padding: 4px; background: #f0f0f0; font-weight: bold;");
    wdtLayout->addWidget(wdtStatusLabel);

    mainLayout->addWidget(wdtGroup);
    wdtGroup->setVisible(backend->supportsWatchdog());

    QFrame *line = new QFrame(this);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    mainLayout->addWidget(line);
}

// ======================================================================
// 平台后端与设备状态
// ======================================================================
void GpioWdtWindow::setupBoardProfileSelector()
{
#ifdef Q_OS_WIN
    if (!boardProfileCombo) {
        return;
    }

    connect(boardProfileCombo,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            [this](int profileIndex) {
        applyBoardProfileSelection(profileIndex);
    });
#endif
}

void GpioWdtWindow::applyBoardProfileSelection(int profileIndex)
{
#ifdef Q_OS_WIN
    std::unique_ptr<GpioWdtBackend> selected =
            createGpioWdtBackendForProfile(profileIndex);
    if (!selected) {
        gpioStatusLabel->setStyleSheet("color: red;");
        gpioStatusLabel->setText("切换主板配置失败");
        return;
    }

    watchdogStarted = false;
    backend->shutdown();
    backend = std::move(selected);

    QString errorMessage;
    if (!backend->initialize(&errorMessage)) {
        qWarning() << "Hardware backend reinitialization failed:" << errorMessage;
    }
    refreshBackendUi();
#else
    Q_UNUSED(profileIndex);
#endif
}

void GpioWdtWindow::refreshBackendUi()
{
    if (!backend->supportsGpio() && backend->supportsPowerControl()) {
        setWindowTitle(QStringLiteral("SD64122 12V 电源控制"));
    } else {
        setWindowTitle(backend->supportsWatchdog()
                       ? QStringLiteral("GPIO 与看门狗控制")
                       : QStringLiteral("U4282 GPIO 控制"));
    }

    if (gpioGroup) {
        gpioGroup->setVisible(backend->supportsGpio());
    }

    for (int i = 0; i < 4; ++i) {
        if (lblOutName[i]) {
            lblOutName[i]->setText(
                        QString("OUT%1 (%2)")
                        .arg(i + 1)
                        .arg(backend->gpioPinDisplayName(OUTPUT_PINS[i])));
        }
        if (lblInName[i]) {
            lblInName[i]->setText(
                        QString("IN%1 (%2)")
                        .arg(i + 1)
                        .arg(backend->gpioPinDisplayName(INPUT_PINS[i])));
        }
        if (lblIn[i]) {
            lblIn[i]->setText("-");
            lblIn[i]->setStyleSheet(
                        "background-color: #e0e0e0; border-radius: 4px; font-size: 14px;");
        }
    }

    if (powerGroup) {
        const bool supportsPower = backend->supportsPowerControl();
        const int powerCount = supportsPower
                ? qBound(0, backend->powerControlCount(), MAX_POWER)
                : 0;
        powerGroup->setVisible(supportsPower);
        for (int i = 0; i < MAX_POWER; ++i) {
            const bool visible = i < powerCount;
            lblPowerName[i]->setVisible(visible);
            lblPowerState[i]->setVisible(visible);
            btnPowerOn[i]->setVisible(visible);
            btnPowerOff[i]->setVisible(visible);
            if (visible) {
                lblPowerName[i]->setText(backend->powerControlName(i));
            }
        }
    }

    if (wdtGroup) {
        const bool supportsWatchdog = backend->supportsWatchdog();
        wdtGroup->setVisible(supportsWatchdog);
        if (supportsWatchdog && timeoutSpinBox) {
            const int maxTimeout = qMax(10, backend->maxWatchdogTimeout());
            timeoutSpinBox->setRange(10, maxTimeout);
            currentTimeout = backend->watchdogTimeout();
            if (currentTimeout <= 0) {
                currentTimeout = qMin(60, maxTimeout);
            }
            timeoutSpinBox->setValue(qBound(10, currentTimeout, maxTimeout));
        }
    }

    refreshDeviceStatus();
    refreshPowerStatus();
    initOutputs();
}

void GpioWdtWindow::refreshDeviceStatus()
{
    if (backend->isGpioReady()) {
        gpioStatusLabel->setStyleSheet("color: green;");
    } else {
        gpioStatusLabel->setStyleSheet("color: red;");
    }
    gpioStatusLabel->setText(backend->gpioStatusText());

    if (powerStatusLabel && backend->supportsPowerControl()) {
        powerStatusLabel->setStyleSheet(backend->isGpioReady()
                                        ? QStringLiteral("color: green;")
                                        : QStringLiteral("color: red;"));
        powerStatusLabel->setText(backend->gpioStatusText());
    }

    if (!wdtStatusLabel || !backend->supportsWatchdog()) {
        return;
    }

    if (backend->isWatchdogReady()) {
        wdtStatusLabel->setStyleSheet(
                    "padding: 4px; background: #f0f0f0; font-weight: bold;");
    } else {
        wdtStatusLabel->setStyleSheet(
                    "color: red; background: #ffcccc; font-weight: bold;");
    }
    wdtStatusLabel->setText(backend->watchdogStatusText());
}

void GpioWdtWindow::initOutputs()
{
    for (int i = 0; i < 4; ++i) {
        const int pinIndex = OUTPUT_PINS[i];
        const int level = getGpioLevel(pinIndex);
        if (level >= 0) {
            btnOut[i]->setText(level ? "1 (高)" : "0 (低)");
        } else {
            btnOut[i]->setText("-");
        }
    }
}

bool GpioWdtWindow::setGpioLevel(int pinIndex, bool high)
{
    return backend->setGpioLevel(pinIndex, high);
}

int GpioWdtWindow::getGpioLevel(int pinIndex)
{
    return backend->getGpioLevel(pinIndex);
}

// ======================================================================
// GPIO UI 槽函数
// ======================================================================
void GpioWdtWindow::onOutButtonClicked()
{
    QPushButton *btn = qobject_cast<QPushButton*>(sender());
    if (!btn) return;
    int pinIndex = btn->property("gpio_index").toInt();

    int curLevel = getGpioLevel(pinIndex);
    if (curLevel < 0) {
        gpioStatusLabel->setStyleSheet("color: red;");
        gpioStatusLabel->setText("读取 GPIO 电平失败");
        return;
    }

    bool setHigh = (curLevel == 0);
    if (!setGpioLevel(pinIndex, setHigh)) {
        gpioStatusLabel->setStyleSheet("color: red;");
        gpioStatusLabel->setText("设置 GPIO 电平失败");
        return;
    }

    btn->setText(setHigh ? "1 (高)" : "0 (低)");
    gpioStatusLabel->setStyleSheet("color: green;");
    gpioStatusLabel->setText(QString("已设置 %1 为 %2")
                                 .arg(backend->gpioPinDisplayName(pinIndex),
                                      setHigh ? "高" : "低"));
}

void GpioWdtWindow::refreshPowerStatus()
{
    if (!backend->supportsPowerControl()) {
        return;
    }

    const int powerCount = qBound(0, backend->powerControlCount(), MAX_POWER);
    const bool ready = backend->isGpioReady();
    for (int i = 0; i < powerCount; ++i) {
        if (!ready) {
            lblPowerState[i]->setText(QStringLiteral("--"));
            lblPowerState[i]->setStyleSheet(
                        "background-color: #e0e0e0; border-radius: 4px; padding: 4px;");
            continue;
        }

        const bool on = backend->getPowerState(i);
        lblPowerState[i]->setText(on
                                  ? QStringLiteral("\u25CF 已开启")
                                  : QStringLiteral("\u25CB 已关闭"));
        lblPowerState[i]->setStyleSheet(
                    on
                    ? QStringLiteral("color: #1a7f37; background-color: #dff5e1;"
                                     " border-radius: 4px; padding: 4px; font-weight: bold;")
                    : QStringLiteral("color: #666; background-color: #e8e8e8;"
                                     " border-radius: 4px; padding: 4px;"));
    }
}

void GpioWdtWindow::onPowerButtonClicked()
{
    QPushButton *button = qobject_cast<QPushButton *>(sender());
    if (!button) {
        return;
    }

    const int index = button->property("power_index").toInt();
    const bool on = button->property("power_on").toBool();
    if (!backend->supportsPowerControl() || !backend->isGpioReady()) {
        powerStatusLabel->setStyleSheet(QStringLiteral("color: red;"));
        powerStatusLabel->setText(QStringLiteral("12V 驱动未就绪，无法操作"));
        return;
    }

    const QString channel = backend->powerControlName(index);
    if (!backend->setPowerState(index, on)) {
        powerStatusLabel->setStyleSheet(QStringLiteral("color: red;"));
        powerStatusLabel->setText(
                    QStringLiteral("%1 %2失败：端口 0xA06 写入或回读不一致")
                    .arg(channel, on ? QStringLiteral("开启")
                                     : QStringLiteral("关闭")));
        refreshPowerStatus();
        return;
    }

    powerStatusLabel->setStyleSheet(QStringLiteral("color: green;"));
    powerStatusLabel->setText(
                QStringLiteral("%1 已%2")
                .arg(channel, on ? QStringLiteral("开启")
                                 : QStringLiteral("关闭")));
    refreshPowerStatus();
}

void GpioWdtWindow::updateInputs()
{
    if (backend->supportsGpio() && backend->isGpioReady()) {
        for (int i = 0; i < 4; ++i) {
            int pinIndex = INPUT_PINS[i];
            int level = getGpioLevel(pinIndex);
            if (level >= 0) {
                lblIn[i]->setText(level ? "1" : "0");
                lblIn[i]->setStyleSheet("background-color: #ccffcc; border-radius: 4px;");
            }
        }
    }
    refreshPowerStatus();
}

// ======================================================================
// 看门狗设备操作
// ======================================================================
int GpioWdtWindow::getWdtTimeout()
{
    return backend->watchdogTimeout();
}

bool GpioWdtWindow::setWdtTimeout(int seconds)
{
    if (!backend->setWatchdogTimeout(seconds)) {
        return false;
    }
    currentTimeout = backend->watchdogTimeout();
    return true;
}

bool GpioWdtWindow::startWdt()
{
    if (!backend->setWatchdogTimeout(timeoutSpinBox->value())) {
        return false;
    }
    currentTimeout = backend->watchdogTimeout();
    if (!backend->startWatchdog()) {
        return false;
    }
    watchdogStarted = true;
    lastFeedTime.start();
    return true;
}

bool GpioWdtWindow::stopWdt()
{
    if (!backend->stopWatchdog()) {
        return false;
    }
    watchdogStarted = false;
    return true;
}

bool GpioWdtWindow::feedDog()
{
    if (!backend->feedWatchdog()) {
        return false;
    }
    lastFeedTime.restart();
    return true;
}

// ======================================================================
// 看门狗 UI 槽函数
// ======================================================================
void GpioWdtWindow::onSetTimeoutClicked()
{
    int newTimeout = timeoutSpinBox->value();
    if (setWdtTimeout(newTimeout)) {
        wdtStatusLabel->setStyleSheet("color: green; background: #ccffcc; font-weight: bold;");
        wdtStatusLabel->setText(QString("超时已设为 %1 秒").arg(newTimeout));
    } else {
        wdtStatusLabel->setStyleSheet("color: red; background: #ffcccc; font-weight: bold;");
        wdtStatusLabel->setText(backend->watchdogStatusText());
    }
}

void GpioWdtWindow::onStartWdtClicked()
{
    if (startWdt()) {
        feedDog();
        wdtStatusLabel->setStyleSheet("color: green; background: #ccffcc; font-weight: bold;");
        wdtStatusLabel->setText(QString("看门狗已启动，超时 %1 秒").arg(currentTimeout));
    } else {
        wdtStatusLabel->setStyleSheet("color: red; background: #ffcccc; font-weight: bold;");
        wdtStatusLabel->setText(backend->watchdogStatusText());
    }
}

void GpioWdtWindow::onStopWdtClicked()
{
    if (stopWdt()) {
        wdtStatusLabel->setStyleSheet("color: #333; background: #f0f0f0; font-weight: bold;");
        wdtStatusLabel->setText("看门狗已停止");
    } else {
        wdtStatusLabel->setStyleSheet("color: red; background: #ffcccc; font-weight: bold;");
        wdtStatusLabel->setText(backend->watchdogStatusText());
    }
}

void GpioWdtWindow::onFeedDogClicked()
{
    if (feedDog()) {
        wdtStatusLabel->setStyleSheet("color: green; background: #ccffcc; font-weight: bold;");
        wdtStatusLabel->setText(QString("喂狗成功，超时重置为 %1 秒").arg(currentTimeout));
    } else {
        wdtStatusLabel->setStyleSheet("color: red; background: #ffcccc; font-weight: bold;");
        wdtStatusLabel->setText(backend->watchdogStatusText());
    }
}

void GpioWdtWindow::updateWdtStatus()
{
    if (!backend->supportsWatchdog() || !backend->isWatchdogReady()
            || !watchdogStarted || !wdtStatusLabel) {
        return;
    }

    const qint64 elapsed = lastFeedTime.isValid() ? lastFeedTime.elapsed() / 1000 : 0;
    int remaining = currentTimeout - static_cast<int>(elapsed);

    if (autoFeedCheck->isChecked() && remaining < (currentTimeout / 2)) {
        if (feedDog()) {
            remaining = currentTimeout;
        }
    }

    if (remaining <= 0) {
        wdtStatusLabel->setStyleSheet("color: red; background: #ffcccc; font-weight: bold;");
        wdtStatusLabel->setText("[警告] 看门狗超时，系统即将重启");
    } else {
        wdtStatusLabel->setStyleSheet("color: #333; background: #f0f0f0; font-weight: bold;");
        wdtStatusLabel->setText(QString("看门狗运行中，剩余 %1 秒").arg(remaining));
    }
}
