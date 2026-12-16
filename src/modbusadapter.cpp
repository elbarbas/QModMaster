#include <QApplication>
#include <QtDebug>
#include "modbusadapter.h"
#include "mainwindow.h"

#include "QsLog.h"
#include <errno.h>
#include <QElapsedTimer>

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

} // namespace

ModbusAdapter::ModbusAdapter(QObject *parent) :
    QObject(parent),
    m_modbus(NULL)
{
    regModel=new RegistersModel(this);
    rawModel=new RawDataModel(this);
    m_connected = false;
    m_ModBusMode = EUtils::None;
    m_pollTimer = new QTimer(this);
    m_timeOut = 0;
    m_transactionIsPending = false;
    m_packets = 0;
    m_errors = 0;
    m_consecutiveFailures = 0;
    m_readOutputsBeforeWrite = true;
    connect(m_pollTimer,SIGNAL(timeout()),this,SLOT(modbusTransaction()));
    connect(regModel,SIGNAL(refreshView()),this,SIGNAL(refreshView()));
    //setup memory for data
    dest = (uint8_t *) malloc(2000 * sizeof(uint8_t));
    memset(dest, 0, 2000 * sizeof(uint8_t));
    dest16 = (uint16_t *) malloc(125 * sizeof(uint16_t));
    memset(dest16, 0, 125 * sizeof(uint16_t));
    if (dest == NULL || dest16 == NULL) {
        QLOG_FATAL() << "buffer_alloc_failed dest=" << static_cast<const void*>(dest)
                     << "dest16=" << static_cast<const void*>(dest16);
    }

}

ModbusAdapter::~ModbusAdapter()
{
    if (m_modbus != NULL)
        modbus_set_observe_callback(m_modbus, NULL, NULL);
    free(dest);
    free(dest16);
}

void ModbusAdapter::modbusConnectRTU(QString port, int baud, QChar parity, int dataBits, int stopBits, int timeOut)
{
    //Modbus RTU connect
    QString line;
    modbusDisConnect();

    QLOG_DEBUG() << "connect_attempt mode=RTU port=" << port << "baud=" << baud
                 << "parity=" << parity << "data_bits=" << dataBits
                 << "stop_bits=" << stopBits << "slave=" << m_slave
                 << "timeout_s=" << timeOut;

    m_modbus = modbus_new_rtu(port.toLatin1().constData(),baud,parity.toLatin1(),dataBits,stopBits);
    line = "Connecting to Serial Port [" + port + "]...";

    m_timeOut = timeOut;

    if(m_modbus == NULL){
        const int savedErrno = errno;
        mainWin->showUpInfoBar(tr("Unable to create the libmodbus context."), InfoBar::Error);
        QLOG_ERROR() << "connect_failed mode=RTU stage=create_context port=" << port
                     << "baud=" << baud << "slave=" << m_slave
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        return;
    }
    else if(modbus_set_slave(m_modbus, m_slave) == -1){
        const int savedErrno = errno;
        modbus_free(m_modbus);
        m_modbus = NULL;
        mainWin->showUpInfoBar(tr("Invalid slave ID."), InfoBar::Error);
        QLOG_ERROR() << "connect_failed mode=RTU stage=set_slave port=" << port
                     << "slave=" << m_slave
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        return;
    }
    else if(modbus_connect(m_modbus) == -1) {
        const int savedErrno = errno;
        modbus_free(m_modbus);
        m_modbus = NULL;
        mainWin->showUpInfoBar(tr("Connection failed\nCould not connect to serial port."), InfoBar::Error);
        QLOG_ERROR() << "connect_failed mode=RTU stage=connect port=" << port
                     << "baud=" << baud << "parity=" << parity
                     << "data_bits=" << dataBits << "stop_bits=" << stopBits
                     << "slave=" << m_slave << "timeout_s=" << timeOut
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        m_connected = false;
        line += "Failed";
    }
    else {
        //error recovery mode
        modbus_set_error_recovery(m_modbus, MODBUS_ERROR_RECOVERY_PROTOCOL);
        //response_timeout;
        modbus_set_response_timeout(m_modbus, timeOut, 0);
        modbus_set_observe_callback(m_modbus, &busMonitorTrampoline, this);
        if (QsLogging::Logger::instance().loggingLevel() <= QsLogging::DebugLevel)
            modbus_set_debug(m_modbus, 1);
        m_connected = true;
        m_endpoint = port;
        line += "OK";
        mainWin->hideInfoBar();
        QLOG_INFO() << "connected mode=RTU port=" << port << "baud=" << baud
                    << "parity=" << parity << "data_bits=" << dataBits
                    << "stop_bits=" << stopBits << "slave=" << m_slave
                    << "timeout_s=" << timeOut;
    }

    m_ModBusMode = EUtils::RTU;

    //Add line to raw data model
    line = EUtils::SysTimeStamp() + " - " + line;
    rawModel->addLine(line);

}

void ModbusAdapter::modbusConnectTCP(QString ip, int port, int timeOut)
{
    //Modbus TCP connect
    QString strippedIP = "";
    QString line;
    modbusDisConnect();

    QLOG_DEBUG() << "connect_attempt mode=TCP ip=" << ip << "port=" << port
                 << "timeout_s=" << timeOut;

    line = "Connecting to IP : " + ip + ":" + QString::number(port);
    strippedIP = stripIP(ip);
    if (strippedIP == ""){
        mainWin->showUpInfoBar(tr("Connection failed\nBlank IP Address."), InfoBar::Error);
        if (ip.trimmed().isEmpty()) {
            QLOG_WARN() << "invalid_ip reason=blank port=" << port;
        } else {
            QLOG_WARN() << "invalid_ip reason=malformed_format ip=" << ip << "port=" << port;
        }
        return;
    }
    else {
        m_modbus = modbus_new_tcp(strippedIP.toLatin1().constData(), port);
        mainWin->hideInfoBar();
    }

    m_timeOut = timeOut;

    if(m_modbus == NULL){
        const int savedErrno = errno;
        mainWin->showUpInfoBar(tr("Unable to create the libmodbus context."), InfoBar::Error);
        QLOG_ERROR() << "connect_failed mode=TCP stage=create_context ip=" << strippedIP
                     << "port=" << port << "timeout_s=" << timeOut
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        return;
    }
    else if(modbus_connect(m_modbus) == -1) {
        const int savedErrno = errno;
        modbus_free(m_modbus);
        m_modbus = NULL;
        mainWin->showUpInfoBar(tr("Connection failed\nCould not connect to TCP port."), InfoBar::Error);
        QLOG_ERROR() << "connect_failed mode=TCP stage=connect ip=" << strippedIP
                     << "port=" << port << "timeout_s=" << timeOut
                     << "errno=" << savedErrno
                     << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
        m_connected = false;
        line += " Failed";
    }
    else {
        //error recovery mode
        modbus_set_error_recovery(m_modbus, MODBUS_ERROR_RECOVERY_PROTOCOL);
        //response_timeout;
        modbus_set_response_timeout(m_modbus, timeOut, 0);
        modbus_set_observe_callback(m_modbus, &busMonitorTrampoline, this);
        if (QsLogging::Logger::instance().loggingLevel() <= QsLogging::DebugLevel)
            modbus_set_debug(m_modbus, 1);
        m_connected = true;
        m_endpoint = strippedIP + ":" + QString::number(port);
        line += " OK";
        mainWin->hideInfoBar();
        QLOG_INFO() << "connected mode=TCP ip=" << strippedIP << "port=" << port
                    << "timeout_s=" << timeOut;
    }

    m_ModBusMode = EUtils::TCP;

    //Add line to raw data model
    line = EUtils::SysTimeStamp() + " - " + line;
    rawModel->addLine(line);

}


void ModbusAdapter::modbusDisConnect()
{
    //Modbus disconnect

    const bool wasConnected = m_connected;
    const bool hadContext = (m_modbus != NULL);
    const QString disconnectedEndpoint = m_endpoint;
    if (!hadContext && !wasConnected) {
        QLOG_DEBUG() << "disconnected_noop";
        m_ModBusMode = EUtils::None;
        return;
    }

    if(m_modbus) {
        modbus_set_observe_callback(m_modbus, NULL, NULL);
        if (m_connected){
            modbus_close(m_modbus);
            modbus_free(m_modbus);
        }
        m_modbus = NULL;
    }

    m_connected = false;
    m_endpoint.clear();

    m_ModBusMode = EUtils::None;

    QLOG_INFO() << "disconnected was_connected=" << wasConnected
                << "endpoint=" << disconnectedEndpoint
                << "packets=" << m_packets << "errors=" << m_errors;

}

bool ModbusAdapter::isConnected()
{
    //Modbus is connected

    return m_connected;
}

void ModbusAdapter::modbusTransaction()
{
    //Modbus request data

    QElapsedTimer elapsed;
    elapsed.start();
    QLOG_DEBUG() << "transaction_start mode=" << m_ModBusMode
                 << "endpoint=" << m_endpoint
                 << "slave=" << m_slave << "function_code=0x" << QString::number(m_functionCode,16)
                 << "start_addr=" << m_startAddr << "count=" << m_numOfRegs;

    QApplication::setOverrideCursor(Qt::WaitCursor);

    switch(m_functionCode)
    {
            case MODBUS_FC_READ_COILS:
            case MODBUS_FC_READ_DISCRETE_INPUTS:
            case MODBUS_FC_READ_HOLDING_REGISTERS:
            case MODBUS_FC_READ_INPUT_REGISTERS:
                    m_packets += 1;
                    modbusReadData(m_slave,m_functionCode,m_startAddr,m_numOfRegs);
                    break;

            case MODBUS_FC_WRITE_SINGLE_COIL:
            case MODBUS_FC_WRITE_SINGLE_REGISTER:
            case MODBUS_FC_WRITE_MULTIPLE_COILS:
            case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
                    m_packets += 1;
                    modbusWriteData(m_slave,m_functionCode,m_startAddr,m_numOfRegs);
                    break;
            default:
                    QLOG_WARN() << "unknown_function_code_ignored function_code=0x" << QString::number(m_functionCode,16)
                                << "slave=" << m_slave << "start_addr=" << m_startAddr << "count=" << m_numOfRegs;
                    break;
    }

    QApplication::setOverrideCursor(Qt::ArrowCursor);

    QLOG_DEBUG() << "transaction_completed function_code=0x" << QString::number(m_functionCode,16)
                 << "duration_ms=" << elapsed.elapsed()
                 << "packets=" << m_packets << "errors=" << m_errors;

    emit(refreshView());

}

void ModbusAdapter::modbusReadData(int slave, int functionCode, int startAddress, int noOfItems)
{

    if(m_modbus == NULL) {
        QLOG_ERROR() << "read_failed reason=not_connected slave=" << slave
                     << "function_code=0x" << QString::number(functionCode,16)
                     << "start_addr=" << startAddress << "count=" << noOfItems
                     << "endpoint=" << m_endpoint;
        return;
    }

    int ret = -1; //return value from read functions
    bool is16Bit = false;

    if (modbus_set_slave(m_modbus, slave) == -1) {
        const int savedErrno = errno;
        QLOG_WARN() << "set_slave_failed operation=read slave=" << slave
                    << "errno=" << savedErrno
                    << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
    }
    //request data from modbus
    switch(functionCode)
    {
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
                    break;
    }

    if(ret == noOfItems)
    {
        if (m_consecutiveFailures > 0) {
            QLOG_INFO() << "modbus_recovered operation=read consecutive_failures=" << m_consecutiveFailures
                        << "endpoint=" << m_endpoint;
            m_consecutiveFailures = 0;
        }
        QLOG_DEBUG() << "read_ok slave=" << slave
                     << "function_code=0x" << QString::number(functionCode,16)
                     << "start_addr=" << startAddress << "count=" << noOfItems
                     << "ret=" << ret << "endpoint=" << m_endpoint;
        if (regModel->getFrmt() != EUtils::Float)
        {
            for(int i = 0; i < noOfItems; ++i)
            {
                int data = is16Bit ? dest16[i] : dest[i];
                regModel->setValue(i,data);
            }
        }
        else//read float values
        {
            for(int i = 0; i < noOfItems - 1; i+=2)
            {
                int dataHi = is16Bit ? dest16[i] : dest[i];
                int dataLo = is16Bit ? dest16[i+1] : dest[i+1];
                regModel->setValue32(i/2,dataHi,dataLo);
            }
        }

            mainWin->hideInfoBar();
    }
    else
    {

        const int savedErrno = errno;
        regModel->setNoValidValues();
        m_errors += 1;

        QString line = "";
        if(ret < 0) {
                line = QString("Error : ") +  EUtils::libmodbus_strerror(savedErrno);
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
                rawModel->addLine(EUtils::SysTimeStamp() + " - " + line);
                line = QString(tr("Read data failed.\nError : ")) +  EUtils::libmodbus_strerror(savedErrno);
        }
        else {
                line = QString("Number of registers returned does not match number of registers requested!. Error : ")  +  EUtils::libmodbus_strerror(savedErrno);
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
                rawModel->addLine(EUtils::SysTimeStamp() + " - " + line);
                line = QString(tr("Read data failed.\nNumber of registers returned does not match number of registers requested!. Error : "))  +  EUtils::libmodbus_strerror(savedErrno);
        }

        mainWin->showUpInfoBar(line, InfoBar::Error);
        const int flushRc = modbus_flush(m_modbus); //flush data
        QLOG_DEBUG() << "flush_after_read_failure rc=" << flushRc;
     }

}

void ModbusAdapter::modbusWriteData(int slave, int functionCode, int startAddress, int noOfItems)
{

    if(m_modbus == NULL) {
        QLOG_ERROR() << "write_failed reason=not_connected slave=" << slave
                     << "function_code=0x" << QString::number(functionCode,16)
                     << "start_addr=" << startAddress << "count=" << noOfItems
                     << "endpoint=" << m_endpoint;
        return;
    }

    int ret = -1; //return value from functions

    union{
        struct{qint16 low, high;} reg;
        float value;
    } modelData;

    if (modbus_set_slave(m_modbus, slave) == -1) {
        const int savedErrno = errno;
        QLOG_WARN() << "set_slave_failed operation=write slave=" << slave
                    << "errno=" << savedErrno
                    << "error=\"" << EUtils::libmodbus_strerror(savedErrno) << '"';
    }
    //request data from modbus
    switch(functionCode)
    {
            case MODBUS_FC_WRITE_SINGLE_COIL:
                    ret = modbus_write_bit(m_modbus, startAddress,regModel->value(0));
                    noOfItems = 1;
                    break;

            case MODBUS_FC_WRITE_SINGLE_REGISTER:
                    ret = modbus_write_register( m_modbus, startAddress,regModel->value(0));
                    noOfItems = 1;
                    break;

            case MODBUS_FC_WRITE_MULTIPLE_COILS:
            {
                    uint8_t * data = new uint8_t[noOfItems];
                    for(int i = 0; i < noOfItems; ++i)
                    {
                            data[i] = regModel->value(i);
                    }
                    ret = modbus_write_bits(m_modbus, startAddress, noOfItems, data);
                    delete[] data;
                    break;
            }
            case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
            {
                 if (regModel->getFrmt() != EUtils::Float) {
                    uint16_t * data = new uint16_t[noOfItems];
                    for(int i = 0; i < noOfItems; ++i)
                    {
                            data[i] = regModel->value(i);
                    }
                    ret = modbus_write_registers(m_modbus, startAddress, noOfItems, data);
                    delete[] data;
                    break;
                 }
                 else { //write float values
                        uint16_t * data = new uint16_t[noOfItems];
                        for(int i = 0; i < noOfItems - 1; i+=2)
                        {
                                modelData.value = regModel->floatValue(i/2);
                                if (regModel->getEndian() == EUtils::Little){
                                    data[i] = modelData.reg.low;
                                    data[i+1] = modelData.reg.high;
                                }
                                else if (regModel->getEndian() == EUtils::Big){
                                    data[i] = modelData.reg.high;
                                    data[i+1] = modelData.reg.low;
                                }
                        }
                        ret = modbus_write_registers(m_modbus, startAddress, noOfItems, data);
                        delete[] data;
                        break;
                }
            }

            default:
                    break;
    }

    //update data model
    if(ret == noOfItems)
    {
        if (m_consecutiveFailures > 0) {
            QLOG_INFO() << "modbus_recovered operation=write consecutive_failures=" << m_consecutiveFailures
                        << "endpoint=" << m_endpoint;
            m_consecutiveFailures = 0;
        }
        QLOG_DEBUG() << "write_ok slave=" << slave
                     << "function_code=0x" << QString::number(functionCode,16)
                     << "start_addr=" << startAddress << "count=" << noOfItems
                     << "ret=" << ret << "endpoint=" << m_endpoint;
        //values written correctly
        rawModel->addLine(EUtils::SysTimeStamp() + " - values written correctly.");
        mainWin->hideInfoBar();
    }
    else
    {

        const int savedErrno = errno;
        regModel->setNoValidValues();
        m_errors += 1;

        QString line;
        if(ret < 0) {
                line = QString("Error : ") +  EUtils::libmodbus_strerror(savedErrno);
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
                rawModel->addLine(EUtils::SysTimeStamp() + " - " + line);
                line = QString(tr("Write data failed.\nError : ")) +  EUtils::libmodbus_strerror(savedErrno);
        }
        else {
                line = QString("Number of registers returned does not match number of registers requested!. Error : ")  +  EUtils::libmodbus_strerror(savedErrno);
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
                rawModel->addLine(EUtils::SysTimeStamp() + " - " + line);
                line = QString(tr("Write data failed.\nNumber of registers returned does not match number of registers requested!. Error : "))  +  EUtils::libmodbus_strerror(savedErrno);
         }

        mainWin->showUpInfoBar(line, InfoBar::Error);
        const int flushRc = modbus_flush(m_modbus); //flush data
        QLOG_DEBUG() << "flush_after_write_failure rc=" << flushRc;
     }

}

void ModbusAdapter::busMonitorRequestData(const uint8_t * data, int dataLen)
{

    //Request Raw data from port - Update raw data model

    m_transactionIsPending = true;

    if (!rawModel->isAddLinesEnabled())
        return;

    QString line;
    line.reserve(dataLen * 4);

    char byteStr[8];
    for(int i = 0; i < dataLen; ++i ) {
        snprintf(byteStr, sizeof(byteStr), "%.2X  ", data[i]);
        line += byteStr;
    }

    QLOG_DEBUG() << "tx_data len=" << dataLen << "mode=" << m_ModBusMode << "data=\"" << line.trimmed() << '"';
    line = EUtils::TxTimeStamp(m_ModBusMode) + " - " + line;

    rawModel->addLine(line);

}
void ModbusAdapter::busMonitorResponseData(const uint8_t * data, int dataLen)
{

    //Response Raw data from port - Update raw data model

    m_transactionIsPending = false;

    if (!rawModel->isAddLinesEnabled())
        return;

    QString line;
    line.reserve(dataLen * 4);

    char byteStr[8];
    for(int i = 0; i < dataLen; ++i ) {
        snprintf(byteStr, sizeof(byteStr), "%.2X  ", data[i]);
        line += byteStr;
    }

    QLOG_DEBUG() << "rx_data len=" << dataLen << "mode=" << m_ModBusMode << "data=\"" << line.trimmed() << '"';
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
    //TODO - fix base addr
    regModel->addItems(m_startAddr + m_baseAddr, m_numOfRegs, EUtils::ModbusIsWriteFunction(m_functionCode));
    //If it is a write function -> read registers
    if (!m_connected || !m_readOutputsBeforeWrite)
        return;
    else if (EUtils::ModbusIsWriteCoilsFunction(m_functionCode)){
        QLOG_DEBUG() << "prewrite_read function_code=" << m_functionCode << "slave=" << m_slave
                     << "start_addr=" << m_startAddr << "count=" << m_numOfRegs;
        modbusReadData(m_slave,EUtils::ReadCoils,m_startAddr,m_numOfRegs);
        emit(refreshView());
    }
    else if (EUtils::ModbusIsWriteRegistersFunction(m_functionCode)){
        QLOG_DEBUG() << "prewrite_read function_code=" << m_functionCode << "slave=" << m_slave
                     << "start_addr=" << m_startAddr << "count=" << m_numOfRegs;
        modbusReadData(m_slave,EUtils::ReadHoldRegs,m_startAddr,m_numOfRegs);
        emit(refreshView());
    }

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
    emit(refreshView());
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

QString ModbusAdapter::stripIP(QString ip)
{
    //Strip zero's from IP
    QStringList ipBytes;
    QString res = "";
    int i;

    ipBytes = ip.split(".");
    if (ipBytes.size() == 4){
        res = QString("").setNum(ipBytes[0].toInt());
        i = 1;
        while (i <  ipBytes.size()){
            res = res + "." + QString("").setNum(ipBytes[i].toInt());
            i++;
        }
        return res;
    }
    else
        return "";

}

void ModbusAdapter::setReadOutputsBeforeWrite(bool readOutputsBeforeWrite){

    m_readOutputsBeforeWrite = readOutputsBeforeWrite;

}
