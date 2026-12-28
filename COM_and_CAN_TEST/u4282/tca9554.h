#ifndef TCA9554_H
#define TCA9554_H

#include <QString>

struct TcaVendorApi;

class Tca9554
{
public:
    static const int kDiCount = 4;
    static const int kDoCount = 4;
    static const unsigned char kDefaultAddress = 0x40;

    static int diBit(int index);
    static int doBit(int index);

    explicit Tca9554(unsigned char address = kDefaultAddress);
    ~Tca9554();

    bool open(QString *errorMessage = nullptr);
    void close();

    bool isOpen() const { return m_open; }
    unsigned char address() const { return m_address; }

    bool configureDirections(QString *errorMessage = nullptr);

    bool writeDo(int index, int value, QString *errorMessage = nullptr);
    int readDo(int index);
    int readDi(int index);
    int readRegister(int reg);

private:
    enum Reg {
        RegInput = 0x00,
        RegOutput = 0x01,
        RegPolarity = 0x02,
        RegConfig = 0x03
    };

    unsigned char readReg(unsigned char reg);
    void writeReg(unsigned char reg, unsigned char value);
    int readBit(unsigned char reg, int bit);

    unsigned char m_address;
    bool m_open;
    TcaVendorApi *m_vendor;
};

#endif // TCA9554_H
