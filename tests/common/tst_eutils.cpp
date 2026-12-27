#include <QtTest/QtTest>
#include <cerrno>
#include <cstring>

#include "eutils.h"
#include "modbus.h"
#include "adaptertestfixture.h"

class TestEUtils : public QObject
{
    Q_OBJECT
private slots:
    void functionAndTypeMappings();
    void writeFunctionClassification();
    void timestampAndModeStamps();
    void parityAndEndianness();
    void integerFormatting();
    void floatFormattingAndPrecision();
    void errorStrings();
};

void TestEUtils::functionAndTypeMappings()
{
    QCOMPARE(EUtils::ModbusFunctionCount(), 9);
    QCOMPARE(EUtils::ModbusFunctionCode(0), MODBUS_FC_READ_COILS);
    QCOMPARE(EUtils::ModbusFunctionCode(1), MODBUS_FC_READ_DISCRETE_INPUTS);
    QCOMPARE(EUtils::ModbusFunctionCode(2), MODBUS_FC_READ_HOLDING_REGISTERS);
    QCOMPARE(EUtils::ModbusFunctionCode(3), MODBUS_FC_READ_INPUT_REGISTERS);
    QCOMPARE(EUtils::ModbusFunctionCode(4), MODBUS_FC_WRITE_SINGLE_COIL);
    QCOMPARE(EUtils::ModbusFunctionCode(5), MODBUS_FC_WRITE_SINGLE_REGISTER);
    QCOMPARE(EUtils::ModbusFunctionCode(6), MODBUS_FC_WRITE_MULTIPLE_COILS);
    QCOMPARE(EUtils::ModbusFunctionCode(7), MODBUS_FC_WRITE_MULTIPLE_REGISTERS);
    QCOMPARE(EUtils::ModbusFunctionCode(8), MODBUS_FC_REPORT_SLAVE_ID);

    const QStringList expectedNames = {
        QStringLiteral("Read Coils (0x01)"),
        QStringLiteral("Read Discrete Inputs (0x02)"),
        QStringLiteral("Read Holding Registers (0x03)"),
        QStringLiteral("Read Input Registers (0x04)"),
        QStringLiteral("Write Single Coil (0x05)"),
        QStringLiteral("Write Single Register (0x06)"),
        QStringLiteral("Write Multiple Coils (0x0f)"),
        QStringLiteral("Write Multiple Registers (0x10)"),
        QStringLiteral("Report Server ID (0x11)")
    };
    for (int i = 0; i < expectedNames.size(); ++i) {
        QCOMPARE(EUtils::ModbusFunctionName(i), expectedNames.at(i));
        QCOMPARE(EUtils::ModbusFunctionCode(i), ModbusFunctionCodes[i]);
    }

    QCOMPARE(EUtils::ModbusFunctionCode(-1), 0);
    QCOMPARE(EUtils::ModbusFunctionCode(9), 0);
    QCOMPARE(EUtils::ModbusFunctionCode(1000), 0);
    QCOMPARE(EUtils::ModbusFunctionName(-1), QStringLiteral("Unknown"));
    QCOMPARE(EUtils::ModbusFunctionName(9), QStringLiteral("Unknown"));
    QCOMPARE(EUtils::ModbusFunctionName(1000), QStringLiteral("Unknown"));

    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_READ_COILS), QStringLiteral("Coil (binary)"));
    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_READ_DISCRETE_INPUTS),
             QStringLiteral("Discrete Input (binary)"));
    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_READ_HOLDING_REGISTERS),
             QStringLiteral("Holding Register (16 bit)"));
    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_READ_INPUT_REGISTERS),
             QStringLiteral("Input Register (16 bit)"));
    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_WRITE_SINGLE_COIL),
             QStringLiteral("Coil (binary)"));
    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_WRITE_MULTIPLE_COILS),
             QStringLiteral("Coil (binary)"));
    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_WRITE_SINGLE_REGISTER),
             QStringLiteral("Holding Register (16 bit)"));
    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_WRITE_MULTIPLE_REGISTERS),
             QStringLiteral("Holding Register (16 bit)"));
    QCOMPARE(EUtils::ModbusDataTypeName(MODBUS_FC_REPORT_SLAVE_ID), QStringLiteral("Unknown"));
    QCOMPARE(EUtils::ModbusDataTypeName(99), QStringLiteral("Unknown"));
}

void TestEUtils::writeFunctionClassification()
{
    QVERIFY(!EUtils::ModbusIsWriteFunction(MODBUS_FC_READ_COILS));
    QVERIFY(!EUtils::ModbusIsWriteFunction(MODBUS_FC_READ_DISCRETE_INPUTS));
    QVERIFY(!EUtils::ModbusIsWriteFunction(MODBUS_FC_READ_HOLDING_REGISTERS));
    QVERIFY(!EUtils::ModbusIsWriteFunction(MODBUS_FC_READ_INPUT_REGISTERS));
    QVERIFY(EUtils::ModbusIsWriteFunction(MODBUS_FC_WRITE_SINGLE_COIL));
    QVERIFY(EUtils::ModbusIsWriteFunction(MODBUS_FC_WRITE_SINGLE_REGISTER));
    QVERIFY(EUtils::ModbusIsWriteFunction(MODBUS_FC_WRITE_MULTIPLE_COILS));
    QVERIFY(EUtils::ModbusIsWriteFunction(MODBUS_FC_WRITE_MULTIPLE_REGISTERS));
    QVERIFY(!EUtils::ModbusIsWriteFunction(MODBUS_FC_REPORT_SLAVE_ID));
    QVERIFY(!EUtils::ModbusIsWriteFunction(0));
    QVERIFY(!EUtils::ModbusIsWriteFunction(99));

    QVERIFY(EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_WRITE_SINGLE_COIL));
    QVERIFY(EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_WRITE_MULTIPLE_COILS));
    QVERIFY(!EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_WRITE_SINGLE_REGISTER));
    QVERIFY(!EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_WRITE_MULTIPLE_REGISTERS));
    QVERIFY(!EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_READ_COILS));
    QVERIFY(!EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_READ_DISCRETE_INPUTS));
    QVERIFY(!EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_READ_HOLDING_REGISTERS));
    QVERIFY(!EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_READ_INPUT_REGISTERS));
    QVERIFY(!EUtils::ModbusIsWriteCoilsFunction(MODBUS_FC_REPORT_SLAVE_ID));

    QVERIFY(EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_WRITE_SINGLE_REGISTER));
    QVERIFY(EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_WRITE_MULTIPLE_REGISTERS));
    QVERIFY(!EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_WRITE_SINGLE_COIL));
    QVERIFY(!EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_WRITE_MULTIPLE_COILS));
    QVERIFY(!EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_READ_COILS));
    QVERIFY(!EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_READ_DISCRETE_INPUTS));
    QVERIFY(!EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_READ_HOLDING_REGISTERS));
    QVERIFY(!EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_READ_INPUT_REGISTERS));
    QVERIFY(!EUtils::ModbusIsWriteRegistersFunction(MODBUS_FC_REPORT_SLAVE_ID));
}

void TestEUtils::timestampAndModeStamps()
{
    QVERIFY(EUtils::TxTimeStamp(EUtils::RTU).startsWith(QStringLiteral("[RTU]>Tx > ")));
    QVERIFY(EUtils::RxTimeStamp(EUtils::RTU).startsWith(QStringLiteral("[RTU]>Rx > ")));
    QVERIFY(EUtils::TxTimeStamp(EUtils::TCP).startsWith(QStringLiteral("[TCP]>Tx > ")));
    QVERIFY(EUtils::RxTimeStamp(EUtils::TCP).startsWith(QStringLiteral("[TCP]>Rx > ")));

    QVERIFY(EUtils::TxTimeStamp(EUtils::None).startsWith(QStringLiteral("Tx > ")));
    QVERIFY(!EUtils::TxTimeStamp(EUtils::None).startsWith(QLatin1Char('[')));
    QVERIFY(EUtils::RxTimeStamp(EUtils::None).startsWith(QStringLiteral("Rx > ")));

    QVERIFY(EUtils::TxTimeStamp(99).startsWith(QStringLiteral("Tx > ")));
    QVERIFY(EUtils::RxTimeStamp(-5).startsWith(QStringLiteral("Rx > ")));
    QCOMPARE(EUtils::ModeStamp(-1), QString());
    QCOMPARE(EUtils::ModeStamp(3), QString());
    QVERIFY(EUtils::SysTimeStamp().startsWith(QStringLiteral("Sys > ")));
}

void TestEUtils::parityAndEndianness()
{
    QCOMPARE(EUtils::parity(QStringLiteral("None")), QChar('N'));
    QCOMPARE(EUtils::parity(QStringLiteral("Even")), QChar('E'));
    QCOMPARE(EUtils::parity(QStringLiteral("Odd")), QChar('O'));
    QCOMPARE(EUtils::parity(QStringLiteral("N")), QChar('N'));
    QVERIFY(EUtils::parity(QString()).isNull());
    QVERIFY(EUtils::parity(QString()).isNull());

    QCOMPARE(EUtils::endianness(EUtils::Little), QStringLiteral("Little"));
    QCOMPARE(EUtils::endianness(EUtils::Big), QStringLiteral("Big"));
    QCOMPARE(EUtils::endianness(2), QStringLiteral("N/A"));
    QCOMPARE(EUtils::endianness(-1), QStringLiteral("N/A"));
}

void TestEUtils::integerFormatting()
{
    QCOMPARE(EUtils::formatValue(42330, EUtils::Dec, true, false), QStringLiteral("42330"));
    QCOMPARE(EUtils::formatValue(65535, EUtils::Dec, true, false), QStringLiteral("65535"));
    QCOMPARE(EUtils::formatValue(-1, EUtils::Dec, true, true), QStringLiteral("-1"));
    QCOMPARE(EUtils::formatValue(-32768, EUtils::Dec, true, true), QStringLiteral("-32768"));
    QCOMPARE(EUtils::formatValue(32767, EUtils::Dec, true, true), QStringLiteral("32767"));
    QCOMPARE(EUtils::formatValue(-1, EUtils::Dec, true, false), QStringLiteral("65535"));
    QCOMPARE(EUtils::formatValue(1, EUtils::Dec, false, false), QStringLiteral("1"));

    QCOMPARE(EUtils::formatValue(0xABCD, EUtils::Hex, true, false), QStringLiteral("ABCD"));
    QCOMPARE(EUtils::formatValue(1, EUtils::Hex, true, false), QStringLiteral("0001"));
    QCOMPARE(EUtils::formatValue(-1, EUtils::Hex, true, false), QStringLiteral("FFFF"));
    QCOMPARE(EUtils::formatValue(0xAB, EUtils::Hex, false, false), QStringLiteral("AB"));

    QCOMPARE(EUtils::formatValue(0x00F0, EUtils::Bin, true, false),
             QStringLiteral("0000000011110000"));
    QCOMPARE(EUtils::formatValue(-1, EUtils::Bin, true, false),
             QStringLiteral("1111111111111111"));
    QCOMPARE(EUtils::formatValue(-1, EUtils::Bin, true, true),
             QStringLiteral("1111111111111111"));
    QCOMPARE(EUtils::formatValue(1, EUtils::Bin, false, false), QStringLiteral("1"));
    QCOMPARE(EUtils::formatValue(0, EUtils::Bin, false, false), QStringLiteral("0"));
}

void TestEUtils::floatFormattingAndPrecision()
{
    const FloatWords words = floatToWords(1.5f);
    // Little: setValue32(words.low, words.high)
    QCOMPARE(EUtils::formatValue32(words.low, words.high, EUtils::Little, 3),
             QStringLiteral("1.5"));
    // Big: setValue32(words.high, words.low)
    QCOMPARE(EUtils::formatValue32(words.high, words.low, EUtils::Big, 3),
             QStringLiteral("1.5"));

    const FloatWords value = floatToWords(1.23456f);
    const QString precision3 = EUtils::formatValue32(value.low, value.high, EUtils::Little, 3);
    const QString precision5 = EUtils::formatValue32(value.low, value.high, EUtils::Little, 5);
    QCOMPARE(precision3, QStringLiteral("1.23"));
    QCOMPARE(precision5, QStringLiteral("1.2346"));

    QCOMPARE(EUtils::formatValue32(1.5f, 3), QStringLiteral("1.5"));
    QCOMPARE(EUtils::formatValue32(1.23456f, 2), QStringLiteral("1.2"));

    // Invalid endianness must be deterministic and never uninitialized.
    QCOMPARE(EUtils::formatValue32(0x3FC0, 0x0000, 99, 3), QStringLiteral("0"));
    QCOMPARE(EUtils::formatValue32(0x3FC0, 0x0000, -1, 3), QStringLiteral("0"));
}

void TestEUtils::errorStrings()
{
    QCOMPARE(EUtils::libmodbus_strerror(EINVAL), QStringLiteral("Protocol context is NULL"));
    QCOMPARE(EUtils::libmodbus_strerror(ETIMEDOUT), QStringLiteral("Timeout"));
    QCOMPARE(EUtils::libmodbus_strerror(ECONNRESET), QStringLiteral("Connection reset"));
    QCOMPARE(EUtils::libmodbus_strerror(ECONNREFUSED), QStringLiteral("Connection refused"));
    QCOMPARE(EUtils::libmodbus_strerror(EPIPE), QStringLiteral("Socket error"));

    // Falls through to libmodbus_strerror for protocol exceptions.
    QCOMPARE(EUtils::libmodbus_strerror(EMBXILADD), QStringLiteral("Illegal data address"));
    QCOMPARE(EUtils::libmodbus_strerror(EMBXSFAIL), QStringLiteral("Slave device or server failure"));

    // Unknown errno values are delegated to libmodbus_strerror / strerror.
    const int unknown = 12345;
    QCOMPARE(EUtils::libmodbus_strerror(unknown), QString::fromLocal8Bit(std::strerror(unknown)));
}

QTEST_MAIN(TestEUtils)
#include "tst_eutils.moc"
