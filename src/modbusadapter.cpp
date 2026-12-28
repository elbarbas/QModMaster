#include <QtDebug>
#include "modbusadapter.h"
#include "modbusvalidator.h"

#include "QsLog.h"
#include <errno.h>
#include <QElapsedTimer>
#include <QVector>

namespace {

void busMonitorTrampoline(void *userData, modbus_t *ctx, modbus_direction_t direction,
                          const uint8_t *msg, int msgLength)
{
    Q_UNUSED(ctx)
    auto *adapter = static_cast<ModbusAdapter *>(userData);
    if (adapter == nullptr)
        return;

    if (direction == MODBUS_DIR_TX)
        adapter->busMonitorRequestData(msg, msgLength);
    else
        adapter->busMonitorResponseData(msg, msgLength);
}

union FloatRegisters {
    struct {
        quint16 low;
        quint16 high;
    } reg;
    float value;
};

} // namespace

ModbusAdapter::ModbusAdapter(QObject *parent) :
    QObject(parent),
    m_modbus(NULL),
    m_connected(false),
    m_ModBusMode(EUtils::None),
    m_slave(1),
    m_functionCode(EUtils::ReadCoils),
    m_startAddr(0),
    m_baseAddr(0),
    m_numOfRegs(0),
    m_scanRate(1000),
    m_pollTimer(NULL),
    m_packets(0),
    m_errors(0),
    m_consecutiveFailures(0),
    m_timeOut(0),
    m_transactionIsPending(false),
    m_readOutputsBeforeWrite(true),
    dest(NULL),
    dest16(NULL)
{
    regModel = new RegistersModel(this);
    rawModel = new RawDataModel(this);
    m_pollTimer = new QTimer(this);
    connect(m_pollTimer, SIGNAL(timeout()), this, SLOT(modbusTransaction()));
    connect(regModel, SIGNAL(refreshView()), this, SIGNAL(refreshView()));
    dest = static_cast<uint8_t *>(calloc(2000, sizeof(uint8_t)));
    dest16 = static_cast<uint16_t *>(calloc(125, sizeof(uint16_t)));
    if (dest == NULL || dest16 == NULL) {
        QLOG_FATAL() << "buffer_alloc_failed dest=" << static_cast<const void*>(dest)
                     << "dest16=" << static_cast<const void*>(dest16);
    }
}

ModbusAdapter::~ModbusAdapter()
{
    if (m_pollTimer != NULL)
        m_pollTimer->stop();
    modbusDisConnect();
    free(dest);
    free(dest16);
}

void ModbusAdapter::modbusConnectRTU(QString port, int baud, QChar parity, int dataBits, int stopBits, int timeOut)
{
    modbusDisConnect();

    QLOG_DEBUG() << "connect_attempt mode=RTU port=" << port << "baud=" << baud
                 << "parity=" << parity << "data_bits=" << dataBits
                 << "stop_bits=" << stopBits << "slave=" << m_slave
                 << "timeout_ms=" << timeOut;

    QString line = "Connecting to Serial Port [" + port + "]...";
    const ModbusValidator::Result check = ModbusValidator::validateRtu(
                port, baud, parity, dataBits, stopBits, timeOut);
    if (!check.valid) {
        QLOG_WARN() << "connect_rejected mode=RTU port=" << port
                    << "error=\"" << check.error << '"';
        emit errorOccurred(check.error);
        rawModel->addLine(EUtils::SysTimeStamp() + " - " + line + " Failed");
        return;
    }

    const QString trimmedPort = port.trimmed();
    m_timeOut = timeOut;

    m_modbus = modbus_new_rtu(trimmedPort.toLatin1().constData(), baud,
                              parity.toLatin1(), dataBits, stopBits);
    if (m_modbus == NULL) {
        const int savedErrno = errno;
        QLOG_ERROR() << "connect_failed mode=RTU stage=create_context port=" << trimmedPort
                     << "baud=" << baud << "slave=" << m_slave
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        emit errorOccurred(tr("Unable to create the libmodbus context."));
        rawModel->addLine(EUtils::SysTimeStamp() + " - " + line + " Failed");
        return;
    }

    if (modbus_set_slave(m_modbus, m_slave) == -1) {
        const int savedErrno = errno;
        modbus_free(m_modbus);
        m_modbus = NULL;
        QLOG_ERROR() << "connect_failed mode=RTU stage=set_slave port=" << trimmedPort
                     << "slave=" << m_slave
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        emit errorOccurred(tr("Invalid slave ID."));
        rawModel->addLine(EUtils::SysTimeStamp() + " - " + line + " Failed");
        return;
    }

    if (modbus_connect(m_modbus) == -1) {
        const int savedErrno = errno;
        modbus_free(m_modbus);
        m_modbus = NULL;
        QLOG_ERROR() << "connect_failed mode=RTU stage=connect port=" << trimmedPort
                     << "baud=" << baud << "parity=" << parity
                     << "data_bits=" << dataBits << "stop_bits=" << stopBits
                     << "slave=" << m_slave << "timeout_ms=" << timeOut
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        emit errorOccurred(tr("Connection failed\nCould not connect to serial port."));
        rawModel->addLine(EUtils::SysTimeStamp() + " - " + line + " Failed");
        return;
    }

    modbus_set_error_recovery(m_modbus, MODBUS_ERROR_RECOVERY_PROTOCOL);
    if (modbus_set_response_timeout(m_modbus, static_cast<uint32_t>(timeOut / 1000), static_cast<uint32_t>((timeOut % 1000) * 1000)) == -1) {
        const int savedErrno = errno;
        QLOG_WARN() << "connect_warning stage=response_timeout timeout_ms=" << timeOut
                    << "errno=" << savedErrno
                    << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
    }
    modbus_set_observe_callback(m_modbus, &busMonitorTrampoline, this);
    if (QsLogging::Logger::instance().loggingLevel() <= QsLogging::DebugLevel)
        modbus_set_debug(m_modbus, 1);

    m_connected = true;
    m_endpoint = trimmedPort;
    m_ModBusMode = EUtils::RTU;
    line += " OK";
    emit errorCleared();
    rawModel->addLine(EUtils::SysTimeStamp() + " - " + line);
    QLOG_INFO() << "connected mode=RTU port=" << trimmedPort << "baud=" << baud
                << "parity=" << parity << "data_bits=" << dataBits
                << "stop_bits=" << stopBits << "slave=" << m_slave
                << "timeout_ms=" << timeOut;
}

void ModbusAdapter::modbusConnectTCP(QString ip, int port, int timeOut)
{
    modbusDisConnect();

    QLOG_DEBUG() << "connect_attempt mode=TCP ip=" << ip << "port=" << port
                 << "timeout_ms=" << timeOut;

    QString line = "Connecting to IP : " + ip + ":" + QString::number(port);
    const ModbusValidator::Result check = ModbusValidator::validateTcp(ip, port, timeOut);
    QString strippedIP;
    if (!check.valid || !ModbusValidator::normalizeIPv4(ip, &strippedIP)) {
        const QString message = check.valid ? QStringLiteral("Invalid IPv4 address.") : check.error;
        QLOG_WARN() << "connect_rejected mode=TCP ip=" << ip << "port=" << port
                    << "error=\"" << message << '"';
        emit errorOccurred(message);
        rawModel->addLine(EUtils::SysTimeStamp() + " - " + line + " Failed");
        return;
    }

    m_timeOut = timeOut;

    m_modbus = modbus_new_tcp(strippedIP.toLatin1().constData(), port);
    if (m_modbus == NULL) {
        const int savedErrno = errno;
        QLOG_ERROR() << "connect_failed mode=TCP stage=create_context ip=" << strippedIP
                     << "port=" << port << "timeout_ms=" << timeOut
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        emit errorOccurred(tr("Unable to create the libmodbus context."));
        rawModel->addLine(EUtils::SysTimeStamp() + " - " + line + " Failed");
        return;
    }

    if (modbus_connect(m_modbus) == -1) {
        const int savedErrno = errno;
        modbus_free(m_modbus);
        m_modbus = NULL;
        QLOG_ERROR() << "connect_failed mode=TCP stage=connect ip=" << strippedIP
                     << "port=" << port << "timeout_ms=" << timeOut
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        emit errorOccurred(tr("Connection failed\nCould not connect to TCP port."));
        rawModel->addLine(EUtils::SysTimeStamp() + " - " + line + " Failed");
        return;
    }

    modbus_set_error_recovery(m_modbus, MODBUS_ERROR_RECOVERY_PROTOCOL);
    if (modbus_set_response_timeout(m_modbus, static_cast<uint32_t>(timeOut / 1000), static_cast<uint32_t>((timeOut % 1000) * 1000)) == -1) {
        const int savedErrno = errno;
        QLOG_WARN() << "connect_warning stage=response_timeout timeout_ms=" << timeOut
                    << "errno=" << savedErrno
                    << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
    }
    modbus_set_observe_callback(m_modbus, &busMonitorTrampoline, this);
    if (QsLogging::Logger::instance().loggingLevel() <= QsLogging::DebugLevel)
        modbus_set_debug(m_modbus, 1);

    m_connected = true;
    m_endpoint = strippedIP + ":" + QString::number(port);
    m_ModBusMode = EUtils::TCP;
    line += " OK";
    emit errorCleared();
    rawModel->addLine(EUtils::SysTimeStamp() + " - " + line);
    QLOG_INFO() << "connected mode=TCP ip=" << strippedIP << "port=" << port
                << "timeout_ms=" << timeOut;
}

void ModbusAdapter::modbusDisConnect()
{
    const bool wasConnected = m_connected;
    const bool hadContext = (m_modbus != NULL);
    const QString disconnectedEndpoint = m_endpoint;
    if (m_pollTimer != NULL)
        m_pollTimer->stop();

    if (!hadContext && !wasConnected) {
        QLOG_DEBUG() << "disconnected_noop";
        m_connected = false;
        m_endpoint.clear();
        m_ModBusMode = EUtils::None;
        return;
    }

    if (m_modbus != NULL) {
        modbus_set_observe_callback(m_modbus, NULL, NULL);
        if (m_connected)
            modbus_close(m_modbus);
        modbus_free(m_modbus);
        m_modbus = NULL;
    }

    m_connected = false;
    m_endpoint.clear();
    m_transactionIsPending = false;
    m_ModBusMode = EUtils::None;

    QLOG_INFO() << "disconnected was_connected=" << wasConnected
                << "endpoint=" << disconnectedEndpoint
                << "packets=" << m_packets << "errors=" << m_errors;
}

bool ModbusAdapter::isConnected()
{
    return m_connected;
}

int ModbusAdapter::modbusMode() const
{
    return m_ModBusMode;
}

QString ModbusAdapter::endpoint() const
{
    return m_endpoint;
}

bool ModbusAdapter::isPolling() const
{
    return m_pollTimer != NULL && m_pollTimer->isActive();
}

bool ModbusAdapter::validateProtocolContext(const char *operation, int functionCode,
                                            int slave, int startAddress, int noOfItems)
{
    const bool modeValid = (m_ModBusMode == EUtils::RTU || m_ModBusMode == EUtils::TCP);
    if (m_modbus != NULL && m_connected && modeValid)
        return true;

    QLOG_ERROR() << "protocol_context_invalid operation=" << operation
                 << "context=" << static_cast<const void *>(m_modbus)
                 << "connected=" << m_connected
                 << "mode=" << m_ModBusMode
                 << "endpoint=" << m_endpoint
                 << "slave=" << slave
                 << "function_code=0x" << QString::number(functionCode, 16)
                 << "start_addr=" << startAddress << "count=" << noOfItems;
    emit errorOccurred(tr("Not connected to a Modbus device. "
                          "The Modbus protocol context is invalid."));
    return false;
}

bool ModbusAdapter::validateWritePayload(QString *error) const
{
    if (error != NULL)
        error->clear();

    const int format = regModel->getFrmt();

    switch (m_functionCode) {
    case MODBUS_FC_WRITE_SINGLE_COIL: {
        int value = 0;
        if (!regModel->parsedValue(0, &value) || (value != 0 && value != 1)) {
            if (error != NULL)
                *error = QStringLiteral("Coil value must be 0 or 1.");
            return false;
        }
        return true;
    }
    case MODBUS_FC_WRITE_MULTIPLE_COILS: {
        for (int i = 0; i < m_numOfRegs; ++i) {
            int value = 0;
            if (!regModel->parsedValue(i, &value) || (value != 0 && value != 1)) {
                if (error != NULL)
                    *error = QStringLiteral("Coil values must all be 0 or 1.");
                return false;
            }
        }
        return true;
    }
    case MODBUS_FC_WRITE_SINGLE_REGISTER: {
        int value = 0;
        if (!regModel->parsedValue(0, &value)) {
            if (error != NULL)
                *error = QStringLiteral("Register value cannot be parsed.");
            return false;
        }
        return true;
    }
    case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        if (format == EUtils::Float) {
            const int endian = regModel->getEndian();
            if (endian != EUtils::Little && endian != EUtils::Big) {
                if (error != NULL)
                    *error = QStringLiteral("Invalid endianness.");
                return false;
            }
            for (int i = 0; i < m_numOfRegs / 2; ++i) {
                float value = 0.0f;
                if (!regModel->parsedFloatValue(i, &value)) {
                    if (error != NULL)
                        *error = QStringLiteral("Float register value cannot be parsed.");
                    return false;
                }
            }
        } else {
            for (int i = 0; i < m_numOfRegs; ++i) {
                int value = 0;
                if (!regModel->parsedValue(i, &value)) {
                    if (error != NULL)
                        *error = QStringLiteral("Register value cannot be parsed.");
                    return false;
                }
            }
        }
        return true;
    default:
        if (error != NULL)
            *error = QStringLiteral("Unsupported write function code.");
        return false;
    }
}

void ModbusAdapter::modbusTransaction()
{
    QElapsedTimer elapsed;
    elapsed.start();
    QLOG_DEBUG() << "transaction_start mode=" << m_ModBusMode
                 << "endpoint=" << m_endpoint
                 << "slave=" << m_slave << "function_code=0x" << QString::number(m_functionCode,16)
                 << "start_addr=" << m_startAddr << "count=" << m_numOfRegs;

    const ModbusValidator::Result requestCheck = ModbusValidator::validateRequest(
                m_functionCode, m_startAddr, m_numOfRegs, regModel->getFrmt());
    if (!requestCheck.valid) {
        QLOG_WARN() << "transaction_rejected function_code=0x"
                    << QString::number(m_functionCode,16)
                    << "start_addr=" << m_startAddr << "count=" << m_numOfRegs
                    << "error=\"" << requestCheck.error << '"';
        emit errorOccurred(requestCheck.error);
        return;
    }

    const bool isWrite = EUtils::ModbusIsWriteFunction(m_functionCode);
    if (isWrite) {
        QString payloadError;
        if (!validateWritePayload(&payloadError)) {
            QLOG_WARN() << "transaction_rejected reason=write_payload function_code=0x"
                        << QString::number(m_functionCode,16)
                        << "error=\"" << payloadError << '"';
            emit errorOccurred(payloadError);
            return;
        }
    }

    if (!validateProtocolContext("transaction", m_functionCode, m_slave,
                                 m_startAddr, m_numOfRegs))
        return;

    m_packets += 1;
    emit transactionBusyChanged(true);

    if (isWrite)
        modbusWriteData(m_slave, m_functionCode, m_startAddr, m_numOfRegs);
    else
        modbusReadData(m_slave, m_functionCode, m_startAddr, m_numOfRegs);

    emit transactionBusyChanged(false);

    QLOG_DEBUG() << "transaction_completed function_code=0x" << QString::number(m_functionCode,16)
                 << "duration_ms=" << elapsed.elapsed()
                 << "packets=" << m_packets << "errors=" << m_errors;

    emit refreshView();
}

bool ModbusAdapter::modbusReadData(int slave, int functionCode, int startAddress, int noOfItems)
{
    if (!validateProtocolContext("read", functionCode, slave, startAddress, noOfItems))
        return false;

    if (modbus_set_slave(m_modbus, slave) == -1) {
        const int savedErrno = errno;
        regModel->setNoValidValues();
        m_errors += 1;
        m_consecutiveFailures += 1;
        QLOG_WARN() << "set_slave_failed operation=read slave=" << slave
                    << "errno=" << savedErrno
                    << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        rawModel->addLine(EUtils::SysTimeStamp() + " - Error : "
                          + EUtils::libmodbus_strerror(savedErrno));
        emit errorOccurred(QString(tr("Read data failed.\nError : "))
                           + EUtils::libmodbus_strerror(savedErrno));
        return false;
    }

    int ret = -1;
    bool is16Bit = false;

    switch (functionCode) {
    case MODBUS_FC_READ_COILS:
        ret = modbus_read_bits(m_modbus, startAddress, noOfItems, dest);
        break;
    case MODBUS_FC_READ_DISCRETE_INPUTS:
        ret = modbus_read_input_bits(m_modbus, startAddress, noOfItems, dest);
        break;
    case MODBUS_FC_READ_HOLDING_REGISTERS:
        ret = modbus_read_registers(m_modbus, startAddress, noOfItems, dest16);
        is16Bit = true;
        break;
    case MODBUS_FC_READ_INPUT_REGISTERS:
        ret = modbus_read_input_registers(m_modbus, startAddress, noOfItems, dest16);
        is16Bit = true;
        break;
    default:
        emit errorOccurred(QStringLiteral("Unsupported read function code."));
        return false;
    }

    if (ret == noOfItems) {
        if (m_consecutiveFailures > 0) {
            QLOG_INFO() << "modbus_recovered operation=read consecutive_failures=" << m_consecutiveFailures
                        << "endpoint=" << m_endpoint;
            m_consecutiveFailures = 0;
        }
        QLOG_DEBUG() << "read_ok slave=" << slave
                     << "function_code=0x" << QString::number(functionCode,16)
                     << "start_addr=" << startAddress << "count=" << noOfItems
                     << "ret=" << ret << "endpoint=" << m_endpoint;
        if (regModel->getFrmt() != EUtils::Float) {
            for (int i = 0; i < noOfItems; ++i) {
                const int data = is16Bit ? dest16[i] : dest[i];
                regModel->setValue(i, data);
            }
        } else {
            for (int i = 0; i < noOfItems - 1; i += 2) {
                const int dataHi = is16Bit ? dest16[i] : dest[i];
                const int dataLo = is16Bit ? dest16[i + 1] : dest[i + 1];
                regModel->setValue32(i / 2, dataHi, dataLo);
            }
        }
        emit errorCleared();
        return true;
    }

    const int savedErrno = errno;
    regModel->setNoValidValues();
    m_errors += 1;

    QString errorMessage;
    if (ret < 0) {
        if (m_consecutiveFailures == 0) {
            QLOG_ERROR() << "read_failed slave=" << slave
                         << "function_code=0x" << QString::number(functionCode,16)
                         << "start_addr=" << startAddress << "count=" << noOfItems
                         << "ret=" << ret << "errno=" << savedErrno
                         << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"'
                         << "endpoint=" << m_endpoint;
        } else {
            QLOG_WARN() << "read_failed_repeated slave=" << slave
                        << "function_code=0x" << QString::number(functionCode,16)
                        << "ret=" << ret << "errno=" << savedErrno
                        << "suppressed_errors=" << m_consecutiveFailures
                        << "endpoint=" << m_endpoint;
        }
        m_consecutiveFailures += 1;
        rawModel->addLine(EUtils::SysTimeStamp() + " - Error : "
                          + EUtils::libmodbus_strerror(savedErrno));
        errorMessage = QString(tr("Read data failed.\nError : "))
                + EUtils::libmodbus_strerror(savedErrno);
    } else {
        if (m_consecutiveFailures == 0) {
            QLOG_ERROR() << "read_failed reason=count_mismatch slave=" << slave
                         << "function_code=0x" << QString::number(functionCode,16)
                         << "start_addr=" << startAddress
                         << "expected=" << noOfItems << "actual=" << ret
                         << "errno=" << savedErrno
                         << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"'
                         << "endpoint=" << m_endpoint;
        } else {
            QLOG_WARN() << "read_failed_repeated reason=count_mismatch slave=" << slave
                        << "expected=" << noOfItems << "actual=" << ret
                        << "suppressed_errors=" << m_consecutiveFailures
                        << "endpoint=" << m_endpoint;
        }
        m_consecutiveFailures += 1;
        rawModel->addLine(EUtils::SysTimeStamp()
                          + " - Number of registers returned does not match number of registers requested!. Error : "
                          + EUtils::libmodbus_strerror(savedErrno));
        errorMessage = QString(tr("Read data failed.\nNumber of registers returned does not match number of registers requested!. Error : "))
                + EUtils::libmodbus_strerror(savedErrno);
    }

    emit errorOccurred(errorMessage);
    const int flushRc = modbus_flush(m_modbus);
    QLOG_DEBUG() << "flush_after_read_failure rc=" << flushRc;
    return false;
}

bool ModbusAdapter::modbusWriteData(int slave, int functionCode, int startAddress, int noOfItems)
{
    if (!validateProtocolContext("write", functionCode, slave, startAddress, noOfItems))
        return false;

    if (modbus_set_slave(m_modbus, slave) == -1) {
        const int savedErrno = errno;
        regModel->setNoValidValues();
        m_errors += 1;
        m_consecutiveFailures += 1;
        QLOG_WARN() << "set_slave_failed operation=write slave=" << slave
                    << "errno=" << savedErrno
                    << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        rawModel->addLine(EUtils::SysTimeStamp() + " - Error : "
                          + EUtils::libmodbus_strerror(savedErrno));
        emit errorOccurred(QString(tr("Write data failed.\nError : "))
                           + EUtils::libmodbus_strerror(savedErrno));
        return false;
    }

    int ret = -1;

    auto payloadError = [this]() {
        regModel->setNoValidValues();
        m_errors += 1;
        m_consecutiveFailures += 1;
        emit errorOccurred(tr("Write data failed.\nInvalid value."));
        return false;
    };

    switch (functionCode) {
    case MODBUS_FC_WRITE_SINGLE_COIL: {
        int value = 0;
        if (!regModel->parsedValue(0, &value) || (value != 0 && value != 1))
            return payloadError();
        ret = modbus_write_bit(m_modbus, startAddress, value ? 1 : 0);
        noOfItems = 1;
        break;
    }
    case MODBUS_FC_WRITE_SINGLE_REGISTER: {
        int value = 0;
        if (!regModel->parsedValue(0, &value))
            return payloadError();
        ret = modbus_write_register(m_modbus, startAddress,
                                    static_cast<uint16_t>(value));
        noOfItems = 1;
        break;
    }
    case MODBUS_FC_WRITE_MULTIPLE_COILS: {
        QVector<uint8_t> data(noOfItems);
        for (int i = 0; i < noOfItems; ++i) {
            int value = 0;
            if (!regModel->parsedValue(i, &value) || (value != 0 && value != 1))
                return payloadError();
            data[i] = value ? 1 : 0;
        }
        ret = modbus_write_bits(m_modbus, startAddress, noOfItems, data.constData());
        break;
    }
    case MODBUS_FC_WRITE_MULTIPLE_REGISTERS: {
        QVector<uint16_t> data(noOfItems, 0);
        if (regModel->getFrmt() != EUtils::Float) {
            for (int i = 0; i < noOfItems; ++i) {
                int value = 0;
                if (!regModel->parsedValue(i, &value))
                    return payloadError();
                data[i] = static_cast<uint16_t>(value);
            }
        } else {
            FloatRegisters modelData;
            for (int i = 0; i < noOfItems - 1; i += 2) {
                float value = 0.0f;
                if (!regModel->parsedFloatValue(i / 2, &value))
                    return payloadError();
                modelData.value = value;
                if (regModel->getEndian() == EUtils::Big) {
                    data[i] = modelData.reg.high;
                    data[i + 1] = modelData.reg.low;
                } else {
                    data[i] = modelData.reg.low;
                    data[i + 1] = modelData.reg.high;
                }
            }
        }
        ret = modbus_write_registers(m_modbus, startAddress, noOfItems, data.constData());
        break;
    }
    default:
        emit errorOccurred(QStringLiteral("Unsupported write function code."));
        return false;
    }

    if (ret == noOfItems) {
        if (m_consecutiveFailures > 0) {
            QLOG_INFO() << "modbus_recovered operation=write consecutive_failures=" << m_consecutiveFailures
                        << "endpoint=" << m_endpoint;
            m_consecutiveFailures = 0;
        }
        QLOG_DEBUG() << "write_ok slave=" << slave
                     << "function_code=0x" << QString::number(functionCode,16)
                     << "start_addr=" << startAddress << "count=" << noOfItems
                     << "ret=" << ret << "endpoint=" << m_endpoint;
        rawModel->addLine(EUtils::SysTimeStamp() + " - values written correctly.");
        emit errorCleared();
        return true;
    }

    const int savedErrno = errno;
    regModel->setNoValidValues();
    m_errors += 1;

    QString errorMessage;
    if (ret < 0) {
        if (m_consecutiveFailures == 0) {
            QLOG_ERROR() << "write_failed slave=" << slave
                         << "function_code=0x" << QString::number(functionCode,16)
                         << "start_addr=" << startAddress << "count=" << noOfItems
                         << "ret=" << ret << "errno=" << savedErrno
                         << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"'
                         << "endpoint=" << m_endpoint;
        } else {
            QLOG_WARN() << "write_failed_repeated slave=" << slave
                        << "function_code=0x" << QString::number(functionCode,16)
                        << "ret=" << ret << "errno=" << savedErrno
                        << "suppressed_errors=" << m_consecutiveFailures
                        << "endpoint=" << m_endpoint;
        }
        m_consecutiveFailures += 1;
        rawModel->addLine(EUtils::SysTimeStamp() + " - Error : "
                          + EUtils::libmodbus_strerror(savedErrno));
        errorMessage = QString(tr("Write data failed.\nError : "))
                + EUtils::libmodbus_strerror(savedErrno);
    } else {
        if (m_consecutiveFailures == 0) {
            QLOG_ERROR() << "write_failed reason=count_mismatch slave=" << slave
                         << "function_code=0x" << QString::number(functionCode,16)
                         << "start_addr=" << startAddress
                         << "expected=" << noOfItems << "actual=" << ret
                         << "errno=" << savedErrno
                         << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"'
                         << "endpoint=" << m_endpoint;
        } else {
            QLOG_WARN() << "write_failed_repeated reason=count_mismatch slave=" << slave
                        << "expected=" << noOfItems << "actual=" << ret
                        << "suppressed_errors=" << m_consecutiveFailures
                        << "endpoint=" << m_endpoint;
        }
        m_consecutiveFailures += 1;
        rawModel->addLine(EUtils::SysTimeStamp()
                          + " - Number of registers returned does not match number of registers requested!. Error : "
                          + EUtils::libmodbus_strerror(savedErrno));
        errorMessage = QString(tr("Write data failed.\nNumber of registers returned does not match number of registers requested!. Error : "))
                + EUtils::libmodbus_strerror(savedErrno);
    }

    emit errorOccurred(errorMessage);
    const int flushRc = modbus_flush(m_modbus);
    QLOG_DEBUG() << "flush_after_write_failure rc=" << flushRc;
    return false;
}

void ModbusAdapter::busMonitorRequestData(const uint8_t * data, int dataLen)
{
    m_transactionIsPending = true;

    if (!rawModel->isAddLinesEnabled())
        return;

    QString line;
    line.reserve(dataLen * 4);

    char byteStr[8];
    for (int i = 0; i < dataLen; ++i) {
        snprintf(byteStr, sizeof(byteStr), "%.2X  ", data[i]);
        line += byteStr;
    }

    QLOG_DEBUG() << "tx_data len=" << dataLen << "mode=" << m_ModBusMode
                 << "data=\"" << line.trimmed() << '"';
    line = EUtils::TxTimeStamp(m_ModBusMode) + " - " + line;
    rawModel->addLine(line);
}

void ModbusAdapter::busMonitorResponseData(const uint8_t * data, int dataLen)
{
    m_transactionIsPending = false;

    if (!rawModel->isAddLinesEnabled())
        return;

    QString line;
    line.reserve(dataLen * 4);

    char byteStr[8];
    for (int i = 0; i < dataLen; ++i) {
        snprintf(byteStr, sizeof(byteStr), "%.2X  ", data[i]);
        line += byteStr;
    }

    QLOG_DEBUG() << "rx_data len=" << dataLen << "mode=" << m_ModBusMode
                 << "data=\"" << line.trimmed() << '"';
    line = EUtils::RxTimeStamp(m_ModBusMode) + " - " + line;
    rawModel->addLine(line);
}

void ModbusAdapter::setSlave(int slave)
{
    m_slave = slave;
}

void ModbusAdapter::setFunctionCode(int functionCode)
{
    m_functionCode = functionCode;
}

void ModbusAdapter::setStartAddr(int addr)
{
    m_startAddr = addr;
}

void ModbusAdapter::setBaseAddr(int baseAddr)
{
    m_baseAddr = baseAddr;
}

void ModbusAdapter::setNumOfRegs(int num)
{
    m_numOfRegs = num;
}

void ModbusAdapter::addItems()
{
    regModel->addItems(m_startAddr + m_baseAddr, m_numOfRegs,
                       EUtils::ModbusIsWriteFunction(m_functionCode));
    if (!m_connected || !m_readOutputsBeforeWrite)
        return;

    const ModbusValidator::Result writeCheck = ModbusValidator::validateRequest(
                m_functionCode, m_startAddr, m_numOfRegs, regModel->getFrmt());
    if (!writeCheck.valid) {
        QLOG_WARN() << "prewrite_read_rejected function_code=0x"
                    << QString::number(m_functionCode,16)
                    << "error=\"" << writeCheck.error << '"';
        emit errorOccurred(writeCheck.error);
        return;
    }

    int readFunction = 0;
    if (EUtils::ModbusIsWriteCoilsFunction(m_functionCode))
        readFunction = EUtils::ReadCoils;
    else if (EUtils::ModbusIsWriteRegistersFunction(m_functionCode))
        readFunction = EUtils::ReadHoldRegs;
    else
        return;

    const ModbusValidator::Result check = ModbusValidator::validateRequest(
                readFunction, m_startAddr, m_numOfRegs, regModel->getFrmt());
    if (!check.valid) {
        QLOG_WARN() << "prewrite_read_rejected function_code=0x"
                    << QString::number(m_functionCode,16)
                    << "error=\"" << check.error << '"';
        emit errorOccurred(check.error);
        return;
    }

    if (!validateProtocolContext("prewrite_read", readFunction, m_slave,
                                 m_startAddr, m_numOfRegs))
        return;

    QLOG_DEBUG() << "prewrite_read function_code=" << m_functionCode << "slave=" << m_slave
                 << "start_addr=" << m_startAddr << "count=" << m_numOfRegs;
    modbusReadData(m_slave, readFunction, m_startAddr, m_numOfRegs);
    emit refreshView();
}

void ModbusAdapter::setScanRate(int scanRate)
{
    m_scanRate = scanRate;
}

void ModbusAdapter::resetCounters()
{
    QLOG_DEBUG() << "counters_reset prev_packets=" << m_packets << "prev_errors=" << m_errors;
    m_packets = 0;
    m_errors = 0;
    m_consecutiveFailures = 0;
    emit refreshView();
}

int ModbusAdapter::packets()
{
    return m_packets;
}

int ModbusAdapter::errors()
{
    return m_errors;
}

void ModbusAdapter::startPollTimer()
{
    const ModbusValidator::Result check = ModbusValidator::validateScanRate(m_scanRate);
    if (!check.valid) {
        QLOG_WARN() << "poll_timer_rejected interval_ms=" << m_scanRate
                    << "error=\"" << check.error << '"';
        emit errorOccurred(check.error);
        return;
    }
    QLOG_DEBUG() << "poll_timer_started interval_ms=" << m_scanRate;
    m_pollTimer->start(m_scanRate);
}

void ModbusAdapter::stopPollTimer()
{
    QLOG_DEBUG() << "poll_timer_stopped packets=" << m_packets << "errors=" << m_errors;
    m_pollTimer->stop();
}

void ModbusAdapter::setTimeOut(int timeOut)
{
    m_timeOut = timeOut;
}

void ModbusAdapter::setReadOutputsBeforeWrite(bool readOutputsBeforeWrite)
{
    m_readOutputsBeforeWrite = readOutputsBeforeWrite;
}
