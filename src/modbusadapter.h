#ifndef MODBUSADAPTER_H
#define MODBUSADAPTER_H

#include <QObject>
#include "modbus.h"
#include "registersmodel.h"
#include "rawdatamodel.h"
#include <QTimer>
#include "eutils.h"

class ModbusAdapter : public QObject
{
    Q_OBJECT
public:
     explicit ModbusAdapter(QObject *parent = 0);
     ~ModbusAdapter();
     void busMonitorRequestData(const uint8_t * data,int dataLen);
     void busMonitorResponseData(const uint8_t * data,int dataLen);

     void modbusConnectRTU(QString port, int baud, QChar parity, int dataBits, int stopBits, int timeOut=1);
     void modbusConnectTCP(QString ip, int port, int timeOut=1);
     void modbusDisConnect();
     RegistersModel *regModel;
     RawDataModel *rawModel;
     bool isConnected();
     int modbusMode() const;
     QString endpoint() const;
     bool isPolling() const;

     void setSlave(int slave);
     void setFunctionCode(int functionCode);
     void setStartAddr(int addr);
     void setNumOfRegs(int num);
     void setBaseAddr(int baseAddr);
     void addItems();
     void setReadOutputsBeforeWrite(bool readOutputsBeforeWrite);

     void setScanRate(int scanRate);
     void setTimeOut(int timeOut);
     void startPollTimer();
     void stopPollTimer();
     int packets();
     int errors();
     modbus_t * m_modbus;

private:
     bool modbusReadData(int slave, int functionCode, int startAddress, int noOfItems);
     bool modbusWriteData(int slave, int functionCode, int startAddress, int noOfItems);
     bool validateWritePayload(QString *error) const;
     bool validateProtocolContext(const char *operation, int functionCode, int slave,
                                  int startAddress, int noOfItems);
     bool m_connected;
     int m_ModBusMode;
     int m_slave;
     int m_functionCode;
     int m_startAddr;
     int m_baseAddr;

     int m_numOfRegs;
     int m_scanRate;
     QTimer *m_pollTimer;
     int m_packets;
     int m_errors;
     int m_consecutiveFailures;
     QString m_endpoint;
     int m_timeOut;
     bool m_transactionIsPending;
     bool m_readOutputsBeforeWrite;
     uint8_t *dest;
     uint16_t *dest16;

signals:
    void refreshView();
    void errorOccurred(const QString &message);
    void errorCleared();
    void transactionBusyChanged(bool busy);

public slots:
    void modbusTransaction();
    void resetCounters();

};

#endif // MODBUSADAPTER_H
