#include "terminalapp.h"

#include "gpiowdt/gpiowdtbackend.h"
#include "libucan2/LibUcan2Loader.h"
#include "cx/ChuangXinCan.h"
#include "zy/ZhiYuanCan.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QList>
#include <QProcess>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QString>
#include <QThread>

#include <cstdint>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

#ifdef Q_OS_WIN
#include <conio.h>
#include <io.h>
#include <windows.h>
#endif

#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace {

constexpr uint32_t kHandshakeRequestId = 0x100;
constexpr uint32_t kHandshakeReplyId = 0x101;
constexpr int kHandshakeRounds = 10;
constexpr int kRoundTimeoutMs = 200;
constexpr int kTotalTimeoutMs = 2000;
constexpr int kDataLength = 8;

void printLine(const QString &text = QString())
{
    const QByteArray bytes = text.toUtf8();
    std::cout << bytes.constData() << '\n';
    std::cout.flush();
}

QString readLine(const QString &prompt)
{
    std::cout << prompt.toUtf8().constData();
    std::cout.flush();

    std::string line;
    if (!std::getline(std::cin, line)) {
        return QStringLiteral("0");
    }
    return QString::fromUtf8(line.c_str()).trimmed();
}

QString readLineWithLiveStatus(const QString &prompt,
                               const std::function<QString()> &statusProvider,
                               int linesAbovePrompt = 1)
{
    linesAbovePrompt = qMax(1, linesAbovePrompt);

#ifdef Q_OS_LINUX
    if (!::isatty(STDIN_FILENO) || !::isatty(STDOUT_FILENO)) {
        return readLine(prompt);
    }

    struct RawTerminal {
        termios original;
        bool active;

        RawTerminal() : active(false)
        {
            if (::tcgetattr(STDIN_FILENO, &original) != 0) {
                return;
            }
            termios raw = original;
            raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
            raw.c_cc[VMIN] = 0;
            raw.c_cc[VTIME] = 0;
            active = (::tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0);
        }

        ~RawTerminal()
        {
            if (active) {
                ::tcsetattr(STDIN_FILENO, TCSANOW, &original);
            }
        }
    } rawMode;

    if (!rawMode.active) {
        return readLine(prompt);
    }

    const QByteArray promptBytes = prompt.toUtf8();
    std::cout << promptBytes.constData() << std::flush;

    QString input;
    QString lastStatus = statusProvider();
    QElapsedTimer updateTimer;
    updateTimer.start();

    while (true) {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(STDIN_FILENO, &readSet);
        timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 50 * 1000;

        const int selected = ::select(STDIN_FILENO + 1,
                                      &readSet, nullptr, nullptr, &timeout);
        if (selected > 0 && FD_ISSET(STDIN_FILENO, &readSet)) {
            char characters[32];
            const ssize_t count = ::read(STDIN_FILENO,
                                         characters,
                                         sizeof(characters));
            for (ssize_t i = 0; i < count; ++i) {
                const unsigned char character =
                        static_cast<unsigned char>(characters[i]);
                if (character == '\r' || character == '\n') {
                    std::cout << '\n' << std::flush;
                    return input.trimmed();
                }
                if (character == 127 || character == 8) {
                    if (!input.isEmpty()) {
                        input.chop(1);
                        std::cout << "\b \b" << std::flush;
                    }
                    continue;
                }
                if (character >= 32 && character <= 126) {
                    input.append(static_cast<char>(character));
                    std::cout << static_cast<char>(character) << std::flush;
                }
            }
        }

        if (updateTimer.elapsed() >= 200) {
            updateTimer.restart();
            const QString currentStatus = statusProvider();
            if (currentStatus != lastStatus) {
                const QByteArray statusBytes = currentStatus.toUtf8();
                const QByteArray inputBytes = input.toUtf8();
                const QString moveUp = QStringLiteral("\033[%1A\r\033[2K")
                        .arg(linesAbovePrompt);
                const QString moveDown = QStringLiteral("\033[%1B\r\033[2K")
                        .arg(linesAbovePrompt);
                const QByteArray moveUpBytes = moveUp.toLatin1();
                const QByteArray moveDownBytes = moveDown.toLatin1();
                std::cout << moveUpBytes.constData()
                          << statusBytes.constData()
                          << moveDownBytes.constData()
                          << promptBytes.constData()
                          << inputBytes.constData()
                          << std::flush;
                lastStatus = currentStatus;
            }
        }
    }
#elif defined(Q_OS_WIN)
    if (!_isatty(_fileno(stdin)) || !_isatty(_fileno(stdout))) {
        return readLine(prompt);
    }

    const QByteArray promptBytes = prompt.toUtf8();
    std::cout << promptBytes.constData() << std::flush;

    QString input;
    QString lastStatus = statusProvider();
    QElapsedTimer updateTimer;
    updateTimer.start();

    while (true) {
        if (_kbhit()) {
            const int key = _getch();
            if (key == 0 || key == 224) {
                _getch();
                continue;
            }
            if (key == '\r' || key == '\n') {
                std::cout << '\n' << std::flush;
                return input.trimmed();
            }
            if (key == 8) {
                if (!input.isEmpty()) {
                    input.chop(1);
                    std::cout << "\b \b" << std::flush;
                }
                continue;
            }
            if (key >= 32 && key <= 126) {
                input.append(static_cast<char>(key));
                std::cout << static_cast<char>(key) << std::flush;
            }
        }

        if (updateTimer.elapsed() >= 200) {
            updateTimer.restart();
            const QString currentStatus = statusProvider();
            if (currentStatus != lastStatus) {
                CONSOLE_SCREEN_BUFFER_INFO info;
                HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
                if (GetConsoleScreenBufferInfo(output, &info)
                        && info.dwCursorPosition.Y >= linesAbovePrompt) {
                    const COORD promptPosition = info.dwCursorPosition;
                    COORD statusPosition;
                    statusPosition.X = 0;
                    statusPosition.Y =
                            promptPosition.Y - static_cast<SHORT>(linesAbovePrompt);
                    SetConsoleCursorPosition(output, statusPosition);

                    const std::string clearLine(120, ' ');
                    std::cout << clearLine
                              << '\r'
                              << currentStatus.toUtf8().constData()
                              << std::flush;
                    SetConsoleCursorPosition(output, promptPosition);
                }
                lastStatus = currentStatus;
            }
        }
        Sleep(20);
    }
#else
    Q_UNUSED(statusProvider);
    Q_UNUSED(linesAbovePrompt);
    return readLine(prompt);
#endif
}

void printSeparator()
{
    printLine(QStringLiteral("------------------------------------------------------------"));
}

QString portDisplayName(const QSerialPortInfo &info)
{
#ifdef Q_OS_WIN
    return info.portName();
#else
    return info.systemLocation();
#endif
}

struct SerialPortEntry {
    QString name;
    QString description;
};

class TerminalCanService
{
public:
    enum Transport {
        SocketCan,
        TlCanFd,
        ChuangXin,
        ZhiYuan
    };

    struct Channel {
        QString name;
        Transport transport;
        unsigned int deviceIndex;
        unsigned int channelIndex;
        QString detail;
    };

    TerminalCanService()
        : m_cx(nullptr)
        , m_zy(nullptr)
        , m_tlInitialized(false)
    {
    }

    ~TerminalCanService()
    {
        shutdown();
    }

    void shutdown()
    {
        if (m_cx) {
            for (unsigned int index : m_cxOpened) {
                m_cx->closeDevice(m_cxType, index);
            }
            delete m_cx;
            m_cx = nullptr;
        }
        m_cxOpened.clear();

        if (m_zy) {
            for (unsigned int index : m_zyOpened) {
                m_zy->closeDevice(m_zyType, index);
            }
            delete m_zy;
            m_zy = nullptr;
        }
        m_zyOpened.clear();

        if (m_tlInitialized) {
            LibUcan2Loader::Deinit();
            m_tlInitialized = false;
        }
        LibUcan2Loader::unload();
        m_channels.clear();
    }

    bool scan()
    {
        shutdown();

#ifdef Q_OS_LINUX
        QDir netDir(QStringLiteral("/sys/class/net"));
        if (netDir.exists()) {
            const QStringList interfaces = netDir.entryList(
                        QStringList() << QStringLiteral("can*")
                                      << QStringLiteral("vcan*"),
                        QDir::Dirs | QDir::NoDotAndDotDot,
                        QDir::Name);
            for (const QString &name : interfaces) {
                Channel channel;
                channel.name = name;
                channel.transport = SocketCan;
                channel.deviceIndex = 0;
                channel.channelIndex = 0;
                channel.detail = QStringLiteral("SocketCAN");
                m_channels.append(channel);
            }
        }
#endif

        if (!m_channels.isEmpty()) {
            return true;
        }

        scanTlCanFd();
        if (!m_channels.isEmpty()) {
            numberHardwareChannels();
            return true;
        }

        scanChuangXin();
        if (!m_channels.isEmpty()) {
            numberHardwareChannels();
            return true;
        }

        scanZhiYuan();
        if (!m_channels.isEmpty()) {
            numberHardwareChannels();
            return true;
        }

        return false;
    }

    const QList<Channel> &channels() const
    {
        return m_channels;
    }

    bool testChannel(const Channel &channel, QString *errorMessage = nullptr)
    {
        if (channel.transport == SocketCan) {
            return testSocketCan(channel.name, errorMessage);
        }
        return testHardware(channel, errorMessage);
    }

private:
    void numberHardwareChannels()
    {
        int number = 1;
        for (Channel &channel : m_channels) {
            channel.name = QStringLiteral("CAN%1").arg(number++);
        }
    }

    QList<unsigned int> candidateDeviceIndexes(unsigned int foundCount) const
    {
        QList<unsigned int> result;
        const unsigned int maxDevices = 16;
        if (foundCount > 0) {
            for (unsigned int i = 0; i < qMin(foundCount, maxDevices); ++i) {
                result.append(i);
            }
        } else {
            for (unsigned int i = 0; i < maxDevices; ++i) {
                result.append(i);
            }
        }
        return result;
    }

    void scanTlCanFd()
    {
        if (!LibUcan2Loader::load()) {
            return;
        }
        if (!LibUcan2Loader::Init()) {
            LibUcan2Loader::unload();
            return;
        }

        m_tlInitialized = true;
        for (unsigned int channel = 1; channel <= 32; ++channel) {
            LibUcan2Loader::EndisChannel(static_cast<uint8_t>(channel), false);
            if (!LibUcan2Loader::InitChannel(static_cast<uint8_t>(channel),
                                             true,
                                             g_canNominalBaud,
                                             g_canDataBaud)) {
                continue;
            }
            if (!LibUcan2Loader::EndisChannel(static_cast<uint8_t>(channel), true)) {
                continue;
            }

            Channel canChannel;
            canChannel.transport = TlCanFd;
            canChannel.deviceIndex = (channel - 1) / 2;
            canChannel.channelIndex = channel;
            canChannel.detail = QStringLiteral("TL-MCANFD");
            m_channels.append(canChannel);
        }

        if (m_channels.isEmpty()) {
            LibUcan2Loader::Deinit();
            m_tlInitialized = false;
            LibUcan2Loader::unload();
        }
    }

    void scanChuangXin()
    {
        m_cx = new ChuangXinCanAdapter();
        if (!m_cx->load()) {
            delete m_cx;
            m_cx = nullptr;
            return;
        }

        QList<ChuangXin::VCI_BOARD_INFO> boardInfos;
        const unsigned int foundCount = m_cx->findUsbDevices(boardInfos);
        const QList<unsigned int> candidates = candidateDeviceIndexes(foundCount);
        const bool probing = (foundCount == 0);

        for (unsigned int deviceIndex : candidates) {
            if (!m_cx->openDevice(m_cxType, deviceIndex)) {
                if (probing) {
                    break;
                }
                continue;
            }

            ChuangXin::VCI_BOARD_INFO boardInfo = {};
            unsigned int channelCount = 2;
            if (m_cx->readBoardInfo(m_cxType, deviceIndex, &boardInfo)
                    && boardInfo.can_Num > 0) {
                channelCount = qMin<unsigned int>(boardInfo.can_Num, 8);
            }

            bool foundChannel = false;
            for (unsigned int canIndex = 0; canIndex < channelCount; ++canIndex) {
                if (!m_cx->initCAN(m_cxType, deviceIndex, canIndex,
                                   g_canNominalBaud / 1000)
                        || !m_cx->startCAN(m_cxType, deviceIndex, canIndex)) {
                    continue;
                }

                Channel canChannel;
                canChannel.transport = ChuangXin;
                canChannel.deviceIndex = deviceIndex;
                canChannel.channelIndex = canIndex;
                canChannel.detail = QStringLiteral(
                            "CX_USBCAN DeviceInd=%1 CANInd=%2")
                        .arg(deviceIndex).arg(canIndex);
                m_channels.append(canChannel);
                foundChannel = true;
            }

            if (foundChannel) {
                m_cxOpened.append(deviceIndex);
            } else {
                m_cx->closeDevice(m_cxType, deviceIndex);
            }
        }

        if (m_channels.isEmpty()) {
            delete m_cx;
            m_cx = nullptr;
        }
    }

    void scanZhiYuan()
    {
        m_zy = new ZhiYuanCanAdapter();
        if (!m_zy->load()) {
            delete m_zy;
            m_zy = nullptr;
            return;
        }

        QList<ZhiYuan::VCI_BOARD_INFO> boardInfos;
        const unsigned int foundCount = m_zy->findUsbDevices(boardInfos);
        const QList<unsigned int> candidates = candidateDeviceIndexes(foundCount);
        const bool probing = (foundCount == 0);

        for (unsigned int deviceIndex : candidates) {
            if (!m_zy->openDevice(m_zyType, deviceIndex)) {
                if (probing) {
                    break;
                }
                continue;
            }

            ZhiYuan::VCI_BOARD_INFO boardInfo = {};
            unsigned int channelCount = 2;
            if (m_zy->readBoardInfo(m_zyType, deviceIndex, &boardInfo)
                    && boardInfo.can_Num > 0) {
                channelCount = qMin<unsigned int>(boardInfo.can_Num, 8);
            }

            bool foundChannel = false;
            for (unsigned int canIndex = 0; canIndex < channelCount; ++canIndex) {
                if (!m_zy->initCAN(m_zyType, deviceIndex, canIndex,
                                   g_canNominalBaud / 1000)
                        || !m_zy->startCAN(m_zyType, deviceIndex, canIndex)) {
                    continue;
                }

                Channel canChannel;
                canChannel.transport = ZhiYuan;
                canChannel.deviceIndex = deviceIndex;
                canChannel.channelIndex = canIndex;
                canChannel.detail = QStringLiteral(
                            "ZY_USBCAN DeviceInd=%1 CANInd=%2")
                        .arg(deviceIndex).arg(canIndex);
                m_channels.append(canChannel);
                foundChannel = true;
            }

            if (foundChannel) {
                m_zyOpened.append(deviceIndex);
            } else {
                m_zy->closeDevice(m_zyType, deviceIndex);
            }
        }

        if (m_channels.isEmpty()) {
            delete m_zy;
            m_zy = nullptr;
        }
    }

    bool testHardware(const Channel &channel, QString *errorMessage)
    {
        libucan2_CANFrame txFrame = {};
        txFrame.MsgId = kHandshakeRequestId;
        txFrame.IsClassicFrame = true;
        txFrame.UseBRS = false;
        txFrame.IsDataFrame = true;
        txFrame.IsStdId = true;
        txFrame.DataLength = kDataLength;

        auto sendFrame = [&](libucan2_CANFrame *frame) -> bool {
            switch (channel.transport) {
            case TlCanFd:
                return LibUcan2Loader::SendFrame(
                            static_cast<uint8_t>(channel.channelIndex), frame);
            case ChuangXin: {
                if (!m_cx) {
                    return false;
                }
                const QByteArray data(
                            reinterpret_cast<const char *>(frame->Data),
                            frame->DataLength);
                return m_cx->sendFrame(m_cxType,
                                       channel.deviceIndex,
                                       channel.channelIndex,
                                       frame->MsgId,
                                       data,
                                       !frame->IsStdId,
                                       !frame->IsDataFrame);
            }
            case ZhiYuan: {
                if (!m_zy) {
                    return false;
                }
                const QByteArray data(
                            reinterpret_cast<const char *>(frame->Data),
                            frame->DataLength);
                return m_zy->sendFrame(m_zyType,
                                       channel.deviceIndex,
                                       channel.channelIndex,
                                       frame->MsgId,
                                       data,
                                       !frame->IsStdId,
                                       !frame->IsDataFrame);
            }
            case SocketCan:
                return false;
            }
            return false;
        };

        auto receiveFrame = [&](libucan2_CANFrame *frame) -> bool {
            switch (channel.transport) {
            case TlCanFd:
                return LibUcan2Loader::RecvFrame(
                            static_cast<uint8_t>(channel.channelIndex), frame);
            case ChuangXin: {
                if (!m_cx) {
                    return false;
                }
                ChuangXin::VCI_CAN_OBJ received = {};
                const int count = m_cx->receive(m_cxType,
                                                channel.deviceIndex,
                                                channel.channelIndex,
                                                &received,
                                                1,
                                                0);
                if (count <= 0) {
                    return false;
                }
                frame->MsgId = received.ID;
                frame->IsStdId = (received.ExternFlag == 0);
                frame->IsDataFrame = (received.RemoteFlag == 0);
                frame->DataLength = received.DataLen;
                std::memcpy(frame->Data, received.Data, received.DataLen);
                return true;
            }
            case ZhiYuan: {
                if (!m_zy) {
                    return false;
                }
                ZhiYuan::VCI_CAN_OBJ received = {};
                const int count = m_zy->receive(m_zyType,
                                                channel.deviceIndex,
                                                channel.channelIndex,
                                                &received,
                                                1,
                                                0);
                if (count <= 0) {
                    return false;
                }
                frame->MsgId = received.ID;
                frame->IsStdId = (received.ExternFlag == 0);
                frame->IsDataFrame = (received.RemoteFlag == 0);
                frame->DataLength = received.DataLen;
                std::memcpy(frame->Data, received.Data, received.DataLen);
                return true;
            }
            case SocketCan:
                return false;
            }
            return false;
        };

        QElapsedTimer totalTimer;
        totalTimer.start();
        for (int round = 1; round <= kHandshakeRounds; ++round) {
            txFrame.Data[0] = static_cast<unsigned char>(round);
            for (int i = 1; i < kDataLength; ++i) {
                txFrame.Data[i] = static_cast<unsigned char>(0x10 + i);
            }

            if (!sendFrame(&txFrame)) {
                setError(errorMessage,
                         QStringLiteral("第 %1 轮发送失败").arg(round));
                return false;
            }

            bool replyReceived = false;
            QElapsedTimer roundTimer;
            roundTimer.start();
            while (roundTimer.elapsed() < kRoundTimeoutMs) {
                if (totalTimer.elapsed() >= kTotalTimeoutMs) {
                    setError(errorMessage, QStringLiteral("总超时 2 秒"));
                    return false;
                }

                libucan2_CANFrame rxFrame = {};
                if (receiveFrame(&rxFrame)
                        && rxFrame.MsgId == kHandshakeReplyId
                        && rxFrame.DataLength == kDataLength
                        && rxFrame.Data[0] == round) {
                    replyReceived = true;
                    break;
                }
                QThread::msleep(2);
            }

            if (!replyReceived) {
                setError(errorMessage,
                         QStringLiteral("第 %1 轮等待回复超时").arg(round));
                return false;
            }
        }
        return true;
    }

    bool testSocketCan(const QString &interfaceName, QString *errorMessage)
    {
#ifdef Q_OS_LINUX
        configureSocketCan(interfaceName);

        const int socketFd = ::socket(PF_CAN, SOCK_RAW, CAN_RAW);
        if (socketFd < 0) {
            setError(errorMessage, QStringLiteral("创建 SocketCAN 失败"));
            return false;
        }

        struct ifreq interfaceRequest;
        std::memset(&interfaceRequest, 0, sizeof(interfaceRequest));
        const QByteArray interfaceBytes = interfaceName.toLatin1();
        std::strncpy(interfaceRequest.ifr_name,
                     interfaceBytes.constData(),
                     IFNAMSIZ - 1);
        if (::ioctl(socketFd, SIOCGIFINDEX, &interfaceRequest) < 0) {
            setError(errorMessage, QStringLiteral("获取 CAN 接口索引失败"));
            ::close(socketFd);
            return false;
        }

        struct sockaddr_can address;
        std::memset(&address, 0, sizeof(address));
        address.can_family = AF_CAN;
        address.can_ifindex = interfaceRequest.ifr_ifindex;
        if (::bind(socketFd,
                   reinterpret_cast<struct sockaddr *>(&address),
                   sizeof(address)) < 0) {
            setError(errorMessage, QStringLiteral("绑定 SocketCAN 失败"));
            ::close(socketFd);
            return false;
        }

        const int flags = ::fcntl(socketFd, F_GETFL, 0);
        ::fcntl(socketFd, F_SETFL, flags | O_NONBLOCK);

        struct can_frame transmit;
        std::memset(&transmit, 0, sizeof(transmit));
        transmit.can_id = kHandshakeRequestId;
        transmit.can_dlc = kDataLength;

        QElapsedTimer totalTimer;
        totalTimer.start();
        for (int round = 1; round <= kHandshakeRounds; ++round) {
            transmit.data[0] = static_cast<unsigned char>(round);
            for (int i = 1; i < kDataLength; ++i) {
                transmit.data[i] = static_cast<unsigned char>(0x10 + i);
            }

            if (::write(socketFd, &transmit, sizeof(transmit))
                    != static_cast<ssize_t>(sizeof(transmit))) {
                setError(errorMessage,
                         QStringLiteral("第 %1 轮发送失败").arg(round));
                ::close(socketFd);
                return false;
            }

            bool replyReceived = false;
            QElapsedTimer roundTimer;
            roundTimer.start();
            while (roundTimer.elapsed() < kRoundTimeoutMs) {
                if (totalTimer.elapsed() >= kTotalTimeoutMs) {
                    setError(errorMessage, QStringLiteral("总超时 2 秒"));
                    ::close(socketFd);
                    return false;
                }

                struct can_frame received;
                const ssize_t length = ::read(socketFd,
                                              &received,
                                              sizeof(received));
                if (length == static_cast<ssize_t>(sizeof(received))
                        && received.can_id == kHandshakeReplyId
                        && received.can_dlc == kDataLength
                        && received.data[0] == round) {
                    replyReceived = true;
                    break;
                }
                QThread::msleep(2);
            }

            if (!replyReceived) {
                setError(errorMessage,
                         QStringLiteral("第 %1 轮等待回复超时").arg(round));
                ::close(socketFd);
                return false;
            }
        }

        ::close(socketFd);
        return true;
#else
        Q_UNUSED(interfaceName);
        setError(errorMessage, QStringLiteral("SocketCAN 仅支持 Linux"));
        return false;
#endif
    }

    static void configureSocketCan(const QString &interfaceName)
    {
#ifdef Q_OS_LINUX
        const QStringList commandArguments[] = {
            QStringList() << QStringLiteral("link")
                          << QStringLiteral("set")
                          << QStringLiteral("down")
                          << interfaceName,
            QStringList() << QStringLiteral("link")
                          << QStringLiteral("set")
                          << interfaceName
                          << QStringLiteral("type")
                          << QStringLiteral("can")
                          << QStringLiteral("bitrate")
                          << QString::number(g_canNominalBaud),
            QStringList() << QStringLiteral("link")
                          << QStringLiteral("set")
                          << interfaceName
                          << QStringLiteral("up")
        };
        for (const QStringList &arguments : commandArguments) {
            QProcess process;
            process.start(QStringLiteral("ip"), arguments);
            process.waitForFinished(3000);
        }
#else
        Q_UNUSED(interfaceName);
#endif
    }

    static void setError(QString *errorMessage, const QString &message)
    {
        if (errorMessage) {
            *errorMessage = message;
        }
    }

    static const uint32_t g_canNominalBaud = 500000;
    static const uint32_t g_canDataBaud = 2000000;

    QList<Channel> m_channels;
    ChuangXinCanAdapter *m_cx;
    ZhiYuanCanAdapter *m_zy;
    QList<unsigned int> m_cxOpened;
    QList<unsigned int> m_zyOpened;
    unsigned int m_cxType = 4;
    unsigned int m_zyType = 4;
    bool m_tlInitialized;
};

class TerminalSession
{
public:
    explicit TerminalSession(bool gpioEnabled)
        : m_gpioEnabled(gpioEnabled)
        , m_serialTimeoutMs(500)
        , m_canScanned(false)
    {
    }

    ~TerminalSession()
    {
        if (m_gpio) {
            m_gpio->shutdown();
        }
    }

    int run()
    {
        printLine(QStringLiteral("============================================================"));
        printLine(m_gpioEnabled
                  ? QStringLiteral("             COM / CAN / GPIO 测试工具")
                  : QStringLiteral("                  COM / CAN 测试工具"));
        printLine(QStringLiteral("============================================================"));

        while (true) {
            printLine();
            printLine(QStringLiteral("[1] 串口测试"));
            printLine(QStringLiteral("[2] CAN 测试"));
            if (m_gpioEnabled) {
                printLine(QStringLiteral("[3] GPIO 与看门狗"));
            }
            printLine(QStringLiteral("[0] 退出"));
            const QString choice = readLine(QStringLiteral("请选择: "));

            if (choice == QStringLiteral("1")) {
                serialMenu();
            } else if (choice == QStringLiteral("2")) {
                canMenu();
            } else if (choice == QStringLiteral("3") && m_gpioEnabled) {
                gpioMenu();
            } else if (choice == QStringLiteral("0")
                       || choice.compare(QStringLiteral("q"),
                                         Qt::CaseInsensitive) == 0) {
                printLine(QStringLiteral("已退出终端模式。"));
                return 0;
            } else {
                printLine(m_gpioEnabled
                          ? QStringLiteral("无效选项，请输入 0-3。")
                          : QStringLiteral("无效选项，请输入 0-2。"));
            }
        }
    }

private:
    void refreshSerialPorts()
    {
        m_serialPorts.clear();
        const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
        for (const QSerialPortInfo &info : ports) {
            QSerialPort probe;
            probe.setPort(info);
            if (!probe.open(QIODevice::ReadWrite)) {
                continue;
            }

            SerialPortEntry entry;
            entry.name = portDisplayName(info);
            entry.description = info.description();
            m_serialPorts.append(entry);
            probe.close();

            // 界面最多提供 16 个串口位置，TUI 保持一致。
            if (m_serialPorts.size() >= 16) {
                break;
            }
        }
    }

    void printSerialPorts() const
    {
        if (m_serialPorts.isEmpty()) {
            printLine(QStringLiteral("未发现可用串口。"));
            return;
        }
        for (int i = 0; i < m_serialPorts.size(); ++i) {
            const SerialPortEntry &entry = m_serialPorts.at(i);
            QString line = QStringLiteral("[%1] %2").arg(i + 1).arg(entry.name);
            if (!entry.description.isEmpty()) {
                line += QStringLiteral("  (%1)").arg(entry.description);
            }
            printLine(line);
        }
    }

    void serialMenu()
    {
        refreshSerialPorts();

        while (true) {
            printLine();
            printLine(QStringLiteral("串口测试（115200 8-N-1，超时 %1 ms）")
                      .arg(m_serialTimeoutMs));
            printSeparator();
            printSerialPorts();
            printLine(QStringLiteral("[A] 测试全部  [R] 刷新  [T] 修改超时  [0] 返回"));
            const QString choice = readLine(QStringLiteral("请选择串口: "));
            const QString upper = choice.toUpper();

            if (choice == QStringLiteral("0")) {
                return;
            }
            if (upper == QStringLiteral("R")) {
                refreshSerialPorts();
                continue;
            }
            if (upper == QStringLiteral("T")) {
                const QString value = readLine(
                            QStringLiteral("输入超时毫秒（100-5000）: "));
                bool ok = false;
                const int timeout = value.toInt(&ok);
                if (ok && timeout >= 100 && timeout <= 5000) {
                    m_serialTimeoutMs = timeout;
                } else {
                    printLine(QStringLiteral("超时参数无效。"));
                }
                continue;
            }
            if (upper == QStringLiteral("A")) {
                if (m_serialPorts.isEmpty()) {
                    continue;
                }
                for (const SerialPortEntry &entry : m_serialPorts) {
                    testSerial(entry.name);
                }
                continue;
            }

            bool ok = false;
            const int index = choice.toInt(&ok) - 1;
            if (ok && index >= 0 && index < m_serialPorts.size()) {
                testSerial(m_serialPorts.at(index).name);
            } else {
                printLine(QStringLiteral("串口编号无效。"));
            }
        }
    }

    bool waitForToken(QSerialPort &port,
                      QByteArray *buffer,
                      const QByteArray &token,
                      int timeoutMs)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeoutMs) {
            buffer->append(port.readAll());
            if (buffer->contains(token)) {
                buffer->clear();
                return true;
            }
            port.waitForReadyRead(qMin(50, timeoutMs - int(timer.elapsed())));
        }
        buffer->append(port.readAll());
        if (buffer->contains(token)) {
            buffer->clear();
            return true;
        }
        return false;
    }

    bool testSerial(const QString &portName)
    {
        QSerialPort port;
        port.setPortName(portName);
        if (!port.open(QIODevice::ReadWrite)) {
            printLine(QStringLiteral("[ERR] %1: 打开失败 - %2")
                      .arg(portName, port.errorString()));
            return false;
        }

        port.setBaudRate(115200);
        port.setDataBits(QSerialPort::Data8);
        port.setParity(QSerialPort::NoParity);
        port.setStopBits(QSerialPort::OneStop);
        port.setFlowControl(QSerialPort::NoFlowControl);
        port.clear();

        QByteArray buffer;
        const auto finishFailure = [&](const QString &message) {
            printLine(QStringLiteral("[ERR] %1: %2").arg(portName, message));
            port.close();
            return false;
        };

        printLine(QStringLiteral("正在测试 %1 ...").arg(portName));
        if (!waitForToken(port, &buffer, QByteArrayLiteral("ready"),
                          m_serialTimeoutMs)) {
            return finishFailure(QStringLiteral("未收到 ready"));
        }
        printLine(QStringLiteral("  [OK] 收到 ready"));

        port.write("YES\r\n");
        port.waitForBytesWritten(100);
        if (!waitForToken(port, &buffer, QByteArrayLiteral("OK1"),
                          m_serialTimeoutMs)) {
            return finishFailure(QStringLiteral("发送 YES 后未收到 OK1"));
        }
        printLine(QStringLiteral("  [OK] 收到 OK1"));

        port.write("OK2\r\n");
        port.waitForBytesWritten(100);
        if (!waitForToken(port, &buffer, QByteArrayLiteral("OK3"),
                          m_serialTimeoutMs)) {
            return finishFailure(QStringLiteral("发送 OK2 后未收到 OK3"));
        }
        printLine(QStringLiteral("  [OK] 收到 OK3"));
        printLine(QStringLiteral("[OK] %1 测试通过").arg(portName));
        port.close();
        return true;
    }

    void printCanChannels() const
    {
        const QList<TerminalCanService::Channel> &channels = m_can.channels();
        if (channels.isEmpty()) {
            printLine(QStringLiteral("未发现可用 CAN 通道。"));
            return;
        }
        for (int i = 0; i < channels.size(); ++i) {
            const TerminalCanService::Channel &channel = channels.at(i);
            printLine(QStringLiteral("[%1] %2  (%3)")
                      .arg(i + 1)
                      .arg(channel.name, channel.detail));
        }
    }

    void canMenu()
    {
        if (!m_canScanned) {
            m_can.scan();
            m_canScanned = true;
        }

        while (true) {
            printLine();
            printLine(QStringLiteral("CAN 测试（500 kbit/s）"));
            printSeparator();
            printCanChannels();
            printLine(QStringLiteral("[A] 测试全部  [R] 重新探测  [0] 返回"));
            const QString choice = readLine(QStringLiteral("请选择 CAN 通道: "));
            const QString upper = choice.toUpper();

            if (choice == QStringLiteral("0")) {
                return;
            }
            if (upper == QStringLiteral("R")) {
                m_can.scan();
                continue;
            }

            const QList<TerminalCanService::Channel> &channels = m_can.channels();
            if (upper == QStringLiteral("A")) {
                for (const TerminalCanService::Channel &channel : channels) {
                    testCan(channel);
                }
                continue;
            }

            bool ok = false;
            const int index = choice.toInt(&ok) - 1;
            if (ok && index >= 0 && index < channels.size()) {
                testCan(channels.at(index));
            } else {
                printLine(QStringLiteral("CAN 通道编号无效。"));
            }
        }
    }

    void testCan(const TerminalCanService::Channel &channel)
    {
        printLine(QStringLiteral("正在测试 %1 (%2) ...")
                  .arg(channel.name, channel.detail));
        QString errorMessage;
        QElapsedTimer timer;
        timer.start();
        if (m_can.testChannel(channel, &errorMessage)) {
            printLine(QStringLiteral("[OK] %1 握手成功，用时 %2 ms")
                      .arg(channel.name).arg(timer.elapsed()));
        } else {
            printLine(QStringLiteral("[ERR] %1 测试失败: %2")
                      .arg(channel.name, errorMessage));
        }
    }

    void ensureGpioBackend()
    {
        if (m_gpio) {
            return;
        }
        m_gpio = createGpioWdtBackend();
        QString errorMessage;
        m_gpio->initialize(&errorMessage);
    }

    void selectGpioBackendProfile()
    {
        const QStringList profiles = availableGpioBoardProfiles();
        if (profiles.size() <= 1) {
            printLine(QStringLiteral("当前平台没有多个主板/后端可选。"));
            return;
        }

        printLine();
        printLine(QStringLiteral("主板 / GPIO 后端"));
        printSeparator();
        for (int i = 0; i < profiles.size(); ++i) {
            printLine(QStringLiteral("[%1] %2").arg(i + 1).arg(profiles.at(i)));
        }
        printLine(QStringLiteral("[0] 返回"));
        const QString choice = readLine(QStringLiteral("请选择主板/后端: "));
        if (choice == QStringLiteral("0")) {
            return;
        }

        bool ok = false;
        const int index = choice.toInt(&ok) - 1;
        if (!ok || index < 0 || index >= profiles.size()) {
            printLine(QStringLiteral("主板/后端编号无效。"));
            return;
        }

        std::unique_ptr<GpioWdtBackend> selected =
                createGpioWdtBackendForProfile(index);
        if (!selected) {
            printLine(QStringLiteral("[ERR] 创建所选 GPIO 后端失败"));
            return;
        }

        if (m_gpio) {
            m_gpio->shutdown();
        }
        m_gpio = std::move(selected);
        QString errorMessage;
        m_gpio->initialize(&errorMessage);
        printLine(QStringLiteral("[OK] 已选择 %1").arg(profiles.at(index)));
    }

    QString gpioInputStatusText() const
    {
        const auto pinText = [this](int pin) {
            return QStringLiteral("IN%1(%2)")
                    .arg(pin / 2 + 1)
                    .arg(m_gpio->gpioPinDisplayName(pin));
        };
        const auto levelText = [this](int pin) {
            const int level = m_gpio->getGpioLevel(pin);
            return level < 0 ? QStringLiteral("--") : QString::number(level);
        };
        return QStringLiteral(
                    "输入 DI:  %1=%5  %2=%6  %3=%7  %4=%8")
                .arg(pinText(0), pinText(2), pinText(4), pinText(6))
                .arg(levelText(0), levelText(2), levelText(4), levelText(6));
    }

    QString gpioOutputStatusText() const
    {
        const auto pinText = [this](int pin) {
            return QStringLiteral("OUT%1(%2)")
                    .arg((pin + 1) / 2)
                    .arg(m_gpio->gpioPinDisplayName(pin));
        };
        const auto levelText = [this](int pin) {
            const int level = m_gpio->getGpioLevel(pin);
            return level < 0 ? QStringLiteral("--") : QString::number(level);
        };

        return QStringLiteral(
                    "输出 DO:  %1=%5  %2=%6  %3=%7  %4=%8")
                .arg(pinText(1), pinText(3), pinText(5), pinText(7))
                .arg(levelText(1), levelText(3), levelText(5), levelText(7));
    }

    QString powerStateText(int index) const
    {
        if (!m_gpio->isGpioReady()) {
            return QStringLiteral("--");
        }
        return m_gpio->getPowerState(index)
                ? QStringLiteral("已开启")
                : QStringLiteral("已关闭");
    }

    void gpioMenu()
    {
        ensureGpioBackend();

        while (true) {
            printLine();
            printLine(m_gpio->panelTitle());
            printSeparator();

            const bool hasGpio = m_gpio->supportsGpio();
            const bool hasPower = m_gpio->supportsPowerControl();
            if (!m_gpio->isGpioReady() && !m_gpio->isWatchdogReady()) {
                printLine(!hasGpio && hasPower
                          ? QStringLiteral("未发现可用的 SD64122 12V 电源控制器。")
                          : QStringLiteral("未发现可用的 GPIO 或看门狗设备。"));
            }
            printLine(m_gpio->gpioStatusText());

            if (!hasGpio && hasPower) {
                const int count = qBound(0, m_gpio->powerControlCount(), 4);
                for (int i = 0; i < count; ++i) {
                    printLine(QStringLiteral("[%1] %2: %3")
                              .arg(i + 1)
                              .arg(m_gpio->powerControlName(i), powerStateText(i)));
                }
                const bool canSelectProfile =
                        availableGpioBoardProfiles().size() > 1;
                printLine(canSelectProfile
                          ? QStringLiteral("[B] 切换主板/后端  [0] 返回")
                          : QStringLiteral("[0] 返回"));
                const QString choice = readLine(
                            QStringLiteral("选择要控制的 12V 电源通道: "));
                if (choice == QStringLiteral("0")) {
                    return;
                }
                if (choice.compare(QStringLiteral("B"), Qt::CaseInsensitive) == 0
                        && canSelectProfile) {
                    selectGpioBackendProfile();
                    continue;
                }
                bool ok = false;
                const int index = choice.toInt(&ok) - 1;
                if (ok && index >= 0 && index < count) {
                    powerControlMenu(index);
                } else {
                    printLine(QStringLiteral("无效选项。"));
                }
                continue;
            }

            printLine(gpioInputStatusText());
            printLine(gpioOutputStatusText());
            printLine();
            if (m_gpio->isWatchdogReady()) {
                printLine(m_gpio->watchdogStatusText());
            }
            const bool canSelectProfile =
                    availableGpioBoardProfiles().size() > 1;
            if (m_gpio->supportsWatchdog()) {
                printLine(canSelectProfile
                          ? QStringLiteral("[1] 设置输出  [2] 看门狗控制  [B] 切换主板/后端  [0] 返回")
                          : QStringLiteral("[1] 设置输出  [2] 看门狗控制  [0] 返回"));
            } else {
                printLine(canSelectProfile
                          ? QStringLiteral("[1] 设置输出  [B] 切换主板/后端  [0] 返回")
                          : QStringLiteral("[1] 设置输出  [0] 返回"));
            }
            const int inputStatusLinesAbovePrompt =
                    m_gpio->isWatchdogReady() ? 5 : 4;
            const QString choice = readLineWithLiveStatus(
                        QStringLiteral("请选择: "),
                        [this]() { return gpioInputStatusText(); },
                        inputStatusLinesAbovePrompt);

            if (choice == QStringLiteral("0")) {
                return;
            }
            if (choice.compare(QStringLiteral("B"), Qt::CaseInsensitive) == 0
                    && canSelectProfile) {
                selectGpioBackendProfile();
                continue;
            }
            if (choice == QStringLiteral("1")) {
                setGpioOutput();
            } else if (choice == QStringLiteral("2")
                       && m_gpio->supportsWatchdog()) {
                watchdogMenu();
            } else {
                printLine(QStringLiteral("无效选项。"));
            }
        }
    }

    void powerControlMenu(int index)
    {
        const QString name = m_gpio->powerControlName(index);
        printLine(QStringLiteral("当前 %1: %2").arg(name, powerStateText(index)));
        const QString value = readLine(
                    QStringLiteral("输入 0=关闭，1=开启，0/1: "));
        if (value != QStringLiteral("0") && value != QStringLiteral("1")) {
            printLine(QStringLiteral("电平只能是 0 或 1。"));
            return;
        }

        const bool on = value == QStringLiteral("1");
        if (m_gpio->setPowerState(index, on)) {
            printLine(QStringLiteral("[OK] %1 已%2")
                      .arg(name, on ? QStringLiteral("开启")
                                    : QStringLiteral("关闭")));
        } else {
            printLine(QStringLiteral("[ERR] %1 %2失败")
                      .arg(name, on ? QStringLiteral("开启")
                                    : QStringLiteral("关闭")));
        }
    }

    void setGpioOutput()
    {
        const int outputPins[] = { 1, 3, 5, 7 };
        QStringList outputNames;
        for (const int pin : outputPins) {
            outputNames.append(m_gpio->gpioPinDisplayName(pin));
        }
        const QString pinText = readLine(
                    QStringLiteral("输出通道 OUT1-4（%1），请输入编号 1/2/3/4: ")
                    .arg(outputNames.join(QStringLiteral("/"))));
        bool ok = false;
        const int outputNumber = pinText.toInt(&ok);
        if (!ok || outputNumber < 1 || outputNumber > 4) {
            printLine(QStringLiteral("输出编号只能是 1、2、3 或 4。"));
            return;
        }
        const int pinNumber = outputNumber * 2;
        const QString levelText = readLine(QStringLiteral("电平 0/1: "));
        if (levelText != QStringLiteral("0") && levelText != QStringLiteral("1")) {
            printLine(QStringLiteral("电平只能是 0 或 1。"));
            return;
        }
        const bool high = levelText == QStringLiteral("1");
        if (m_gpio->setGpioLevel(pinNumber - 1, high)) {
            printLine(QStringLiteral("[OK] %1 已设置为 %2")
                      .arg(m_gpio->gpioPinDisplayName(pinNumber - 1))
                      .arg(high ? 1 : 0));
        } else {
            printLine(QStringLiteral("[ERR] 设置 %1 失败")
                      .arg(m_gpio->gpioPinDisplayName(pinNumber - 1)));
        }
    }

    void watchdogMenu()
    {
        if (!m_gpio->supportsWatchdog()) {
            printLine(QStringLiteral("当前 GPIO 后端不提供看门狗控制。"));
            return;
        }

        while (true) {
            printLine();
            printLine(QStringLiteral("看门狗控制"));
            printSeparator();
            printLine(m_gpio->watchdogStatusText());
            printLine(QStringLiteral("当前超时: %1 秒").arg(m_gpio->watchdogTimeout()));
            printLine(QStringLiteral("[1] 设置超时  [2] 启动  [3] 停止  [4] 喂狗  [0] 返回"));
            const QString choice = readLine(QStringLiteral("请选择: "));

            if (choice == QStringLiteral("0")) {
                return;
            }
            if (choice == QStringLiteral("1")) {
                const QString value = readLine(
                            QStringLiteral("输入超时秒数（10-%1）: ")
                            .arg(m_gpio->maxWatchdogTimeout()));
                bool ok = false;
                const int seconds = value.toInt(&ok);
                if (!ok || seconds < 10
                        || seconds > m_gpio->maxWatchdogTimeout()) {
                    printLine(QStringLiteral("超时参数无效。"));
                } else if (m_gpio->setWatchdogTimeout(seconds)) {
                    printLine(QStringLiteral("[OK] 超时已设置为 %1 秒").arg(seconds));
                } else {
                    printLine(QStringLiteral("[ERR] 设置超时失败"));
                }
            } else if (choice == QStringLiteral("2")) {
                printLine(m_gpio->startWatchdog()
                          ? QStringLiteral("[OK] 看门狗已启动")
                          : QStringLiteral("[ERR] 看门狗启动失败"));
            } else if (choice == QStringLiteral("3")) {
                printLine(m_gpio->stopWatchdog()
                          ? QStringLiteral("[OK] 看门狗已停止")
                          : QStringLiteral("[ERR] 看门狗停止失败"));
            } else if (choice == QStringLiteral("4")) {
                printLine(m_gpio->feedWatchdog()
                          ? QStringLiteral("[OK] 喂狗成功")
                          : QStringLiteral("[ERR] 喂狗失败"));
            } else {
                printLine(QStringLiteral("无效选项。"));
            }
        }
    }

    bool m_gpioEnabled;
    QList<SerialPortEntry> m_serialPorts;
    int m_serialTimeoutMs;
    TerminalCanService m_can;
    bool m_canScanned;
    std::unique_ptr<GpioWdtBackend> m_gpio;
};

} // namespace

int runTerminalMode(bool gpioEnabled)
{
    TerminalSession session(gpioEnabled);
    return session.run();
}
