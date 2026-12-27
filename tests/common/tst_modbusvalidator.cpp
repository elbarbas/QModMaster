#include <QtTest/QtTest>

#include "eutils.h"
#include "modbus.h"
#include "modbusvalidator.h"

class TestModbusValidator : public QObject
{
    Q_OBJECT
private slots:
    void supportedFunctions();
    void readQuantityAndAddressBoundaries();
    void writeQuantityAndAddressBoundaries();
    void floatQuantityRules();
    void rtuParameterValidation();
    void tcpValidationAndIPv4Normalization();
    void scanRateValidation();
    void payloadTextParsing();
};

void TestModbusValidator::supportedFunctions()
{
    QVERIFY(ModbusValidator::isSupportedFunctionCode(MODBUS_FC_READ_COILS));
    QVERIFY(ModbusValidator::isSupportedFunctionCode(MODBUS_FC_READ_DISCRETE_INPUTS));
    QVERIFY(ModbusValidator::isSupportedFunctionCode(MODBUS_FC_READ_HOLDING_REGISTERS));
    QVERIFY(ModbusValidator::isSupportedFunctionCode(MODBUS_FC_READ_INPUT_REGISTERS));
    QVERIFY(ModbusValidator::isSupportedFunctionCode(MODBUS_FC_WRITE_SINGLE_COIL));
    QVERIFY(ModbusValidator::isSupportedFunctionCode(MODBUS_FC_WRITE_SINGLE_REGISTER));
    QVERIFY(ModbusValidator::isSupportedFunctionCode(MODBUS_FC_WRITE_MULTIPLE_COILS));
    QVERIFY(ModbusValidator::isSupportedFunctionCode(MODBUS_FC_WRITE_MULTIPLE_REGISTERS));

    QVERIFY(!ModbusValidator::isSupportedFunctionCode(0));
    QVERIFY(!ModbusValidator::isSupportedFunctionCode(MODBUS_FC_READ_EXCEPTION_STATUS));
    QVERIFY(!ModbusValidator::isSupportedFunctionCode(MODBUS_FC_REPORT_SLAVE_ID));
    QVERIFY(!ModbusValidator::isSupportedFunctionCode(0x16));
    QVERIFY(!ModbusValidator::isSupportedFunctionCode(0x17));
    QVERIFY(!ModbusValidator::isSupportedFunctionCode(-1));
    QVERIFY(!ModbusValidator::isSupportedFunctionCode(999));

    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_REPORT_SLAVE_ID, 0, 1, EUtils::Dec).valid);
    QVERIFY(ModbusValidator::maxQuantityForFunction(MODBUS_FC_READ_COILS) == 2000);
    QVERIFY(ModbusValidator::maxQuantityForFunction(MODBUS_FC_READ_HOLDING_REGISTERS) == 125);
    QVERIFY(ModbusValidator::maxQuantityForFunction(MODBUS_FC_WRITE_MULTIPLE_COILS) == 1968);
    QVERIFY(ModbusValidator::maxQuantityForFunction(MODBUS_FC_WRITE_MULTIPLE_REGISTERS) == 123);
    QVERIFY(ModbusValidator::maxQuantityForFunction(MODBUS_FC_WRITE_SINGLE_COIL) == 1);
    QVERIFY(ModbusValidator::maxQuantityForFunction(MODBUS_FC_REPORT_SLAVE_ID) == 0);
}

void TestModbusValidator::readQuantityAndAddressBoundaries()
{
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_COILS, 0, 1, EUtils::Bin).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_COILS, 0, 2000, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_COILS, 0, 0, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_COILS, 0, 2001, EUtils::Bin).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_DISCRETE_INPUTS, 0, 1, EUtils::Bin).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_DISCRETE_INPUTS, 0, 2000, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_DISCRETE_INPUTS, 0, 2001, EUtils::Bin).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_DISCRETE_INPUTS, 63536, 2000, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_DISCRETE_INPUTS, 63537, 2000, EUtils::Bin).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 1, EUtils::Dec).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 125, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 0, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 126, EUtils::Dec).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_INPUT_REGISTERS, 0, 1, EUtils::Dec).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_INPUT_REGISTERS, 0, 125, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_INPUT_REGISTERS, 0, 126, EUtils::Dec).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_INPUT_REGISTERS, 65411, 125, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_INPUT_REGISTERS, 65412, 125, EUtils::Dec).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 1, EUtils::Dec).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 65535, 1, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 65535, 2, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, -1, 1, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 65536, 1, EUtils::Dec).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_COILS, 63536, 2000, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_COILS, 63537, 2000, EUtils::Bin).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 65411, 125, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 65412, 125, EUtils::Dec).valid);
}

void TestModbusValidator::writeQuantityAndAddressBoundaries()
{
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_SINGLE_COIL, 0, 1, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_SINGLE_COIL, 0, 0, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_SINGLE_COIL, 0, 2, EUtils::Bin).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 0, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 2, EUtils::Dec).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 1, EUtils::Bin).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 1968, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 0, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 1969, EUtils::Bin).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, 63568, 1968, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, 63569, 1968, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, -1, 1, EUtils::Bin).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, 65536, 1, EUtils::Bin).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 1, EUtils::Dec).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 123, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 0, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 124, EUtils::Dec).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 65413, 123, EUtils::Dec).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 65414, 123, EUtils::Dec).valid);
}

void TestModbusValidator::floatQuantityRules()
{
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 2, EUtils::Float).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 4, EUtils::Float).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 1, EUtils::Float).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_HOLDING_REGISTERS, 0, 3, EUtils::Float).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_INPUT_REGISTERS, 0, 2, EUtils::Float).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_INPUT_REGISTERS, 0, 1, EUtils::Float).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_READ_INPUT_REGISTERS, 0, 3, EUtils::Float).valid);

    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 2, EUtils::Float).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 122, EUtils::Float).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 1, EUtils::Float).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 3, EUtils::Float).valid);
    QVERIFY(!ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 123, EUtils::Float).valid);

    // Non-register/float-pair operations are not subject to the even-pair rule.
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_READ_COILS, 0, 3, EUtils::Float).valid);
    QVERIFY(ModbusValidator::validateRequest(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 3, EUtils::Float).valid);

    const ModbusValidator::Result failed = ModbusValidator::validateRequest(
                MODBUS_FC_READ_HOLDING_REGISTERS, 0, 3, EUtils::Float);
    QVERIFY(!failed.valid);
    QVERIFY(!failed.error.isEmpty());
}

void TestModbusValidator::rtuParameterValidation()
{
    QVERIFY(ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('N'),
                                         8, 1, 1).valid);
    QVERIFY(ModbusValidator::validateRtu(QStringLiteral("/dev/ttyUSB0"), 115200, QChar('E'),
                                         7, 2, 5).valid);
    QVERIFY(ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('O'),
                                         5, 1, 1).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('N'),
                                          8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('n'),
                                          8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('e'),
                                          8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('o'),
                                          8, 1, 0).valid);

    QVERIFY(!ModbusValidator::validateRtu(QString(), 9600, QChar('N'), 8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("   "), 9600, QChar('N'), 8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 0, QChar('N'), 8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), -1, QChar('N'), 8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('X'), 8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar(), 8, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 4, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 9, 1, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 8, 0, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 8, 3, 0).valid);
    QVERIFY(!ModbusValidator::validateRtu(QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 8, 1, -1).valid);
}

void TestModbusValidator::tcpValidationAndIPv4Normalization()
{
    QString normalized;
    QVERIFY(ModbusValidator::normalizeIPv4(QStringLiteral("127.0.0.1"), &normalized));
    QCOMPARE(normalized, QStringLiteral("127.0.0.1"));
    QVERIFY(ModbusValidator::normalizeIPv4(QStringLiteral("127.000.000.001"), &normalized));
    QCOMPARE(normalized, QStringLiteral("127.0.0.1"));
    QVERIFY(ModbusValidator::normalizeIPv4(QStringLiteral(" 192.168.001.010 "), &normalized));
    QCOMPARE(normalized, QStringLiteral("192.168.1.10"));
    QVERIFY(ModbusValidator::normalizeIPv4(QStringLiteral("000.000.000.000"), &normalized));
    QCOMPARE(normalized, QStringLiteral("0.0.0.0"));
    QVERIFY(ModbusValidator::normalizeIPv4(QStringLiteral("255.255.255.255"), &normalized));
    QCOMPARE(normalized, QStringLiteral("255.255.255.255"));

    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("256.1.1.1"), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("1.2.3"), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("1.2.3.4.5"), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("abc.1.1.1"), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("1.2.3."), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral(".1.2.3"), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("1..2.3"), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("1.2.3.-1"), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("1.2.3.+4"), &normalized));
    QVERIFY(ModbusValidator::normalizeIPv4(QStringLiteral("1.2.3.4 "), &normalized));
    QCOMPARE(normalized, QStringLiteral("1.2.3.4"));
    QVERIFY(!ModbusValidator::normalizeIPv4(QString(), &normalized));
    QVERIFY(!ModbusValidator::normalizeIPv4(QStringLiteral("   "), &normalized));

    QVERIFY(ModbusValidator::validateTcp(QStringLiteral("127.0.0.1"), 502, 1).valid);
    QVERIFY(ModbusValidator::validateTcp(QStringLiteral("127.000.000.001"), 1, 1).valid);
    QVERIFY(ModbusValidator::validateTcp(QStringLiteral("192.168.1.10"), 65535, 5).valid);
    QVERIFY(!ModbusValidator::validateTcp(QStringLiteral("127.0.0.1"), 502, 0).valid);
    QVERIFY(!ModbusValidator::validateTcp(QStringLiteral("127.0.0.1"), 0, 0).valid);
    QVERIFY(!ModbusValidator::validateTcp(QStringLiteral("127.0.0.1"), 65536, 0).valid);
    QVERIFY(!ModbusValidator::validateTcp(QStringLiteral("127.0.0.1"), 502, -1).valid);
    QVERIFY(!ModbusValidator::validateTcp(QStringLiteral("bad"), 502, 0).valid);
    QVERIFY(!ModbusValidator::validateTcp(QString(), 502, 0).valid);
}

void TestModbusValidator::scanRateValidation()
{
    QVERIFY(ModbusValidator::validateScanRate(1).valid);
    QVERIFY(ModbusValidator::validateScanRate(1000).valid);
    QVERIFY(!ModbusValidator::validateScanRate(0).valid);
    QVERIFY(!ModbusValidator::validateScanRate(-1).valid);
    QVERIFY(!ModbusValidator::validateScanRate(-1000).valid);
}

void TestModbusValidator::payloadTextParsing()
{
    int intValue = -99;
    float floatValue = 0.0f;

    QVERIFY(ModbusValidator::validateCoilText(QStringLiteral("0"), &intValue).valid);
    QCOMPARE(intValue, 0);
    QVERIFY(ModbusValidator::validateCoilText(QStringLiteral("1"), &intValue).valid);
    QCOMPARE(intValue, 1);
    QVERIFY(ModbusValidator::validateCoilText(QStringLiteral(" 1 "), &intValue).valid);
    QVERIFY(!ModbusValidator::validateCoilText(QStringLiteral("2"), &intValue).valid);
    QVERIFY(!ModbusValidator::validateCoilText(QStringLiteral(""), &intValue).valid);
    QVERIFY(!ModbusValidator::validateCoilText(QStringLiteral("-/-"), &intValue).valid);
    QVERIFY(!ModbusValidator::validateCoilText(QStringLiteral("-"), &intValue).valid);
    QVERIFY(!ModbusValidator::validateCoilText(QStringLiteral("x"), &intValue).valid);
    QVERIFY(!ModbusValidator::validateCoilText(QStringLiteral("abc"), &intValue).valid);

    // Decimal unsigned
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("0"), EUtils::Dec, true, false, &intValue).valid);
    QCOMPARE(intValue, 0);
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("65535"), EUtils::Dec, true, false, &intValue).valid);
    QCOMPARE(intValue, 65535);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("-1"), EUtils::Dec, true, false, &intValue).valid);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("65536"), EUtils::Dec, true, false, &intValue).valid);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("abc"), EUtils::Dec, true, false, &intValue).valid);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("-/-"), EUtils::Dec, true, false, &intValue).valid);
    QVERIFY(!ModbusValidator::validateRegisterText(QString(), EUtils::Dec, true, false, &intValue).valid);

    // Decimal signed
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("-32768"), EUtils::Dec, true, true, &intValue).valid);
    QCOMPARE(intValue, -32768);
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("-1"), EUtils::Dec, true, true, &intValue).valid);
    QCOMPARE(intValue, -1);
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("32767"), EUtils::Dec, true, true, &intValue).valid);
    QCOMPARE(intValue, 32767);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("32768"), EUtils::Dec, true, true, &intValue).valid);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("-32769"), EUtils::Dec, true, true, &intValue).valid);

    // Hex
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("0000"), EUtils::Hex, true, false, &intValue).valid);
    QCOMPARE(intValue, 0);
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("FFFF"), EUtils::Hex, true, false, &intValue).valid);
    QCOMPARE(intValue, 65535);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("10000"), EUtils::Hex, true, false, &intValue).valid);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("GG"), EUtils::Hex, true, false, &intValue).valid);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("-1"), EUtils::Hex, true, false, &intValue).valid);

    // Binary 16-bit and coil binary
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("0000000000000000"), EUtils::Bin, true, false, &intValue).valid);
    QCOMPARE(intValue, 0);
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("1111111111111111"), EUtils::Bin, true, false, &intValue).valid);
    QCOMPARE(intValue, 65535);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("11111111111111111"), EUtils::Bin, true, false, &intValue).valid);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("2"), EUtils::Bin, true, false, &intValue).valid);
    QVERIFY(ModbusValidator::validateRegisterText(QStringLiteral("1"), EUtils::Bin, false, false, &intValue).valid);
    QCOMPARE(intValue, 1);
    QVERIFY(!ModbusValidator::validateRegisterText(QStringLiteral("10"), EUtils::Bin, false, false, &intValue).valid);

    // Float text
    QVERIFY(ModbusValidator::validateFloatText(QStringLiteral("1.5"), &floatValue).valid);
    QCOMPARE(floatValue, 1.5f);
    QVERIFY(ModbusValidator::validateFloatText(QStringLiteral("-2.5e2"), &floatValue).valid);
    QCOMPARE(floatValue, -250.0f);
    QVERIFY(!ModbusValidator::validateFloatText(QStringLiteral(""), &floatValue).valid);
    QVERIFY(!ModbusValidator::validateFloatText(QStringLiteral("-/-"), &floatValue).valid);
    QVERIFY(!ModbusValidator::validateFloatText(QStringLiteral("x"), &floatValue).valid);
    QVERIFY(!ModbusValidator::validateFloatText(QStringLiteral("abc"), &floatValue).valid);
    QVERIFY(!ModbusValidator::validateFloatText(QStringLiteral("inf"), &floatValue).valid);
}

QTEST_MAIN(TestModbusValidator)
#include "tst_modbusvalidator.moc"
