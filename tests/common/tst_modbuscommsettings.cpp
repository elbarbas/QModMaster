#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <QSettings>
#include <QFile>

#include "modbuscommsettings.h"

class TestModbusCommSettings : public QObject
{
    Q_OBJECT
private slots:
    void defaultsForMissingFile();
    void explicitLoadOfAllValues();
    void defaultsForEmptyAndZeroKeys();
    void corruptIniFileFallsBackToDefaults();
    void outOfRangeValuesAreSanitized();
    void saveAndLoadRoundTrip();
    void sessionRoundTrip();
    void serialPortNameForms();
};

namespace {

QString uniqueFile(const QTemporaryDir &dir, const QString &name)
{
    return dir.filePath(name);
}

void setIniValues(const QString &path, const QMap<QString, QVariant> &values)
{
    QSettings writer(path, QSettings::IniFormat);
    for (auto it = values.constBegin(); it != values.constEnd(); ++it)
        writer.setValue(it.key(), it.value());
    writer.sync();
}

QString expectedDefaultSerialDev()
{
#ifdef Q_OS_WIN32
    return QStringLiteral("COM");
#else
    return QStringLiteral("/dev/ttyS");
#endif
}

QString expectedDefaultSerialPortName()
{
#ifdef Q_OS_WIN32
    return QStringLiteral("COM1");
#else
    return QStringLiteral("/dev/ttyS0");
#endif
}

}

void TestModbusCommSettings::defaultsForMissingFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ModbusCommSettings settings(uniqueFile(dir, QStringLiteral("missing.ini")));

    QCOMPARE(settings.TCPPort(), QStringLiteral("502"));
    QCOMPARE(settings.slaveIP(), QStringLiteral("127.000.000.001"));
    QCOMPARE(settings.serialDev(), expectedDefaultSerialDev());
    QCOMPARE(settings.serialPort(), QStringLiteral("1"));
    QCOMPARE(settings.serialPortName(), expectedDefaultSerialPortName());
    QCOMPARE(settings.baud(), QStringLiteral("9600"));
    QCOMPARE(settings.dataBits(), QStringLiteral("8"));
    QCOMPARE(settings.stopBits(), QStringLiteral("1"));
    QCOMPARE(settings.parity(), QStringLiteral("None"));
    QCOMPARE(settings.maxNoOfLines(), QStringLiteral("60"));
    QCOMPARE(settings.baseAddr(), QStringLiteral("1"));
    QCOMPARE(settings.timeOut(), QStringLiteral("0"));
    QCOMPARE(settings.endian(), 0);
    QCOMPARE(settings.loggingLevel(), 2);
    QVERIFY(settings.readOutputsBeforeWrite());
    QCOMPARE(settings.modbusMode(), 0);
    QCOMPARE(settings.slaveID(), 1);
    QCOMPARE(settings.scanRate(), 1000);
    QCOMPARE(settings.functionCode(), 0);
    QCOMPARE(settings.startAddr(), 0);
    QCOMPARE(settings.noOfRegs(), 0);
    QCOMPARE(settings.frmt(), 1);
    QCOMPARE(settings.floatPrecision(), 3);
}

void TestModbusCommSettings::explicitLoadOfAllValues()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = uniqueFile(dir, QStringLiteral("explicit.ini"));
#ifdef Q_OS_WIN32
    const QString storedSerialName = QStringLiteral("COM4");
#else
    const QString storedSerialName = QStringLiteral("/dev/ttyUSB3");
#endif
    setIniValues(path, {
        {QStringLiteral("TCP/TCPPort"), QStringLiteral("1600")},
        {QStringLiteral("TCP/SlaveIP"), QStringLiteral("10.1.2.3")},
        {QStringLiteral("RTU/SerialDev"), QStringLiteral("/dev/ttyUSB")},
        {QStringLiteral("RTU/SerialPort"), QStringLiteral("4")},
        {QStringLiteral("RTU/SerialPortName"), storedSerialName},
        {QStringLiteral("RTU/Baud"), QStringLiteral("38400")},
        {QStringLiteral("RTU/DataBits"), QStringLiteral("7")},
        {QStringLiteral("RTU/StopBits"), QStringLiteral("2")},
        {QStringLiteral("RTU/Parity"), QStringLiteral("Odd")},
        {QStringLiteral("Var/MaxNoOfLines"), QStringLiteral("200")},
        {QStringLiteral("Var/BaseAddr"), QStringLiteral("50")},
        {QStringLiteral("Var/TimeOut"), QStringLiteral("9")},
        {QStringLiteral("Var/LoggingLevel"), QStringLiteral("4")},
        {QStringLiteral("Var/ReadOutputsBeforeWrite"), QStringLiteral("false")},
        {QStringLiteral("Var/Endian"), QStringLiteral("1")},
        {QStringLiteral("Session/ModBusMode"), QStringLiteral("1")},
        {QStringLiteral("Session/SlaveID"), QStringLiteral("8")},
        {QStringLiteral("Session/ScanRate"), QStringLiteral("250")},
        {QStringLiteral("Session/FunctionCode"), QStringLiteral("6")},
        {QStringLiteral("Session/StartAddr"), QStringLiteral("40")},
        {QStringLiteral("Session/NoOfRegs"), QStringLiteral("12")},
        {QStringLiteral("Session/Format"), QStringLiteral("3")},
        {QStringLiteral("Session/FloatPrecision"), QStringLiteral("4")}
    });

    ModbusCommSettings settings(path);
    QCOMPARE(settings.TCPPort(), QStringLiteral("1600"));
    QCOMPARE(settings.slaveIP(), QStringLiteral("10.1.2.3"));
#ifdef Q_OS_WIN32
    QCOMPARE(settings.serialDev(), QStringLiteral("COM"));
#else
    QCOMPARE(settings.serialDev(), QStringLiteral("/dev/ttyUSB"));
#endif
    QCOMPARE(settings.serialPort(), QStringLiteral("4"));
    QCOMPARE(settings.serialPortName(), storedSerialName);
    QCOMPARE(settings.baud(), QStringLiteral("38400"));
    QCOMPARE(settings.dataBits(), QStringLiteral("7"));
    QCOMPARE(settings.stopBits(), QStringLiteral("2"));
    QCOMPARE(settings.parity(), QStringLiteral("Odd"));
    QCOMPARE(settings.maxNoOfLines(), QStringLiteral("200"));
    QCOMPARE(settings.baseAddr(), QStringLiteral("50"));
    QCOMPARE(settings.timeOut(), QStringLiteral("9"));
    QCOMPARE(settings.loggingLevel(), 4);
    QCOMPARE(settings.readOutputsBeforeWrite(), false);
    QCOMPARE(settings.endian(), 1);
    QCOMPARE(settings.modbusMode(), 1);
    QCOMPARE(settings.slaveID(), 8);
    QCOMPARE(settings.scanRate(), 250);
    QCOMPARE(settings.functionCode(), 6);
    QCOMPARE(settings.startAddr(), 40);
    QCOMPARE(settings.noOfRegs(), 12);
    QCOMPARE(settings.frmt(), 3);
    QCOMPARE(settings.floatPrecision(), 4);
}

void TestModbusCommSettings::defaultsForEmptyAndZeroKeys()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = uniqueFile(dir, QStringLiteral("empty.ini"));
    setIniValues(path, {
        {QStringLiteral("TCP/TCPPort"), QString()},
        {QStringLiteral("TCP/SlaveIP"), QString()},
        {QStringLiteral("RTU/SerialDev"), QString()},
        {QStringLiteral("RTU/SerialPort"), QString()},
        {QStringLiteral("RTU/Baud"), QString()},
        {QStringLiteral("RTU/DataBits"), QString()},
        {QStringLiteral("RTU/StopBits"), QString()},
        {QStringLiteral("RTU/Parity"), QString()},
        {QStringLiteral("Var/MaxNoOfLines"), QStringLiteral("0")},
        {QStringLiteral("Var/BaseAddr"), QString()},
        {QStringLiteral("Var/TimeOut"), QString()},
        {QStringLiteral("Var/LoggingLevel"), QString()},
        {QStringLiteral("Var/ReadOutputsBeforeWrite"), QString()},
        {QStringLiteral("Var/Endian"), QString()},
        {QStringLiteral("Session/ModBusMode"), QString()},
        {QStringLiteral("Session/SlaveID"), QString()},
        {QStringLiteral("Session/ScanRate"), QStringLiteral("0")},
        {QStringLiteral("Session/FunctionCode"), QString()},
        {QStringLiteral("Session/StartAddr"), QString()},
        {QStringLiteral("Session/NoOfRegs"), QString()},
        {QStringLiteral("Session/Format"), QString()},
        {QStringLiteral("Session/FloatPrecision"), QString()}
    });

    ModbusCommSettings settings(path);
    QCOMPARE(settings.TCPPort(), QStringLiteral("502"));
    QCOMPARE(settings.slaveIP(), QStringLiteral("127.000.000.001"));
    QCOMPARE(settings.serialDev(), expectedDefaultSerialDev());
    QCOMPARE(settings.serialPort(), QStringLiteral("1"));
    QCOMPARE(settings.serialPortName(), expectedDefaultSerialPortName());
    QCOMPARE(settings.baud(), QStringLiteral("9600"));
    QCOMPARE(settings.dataBits(), QStringLiteral("8"));
    QCOMPARE(settings.stopBits(), QStringLiteral("1"));
    QCOMPARE(settings.parity(), QStringLiteral("None"));
    QCOMPARE(settings.maxNoOfLines(), QStringLiteral("60"));
    QCOMPARE(settings.baseAddr(), QStringLiteral("1"));
    QCOMPARE(settings.timeOut(), QStringLiteral("0"));
    QCOMPARE(settings.loggingLevel(), 2);
    QVERIFY(settings.readOutputsBeforeWrite());
    QCOMPARE(settings.endian(), 0);
    QCOMPARE(settings.modbusMode(), 0);
    QCOMPARE(settings.slaveID(), 1);
    QCOMPARE(settings.scanRate(), 1000);
    QCOMPARE(settings.functionCode(), 0);
    QCOMPARE(settings.startAddr(), 0);
    QCOMPARE(settings.noOfRegs(), 0);
    QCOMPARE(settings.frmt(), 1);
    QCOMPARE(settings.floatPrecision(), 3);
}

void TestModbusCommSettings::corruptIniFileFallsBackToDefaults()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = uniqueFile(dir, QStringLiteral("corrupt.ini"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("this is not a valid ini file\n[Broken\nkey===\xff\xfe\n");
    file.close();

    ModbusCommSettings settings(path);
    QCOMPARE(settings.TCPPort(), QStringLiteral("502"));
    QCOMPARE(settings.slaveIP(), QStringLiteral("127.000.000.001"));
    QCOMPARE(settings.serialPort(), QStringLiteral("1"));
    QCOMPARE(settings.baud(), QStringLiteral("9600"));
    QCOMPARE(settings.timeOut(), QStringLiteral("0"));
    QCOMPARE(settings.scanRate(), 1000);
    QCOMPARE(settings.frmt(), 1);
    QCOMPARE(settings.loggingLevel(), 2);
}

void TestModbusCommSettings::outOfRangeValuesAreSanitized()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = uniqueFile(dir, QStringLiteral("invalid.ini"));
    setIniValues(path, {
        {QStringLiteral("Var/TimeOut"), QStringLiteral("-5")},
        {QStringLiteral("Var/LoggingLevel"), QStringLiteral("99")},
        {QStringLiteral("Var/Endian"), QStringLiteral("7")},
        {QStringLiteral("Session/ModBusMode"), QStringLiteral("9")},
        {QStringLiteral("Session/FunctionCode"), QStringLiteral("999")},
        {QStringLiteral("Session/ScanRate"), QStringLiteral("-100")},
        {QStringLiteral("Session/Format"), QStringLiteral("42")},
        {QStringLiteral("Session/SlaveID"), QStringLiteral("999")},
        {QStringLiteral("Var/MaxNoOfLines"), QStringLiteral("-2")},
        {QStringLiteral("Session/StartAddr"), QStringLiteral("70000")},
        {QStringLiteral("Session/NoOfRegs"), QStringLiteral("-3")},
        {QStringLiteral("Session/FloatPrecision"), QStringLiteral("100")},
        {QStringLiteral("TCP/TCPPort"), QStringLiteral("70000")},
        {QStringLiteral("Var/ReadOutputsBeforeWrite"), QStringLiteral("notabool")}
    });

    ModbusCommSettings settings(path);
    QCOMPARE(settings.timeOut(), QStringLiteral("0"));
    QCOMPARE(settings.loggingLevel(), 2);
    QCOMPARE(settings.endian(), 0);
    QCOMPARE(settings.modbusMode(), 0);
    QCOMPARE(settings.functionCode(), 0);
    QCOMPARE(settings.scanRate(), 1000);
    QCOMPARE(settings.frmt(), 1);
    QCOMPARE(settings.slaveID(), 1);
    QCOMPARE(settings.maxNoOfLines(), QStringLiteral("60"));
    QCOMPARE(settings.startAddr(), 0);
    QCOMPARE(settings.noOfRegs(), 0);
    QCOMPARE(settings.floatPrecision(), 3);
    QCOMPARE(settings.TCPPort(), QStringLiteral("502"));
    QVERIFY(settings.readOutputsBeforeWrite());
}

void TestModbusCommSettings::saveAndLoadRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = uniqueFile(dir, QStringLiteral("roundtrip.ini"));

    {
        ModbusCommSettings settings(path);
        settings.setTCPPort(QStringLiteral("1502"));
        settings.setSlaveIP(QStringLiteral("192.168.1.44"));
        settings.setSerialPort(QStringLiteral("3"), QStringLiteral("/dev/ttyS"));
        settings.setBaud(QStringLiteral("19200"));
        settings.setDataBits(QStringLiteral("7"));
        settings.setStopBits(QStringLiteral("2"));
        settings.setParity(QStringLiteral("Even"));
        settings.setMaxNoOfLines(QStringLiteral("120"));
        settings.setBaseAddr(QStringLiteral("101"));
        settings.setTimeOut(QStringLiteral("5"));
        settings.setLoggingLevel(4);
        settings.setEndian(1);
        settings.setModbusMode(1);
        settings.setSlaveID(9);
        settings.setScanRate(250);
        settings.setFunctionCode(7);
        settings.setStartAddr(123);
        settings.setNoOfRegs(10);
        settings.setFrmt(2);
        settings.setfloatPrecision(5);
        settings.saveSettings();
    }

    ModbusCommSettings loaded(path);
    QCOMPARE(loaded.TCPPort(), QStringLiteral("1502"));
    QCOMPARE(loaded.slaveIP(), QStringLiteral("192.168.1.44"));
#ifdef Q_OS_WIN32
    QCOMPARE(loaded.serialDev(), QStringLiteral("COM"));
#else
    QCOMPARE(loaded.serialDev(), QStringLiteral("/dev/ttyS"));
#endif
    QCOMPARE(loaded.serialPort(), QStringLiteral("3"));
#ifdef Q_OS_WIN32
    QCOMPARE(loaded.serialPortName(), QStringLiteral("COM3"));
#else
    QCOMPARE(loaded.serialPortName(), QStringLiteral("/dev/ttyS2"));
#endif
    QCOMPARE(loaded.baud(), QStringLiteral("19200"));
    QCOMPARE(loaded.dataBits(), QStringLiteral("7"));
    QCOMPARE(loaded.stopBits(), QStringLiteral("2"));
    QCOMPARE(loaded.parity(), QStringLiteral("Even"));
    QCOMPARE(loaded.maxNoOfLines(), QStringLiteral("120"));
    QCOMPARE(loaded.baseAddr(), QStringLiteral("101"));
    QCOMPARE(loaded.timeOut(), QStringLiteral("5"));
    QCOMPARE(loaded.loggingLevel(), 4);
    QCOMPARE(loaded.endian(), 1);
    QCOMPARE(loaded.readOutputsBeforeWrite(), true);
    QCOMPARE(loaded.modbusMode(), 1);
    QCOMPARE(loaded.slaveID(), 9);
    QCOMPARE(loaded.scanRate(), 250);
    QCOMPARE(loaded.functionCode(), 7);
    QCOMPARE(loaded.startAddr(), 123);
    QCOMPARE(loaded.noOfRegs(), 10);
    QCOMPARE(loaded.frmt(), 2);
    QCOMPARE(loaded.floatPrecision(), 5);
}

void TestModbusCommSettings::sessionRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString sessionPath = uniqueFile(dir, QStringLiteral("session.ses"));
    const QString configPath = uniqueFile(dir, QStringLiteral("config.ini"));

    ModbusCommSettings settings(configPath);
    settings.setModbusMode(1);
    settings.setSlaveID(17);
    settings.setScanRate(300);
    settings.setFunctionCode(5);
    settings.setStartAddr(42);
    settings.setNoOfRegs(8);
    settings.setFrmt(3);
    settings.setfloatPrecision(2);
    settings.saveSession(sessionPath);

    settings.setModbusMode(0);
    settings.setSlaveID(1);
    settings.setScanRate(1000);
    settings.setFunctionCode(0);
    settings.setStartAddr(0);
    settings.setNoOfRegs(0);
    settings.setFrmt(1);
    settings.setfloatPrecision(3);

    settings.loadSession(sessionPath);
    QCOMPARE(settings.modbusMode(), 1);
    QCOMPARE(settings.slaveID(), 17);
    QCOMPARE(settings.scanRate(), 300);
    QCOMPARE(settings.functionCode(), 5);
    QCOMPARE(settings.startAddr(), 42);
    QCOMPARE(settings.noOfRegs(), 8);
    QCOMPARE(settings.frmt(), 3);
    QCOMPARE(settings.floatPrecision(), 2);
}

void TestModbusCommSettings::serialPortNameForms()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = uniqueFile(dir, QStringLiteral("serial.ini"));
    ModbusCommSettings settings(path);

    settings.setSerialPort(QStringLiteral("/dev/ttyUSB7"));
    QCOMPARE(settings.serialDev(), QStringLiteral("/dev/ttyUSB7"));
    QCOMPARE(settings.serialPort(), QStringLiteral("/dev/ttyUSB7"));
    QCOMPARE(settings.serialPortName(), QStringLiteral("/dev/ttyUSB7"));

    settings.setSerialPort(QStringLiteral("3"), QStringLiteral("/dev/ttyS"));
    QCOMPARE(settings.serialDev(), QStringLiteral("/dev/ttyS"));
    QCOMPARE(settings.serialPort(), QStringLiteral("3"));
#ifdef Q_OS_WIN32
    QCOMPARE(settings.serialPortName(), QStringLiteral("COM3"));
#else
    QCOMPARE(settings.serialPortName(), QStringLiteral("/dev/ttyS2"));
#endif

    settings.setSerialPort(QStringLiteral("12"), QStringLiteral("/dev/ttyS"));
    QCOMPARE(settings.serialDev(), QStringLiteral("/dev/ttyS"));
    QCOMPARE(settings.serialPort(), QStringLiteral("12"));
#ifdef Q_OS_WIN32
    QCOMPARE(settings.serialPortName(), QStringLiteral("\\\\.\\COM12"));
#else
    QCOMPARE(settings.serialPortName(), QStringLiteral("/dev/ttyS11"));
#endif

    // Combined form survives save/load on POSIX; portable fields stay intact.
    settings.setSerialPort(QStringLiteral("/dev/ttyACM3"));
    settings.saveSettings();
    ModbusCommSettings loaded(path);
    QCOMPARE(loaded.serialPort(), QStringLiteral("/dev/ttyACM3"));
    QCOMPARE(loaded.serialPortName(), QStringLiteral("/dev/ttyACM3"));
#ifndef Q_OS_WIN32
    QCOMPARE(loaded.serialDev(), QStringLiteral("/dev/ttyACM3"));
#endif
}

QTEST_MAIN(TestModbusCommSettings)
#include "tst_modbuscommsettings.moc"
