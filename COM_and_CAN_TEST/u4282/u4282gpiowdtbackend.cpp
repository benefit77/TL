#include "u4282gpiowdtbackend.h"
#include "tca9554.h"

U4282GpioWdtBackend::U4282GpioWdtBackend()
    : m_io(nullptr)
    , m_watchdogStatus(QStringLiteral("不可用: U4282 TCA9554 不提供看门狗控制"))
{
}

U4282GpioWdtBackend::~U4282GpioWdtBackend()
{
    shutdown();
}

bool U4282GpioWdtBackend::initialize(QString *errorMessage)
{
    shutdown();

    m_io = new Tca9554(Tca9554::kDefaultAddress);
    QString error;
    if (!m_io->open(&error)) {
        m_gpioStatus = QStringLiteral("不可用: %1").arg(error);
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        delete m_io;
        m_io = nullptr;
        return false;
    }

    if (!m_io->configureDirections(&error)) {
        m_gpioStatus = QStringLiteral("不可用: %1").arg(error);
        if (errorMessage) {
            *errorMessage = m_gpioStatus;
        }
        delete m_io;
        m_io = nullptr;
        return false;
    }

    m_gpioStatus = QStringLiteral(
                "U4282 GPIO 已连接（TCA9554 @ SMBus 0x40）");
    return true;
}

void U4282GpioWdtBackend::shutdown()
{
    if (m_io) {
        m_io->close();
        delete m_io;
        m_io = nullptr;
    }
}

bool U4282GpioWdtBackend::isGpioReady() const
{
    return m_io && m_io->isOpen();
}

bool U4282GpioWdtBackend::isWatchdogReady() const
{
    return false;
}

bool U4282GpioWdtBackend::supportsWatchdog() const
{
    return false;
}

QString U4282GpioWdtBackend::gpioStatusText() const
{
    return m_gpioStatus;
}

QString U4282GpioWdtBackend::watchdogStatusText() const
{
    return m_watchdogStatus;
}

QString U4282GpioWdtBackend::panelTitle() const
{
    return QStringLiteral("U4282 TCA9554 GPIO");
}

QString U4282GpioWdtBackend::gpioPinDisplayName(int pinIndex) const
{
    if (pinIndex < 0 || pinIndex > 7) {
        return QString();
    }
    if ((pinIndex & 1) == 0) {
        const int di = pinIndex / 2;
        return QStringLiteral("DI%1 bit%2")
                .arg(di + 1)
                .arg(Tca9554::diBit(di));
    }

    const int doIndex = (pinIndex - 1) / 2;
    return QStringLiteral("DO%1 bit%2")
            .arg(doIndex + 1)
            .arg(Tca9554::doBit(doIndex));
}

bool U4282GpioWdtBackend::setGpioLevel(int pinIndex, bool high)
{
    if (!isGpioReady() || pinIndex < 0 || pinIndex > 7
            || (pinIndex & 1) == 0) {
        return false;
    }
    return m_io->writeDo((pinIndex - 1) / 2, high ? 1 : 0);
}

int U4282GpioWdtBackend::getGpioLevel(int pinIndex)
{
    if (!isGpioReady() || pinIndex < 0 || pinIndex > 7) {
        return -1;
    }
    if ((pinIndex & 1) == 0) {
        return m_io->readDi(pinIndex / 2);
    }
    return m_io->readDo((pinIndex - 1) / 2);
}

bool U4282GpioWdtBackend::setWatchdogTimeout(int)
{
    return false;
}

int U4282GpioWdtBackend::watchdogTimeout() const
{
    return 0;
}

bool U4282GpioWdtBackend::startWatchdog()
{
    return false;
}

bool U4282GpioWdtBackend::stopWatchdog()
{
    return false;
}

bool U4282GpioWdtBackend::feedWatchdog()
{
    return false;
}

int U4282GpioWdtBackend::maxWatchdogTimeout() const
{
    return 0;
}

QStringList U4282GpioWdtBackend::boardProfiles() const
{
    return QStringList() << u4282GpioBoardProfileName();
}

int U4282GpioWdtBackend::defaultBoardProfile() const
{
    return 0;
}

bool U4282GpioWdtBackend::setBoardProfile(int profileIndex)
{
    return profileIndex == 0;
}

int U4282GpioWdtBackend::boardProfile() const
{
    return 0;
}

std::unique_ptr<GpioWdtBackend> createU4282GpioWdtBackend()
{
    return std::unique_ptr<GpioWdtBackend>(new U4282GpioWdtBackend());
}

QString u4282GpioBoardProfileName()
{
    return QStringLiteral("U4282 (TCA9554 @ 0x40)");
}
