#include "modbuscommsettings.h"
#include "QsLog.h"
#include "eutils.h"

namespace {

bool hasUsableValue(QSettings *s, const QString &key, QVariant *value = nullptr)
{
    const QVariant v = s->value(key);
    if (!v.isValid() || v.isNull())
        return false;
    if (v.toString().trimmed().isEmpty())
        return false;
    if (value != nullptr)
        *value = v;
    return true;
}

QString readStringValue(QSettings *s, const QString &key, const QString &fallback)
{
    QVariant v;
    if (!hasUsableValue(s, key, &v))
        return fallback;
    return v.toString();
}

bool readIntValue(QSettings *s, const QString &key, int fallback, int *out)
{
    QVariant v;
    if (!hasUsableValue(s, key, &v))
        return false;
    bool ok = false;
    const int parsed = v.toString().trimmed().toInt(&ok);
    if (!ok)
        return false;
    *out = parsed;
    return true;
}

int readIntOrDefault(QSettings *s, const QString &key, int fallback)
{
    int value = fallback;
    if (!readIntValue(s, key, fallback, &value))
        return fallback;
    return value;
}

bool readBoolValue(QSettings *s, const QString &key, bool fallback)
{
    QVariant v;
    if (!hasUsableValue(s, key, &v))
        return fallback;
    const QString str = v.toString().trimmed().toLower();
    if (str == QLatin1String("true") || str == QLatin1String("1"))
        return true;
    if (str == QLatin1String("false") || str == QLatin1String("0"))
        return false;
    return fallback;
}

int readBoundedInt(QSettings *s, const QString &key, int fallback, int minimum, int maximum)
{
    const int value = readIntOrDefault(s, key, fallback);
    if (value < minimum || value > maximum)
        return fallback;
    return value;
}

}

ModbusCommSettings::ModbusCommSettings(const QString &fileName, Format format , QObject *parent)
    : QSettings(fileName, format, parent)
{
    this->loadSettings();
}

void  ModbusCommSettings::loadSettings()
{

    load(this);

}

void  ModbusCommSettings::saveSettings()
{

    save(this);

}

QString  ModbusCommSettings::TCPPort()
{
    return m_TCPPort;
}

void ModbusCommSettings::setTCPPort(QString tcpPort)
{
    m_TCPPort = tcpPort;
}

void ModbusCommSettings::setSlaveIP(QString IP)
{
    m_slaveIP = IP;
}

QString  ModbusCommSettings::slaveIP()
{
    return m_slaveIP;
}

QString  ModbusCommSettings::serialDev()
{
    return m_serialDev;
}

QString  ModbusCommSettings::serialPort()
{
    return m_serialPort;
}

QString  ModbusCommSettings::serialPortName()
{
    return m_serialPortName;
}

void ModbusCommSettings::setSerialPort(QString serialPort, QString serialDev)
{
    // Combined mode: a single full device name was supplied.
    if (serialDev.isEmpty()) {
        m_serialDev = serialPort;
        m_serialPort = serialPort;
        m_serialPortName = serialPort;
        return;
    }

    int serialPortNo;

    m_serialDev = serialDev;
    m_serialPort = serialPort;
    serialPortNo = serialPort.toInt();
    #ifdef Q_OS_WIN32
    if (serialPortNo > 9)
        m_serialPortName = "\\\\.\\COM" + serialPort;
    else
        m_serialPortName = "COM" + serialPort;
    #else
        m_serialPortName = serialDev;
        m_serialPortName += QStringLiteral("%1").arg(serialPort.toInt() - 1);
    #endif
}

QString  ModbusCommSettings::baud()
{
    return m_baud;
}

void ModbusCommSettings::setBaud(QString baud)
{
    m_baud = baud;
}

QString  ModbusCommSettings::dataBits()
{
    return m_dataBits;
}

void ModbusCommSettings::setDataBits(QString dataBits)
{
    m_dataBits = dataBits;
}

QString  ModbusCommSettings::stopBits()
{
    return m_stopBits;
}

void ModbusCommSettings::setStopBits(QString stopBits)
{
    m_stopBits = stopBits;
}

QString  ModbusCommSettings::parity()
{
    return m_parity;
}

void ModbusCommSettings::setParity(QString parity)
{
    m_parity = parity;
}

QString  ModbusCommSettings::maxNoOfLines()
{
    return m_maxNoOfLines;
}

void ModbusCommSettings::setMaxNoOfLines(QString maxNoOfLines)
{
    m_maxNoOfLines = maxNoOfLines;
}

QString  ModbusCommSettings::baseAddr()
{
    return m_baseAddr;
}

void ModbusCommSettings::setBaseAddr(QString baseAddr)
{
    m_baseAddr = baseAddr;
}

QString  ModbusCommSettings::timeOut()
{
    return m_timeOut;
}

void ModbusCommSettings::setTimeOut(QString timeOut)
{
    m_timeOut = timeOut;
}

int  ModbusCommSettings::endian()
{
    return m_endian;
}

void ModbusCommSettings::setEndian(int endian)
{
    m_endian = endian;
}

int  ModbusCommSettings::loggingLevel()
{
    return m_loggingLevel;
}

void ModbusCommSettings::setLoggingLevel(int loggingLevel)
{
    m_loggingLevel = loggingLevel;
}

bool  ModbusCommSettings::readOutputsBeforeWrite()
{
    return m_readOutputsBeforeWrite;
}

int ModbusCommSettings::modbusMode()
{
    return m_modbusMode;
}

void ModbusCommSettings::setModbusMode(int modbusMode)
{
    m_modbusMode = modbusMode;
}

int ModbusCommSettings::slaveID()
{
    return m_slaveID;
}

void ModbusCommSettings::setSlaveID(int slaveID)
{
    m_slaveID = slaveID;
}

int ModbusCommSettings::scanRate()
{
    return m_scanRate;
}

void ModbusCommSettings::setScanRate(int scanRate)
{
    m_scanRate = scanRate;
}

int ModbusCommSettings::functionCode()
{
    return m_functionCode;
}

void ModbusCommSettings::setFunctionCode(int functionCode)
{
    m_functionCode = functionCode;
}

int ModbusCommSettings::startAddr()
{
    return m_startAddr;
}

void ModbusCommSettings::setStartAddr(int startAddr)
{
    m_startAddr = startAddr;
}

int ModbusCommSettings::noOfRegs()
{
    return m_noOfRegs;
}

void ModbusCommSettings::setNoOfRegs(int noOfRegs)
{
    m_noOfRegs = noOfRegs;
}

int ModbusCommSettings::frmt()
{
    return m_frmt;
}

void ModbusCommSettings::setFrmt(int frmt)
{
    m_frmt = frmt;
}

int ModbusCommSettings::floatPrecision()
{
    return m_floatPrecision;
}

void ModbusCommSettings::setfloatPrecision(int precision)
{
    m_floatPrecision = precision;
}

void ModbusCommSettings::loadSession(QString fName)
{

    QSettings m_save_session(fName, QSettings::IniFormat, this);
    load(&m_save_session);
    if (m_save_session.status() != QSettings::NoError) {
        // load() already logged config_load_failed for this path.
    } else {
        QLOG_INFO() << "session_loaded path=" << fName
                    << "mode=" << m_modbusMode << "slave=" << m_slaveID
                    << "function_code=" << m_functionCode;
    }

}

void ModbusCommSettings::saveSession(QString fName)
{

    QSettings m_save_session(fName, QSettings::IniFormat, this);
    save(&m_save_session);
    if (m_save_session.status() != QSettings::NoError) {
        // save() already logged config_save_failed for this path.
    } else {
        QLOG_INFO() << "session_saved path=" << fName
                    << "mode=" << m_modbusMode << "slave=" << m_slaveID
                    << "function_code=" << m_functionCode;
    }

}

void ModbusCommSettings::load(QSettings *s)
{

    if (s->status() != QSettings::NoError) {
        QLOG_ERROR() << "config_load_failed path=" << s->fileName()
                     << "status=" << static_cast<int>(s->status());
    }

    // TCP
    const QString tcpPort = readStringValue(s, "TCP/TCPPort", "502");
    {
        bool ok = false;
        const int parsedPort = tcpPort.trimmed().toInt(&ok);
        if (!ok || parsedPort < 1 || parsedPort > 65535)
            m_TCPPort = "502";
        else
            m_TCPPort = QString::number(parsedPort);
    }
    m_slaveIP = readStringValue(s, "TCP/SlaveIP", "127.000.000.001");

    // Serial
    #ifdef Q_OS_WIN32
        m_serialDev = "COM";
    #else
        m_serialDev = readStringValue(s, "RTU/SerialDev", "/dev/ttyS");
    #endif

    const QString storedSerialPort = readStringValue(s, "RTU/SerialPort", "1");
    const QString storedSerialPortName = readStringValue(s, "RTU/SerialPortName", QString());
    if (storedSerialPort == QLatin1String("1")
            && !hasUsableValue(s, "RTU/SerialPort")) {
        m_serialPort = "1";
        setSerialPort(m_serialPort, m_serialDev);
    } else {
        m_serialPort = storedSerialPort;
        if (!storedSerialPortName.isEmpty()) {
            m_serialPortName = storedSerialPortName;
        } else {
            bool numeric = false;
            storedSerialPort.trimmed().toInt(&numeric);
            if (numeric)
                setSerialPort(m_serialPort, m_serialDev);
            else
                setSerialPort(m_serialPort);
        }
    }

    m_baud = readStringValue(s, "RTU/Baud", "9600");
    m_dataBits = readStringValue(s, "RTU/DataBits", "8");
    m_stopBits = readStringValue(s, "RTU/StopBits", "1");
    m_parity = readStringValue(s, "RTU/Parity", "None");

    // Var
    {
        const int maxLines = readIntOrDefault(s, "Var/MaxNoOfLines", 60);
        m_maxNoOfLines = QString::number(maxLines > 0 ? maxLines : 60);
    }
    m_baseAddr = readStringValue(s, "Var/BaseAddr", "1");
    {
        int timeout = readIntOrDefault(s, "Var/TimeOut", 1000);
        if (timeout > 0 && timeout < 50) // legacy seconds
            timeout *= 1000;
        if (timeout < 50)
            timeout = 1000;
        m_timeOut = QString::number(timeout);
    }
    m_loggingLevel = readBoundedInt(s, "Var/LoggingLevel", 2, 0, 6);
    m_readOutputsBeforeWrite = readBoolValue(s, "Var/ReadOutputsBeforeWrite", true);
    m_endian = readBoundedInt(s, "Var/Endian", 0, 0, 1);

    // Session
    m_modbusMode = readBoundedInt(s, "Session/ModBusMode", 0, 0, 1);
    m_slaveID = readBoundedInt(s, "Session/SlaveID", 1, 0, 255);
    m_scanRate = readIntOrDefault(s, "Session/ScanRate", 1000);
    if (m_scanRate <= 0)
        m_scanRate = 1000;
    m_functionCode = readBoundedInt(s, "Session/FunctionCode", 0,
                                    0, EUtils::ModbusFunctionCount() - 1);
    m_startAddr = readBoundedInt(s, "Session/StartAddr", 0, 0, 65535);
    m_noOfRegs = readIntOrDefault(s, "Session/NoOfRegs", 0);
    if (m_noOfRegs < 0)
        m_noOfRegs = 0;
    m_frmt = readBoundedInt(s, "Session/Format", 1, 0, 3);
    m_floatPrecision = readBoundedInt(s, "Session/FloatPrecision", 3, -1, 7);

    QLOG_DEBUG() << "config_loaded path=" << s->fileName()
                 << "serial=" << m_serialPortName << "baud=" << m_baud
                 << "ip=" << m_slaveIP << "tcp_port=" << m_TCPPort
                 << "logging_level=" << m_loggingLevel
                  << "timeout_ms=" << m_timeOut;

}

void ModbusCommSettings::save(QSettings *s)
{

    s->setValue("TCP/TCPPort",m_TCPPort);
    s->setValue("TCP/SlaveIP",m_slaveIP);
    s->setValue("RTU/SerialDev",m_serialDev);
    s->setValue("RTU/SerialPort",m_serialPort);
    s->setValue("RTU/SerialPortName",m_serialPortName);
    s->setValue("RTU/Baud",m_baud);
    s->setValue("RTU/DataBits",m_dataBits);
    s->setValue("RTU/StopBits",m_stopBits);
    s->setValue("RTU/Parity",m_parity);
    s->setValue("Var/MaxNoOfLines",m_maxNoOfLines);
    s->setValue("Var/BaseAddr",m_baseAddr);
    s->setValue("Var/TimeOut",m_timeOut);
    s->setValue("Var/LoggingLevel",m_loggingLevel);
    s->setValue("Var/ReadOutputsBeforeWrite",m_readOutputsBeforeWrite);
    s->setValue("Var/Endian",m_endian);
    s->setValue("Session/ModBusMode",m_modbusMode);
    s->setValue("Session/SlaveID",m_slaveID);
    s->setValue("Session/ScanRate",m_scanRate);
    s->setValue("Session/FunctionCode",m_functionCode);
    s->setValue("Session/StartAddr",m_startAddr);
    s->setValue("Session/NoOfRegs",m_noOfRegs);
    s->setValue("Session/Format",m_frmt);
    s->setValue("Session/FloatPrecision",m_floatPrecision);

    s->sync();
    if (s->status() != QSettings::NoError) {
        QLOG_ERROR() << "config_save_failed path=" << s->fileName()
                     << "status=" << static_cast<int>(s->status());
    }

}
