#ifndef ADAPTERTESTFIXTURE_H
#define ADAPTERTESTFIXTURE_H

#include <QChar>
#include <QString>

#include "modbusadapter.h"
#include "fake_libmodbus.h"

class AdapterTestFixture
{
public:
    AdapterTestFixture();
    ~AdapterTestFixture();

    ModbusAdapter *adapter() const { return m_adapter; }
    FakeModbus::FakeLibModbus &fake() const { return FakeModbus::FakeLibModbus::instance(); }

    void destroyAdapter();
    bool lifecycleClean(QString *error = nullptr) const;

    void connectRtu(const QString &port = QStringLiteral("/dev/ttyS0"),
                    int baud = 9600, QChar parity = QChar('N'),
                    int dataBits = 8, int stopBits = 1, int timeoutSeconds = 1000);
    void connectTcp(const QString &ip = QStringLiteral("127.0.0.1"),
                    int port = 502, int timeoutSeconds = 1000);

    void configureAdapter(int slave, int functionCode, int startAddress, int count);
    void configureModel(int format, bool is16Bit, bool isSigned);
    void configureTransaction(int slave, int functionCode, int startAddress, int count,
                              int format, bool isSigned = false, bool addModel = true);
    void setCellText(int cellIndex, const QString &text);
    QString cellText(int cellIndex);

private:
    ModbusAdapter *m_adapter;
};

struct FloatWords {
    uint16_t low;
    uint16_t high;
};

FloatWords floatToWords(float value);
// Returns words in the order used by the model/fake for the given endianness.
std::pair<uint16_t, uint16_t> registersForFloat(float value, int endian);
std::pair<uint16_t, uint16_t> registersForFloat(float value, bool bigEndian);

#endif // ADAPTERTESTFIXTURE_H
