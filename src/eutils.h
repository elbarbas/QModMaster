#ifndef EUTILS_H
#define EUTILS_H

#include <QString>
#include <QMap>
#include <QTime>
#include "modbus.h"

static const QString ModbusFunctionNames[]={"Read Coils (0x01)","Read Discrete Inputs (0x02)","Read Holding Registers (0x03)",
                               "Read Input Registers (0x04)","Write Single Coil (0x05)","Write Single Register (0x06)",
                               "Write Multiple Coils (0x0f)","Write Multiple Registers (0x10)","Report Server ID (0x11)"};
static const int ModbusFunctionCodes[]={0x1,0x2,0x3,0x4,0x5,0x6,0xf,0x10,0x11};
static const QString ModbusModeStamp[]={"[RTU]>","[TCP]>",""};

class EUtils
{
private:
    EUtils();

public:

    static QString ModbusDataTypeName(int fCode)
    {
            switch(fCode)
            {
            case MODBUS_FC_READ_COILS:
            case MODBUS_FC_WRITE_SINGLE_COIL:
            case MODBUS_FC_WRITE_MULTIPLE_COILS:
                    return "Coil (binary)";
            case MODBUS_FC_READ_DISCRETE_INPUTS:
                    return "Discrete Input (binary)";
            case MODBUS_FC_READ_HOLDING_REGISTERS:
            case MODBUS_FC_WRITE_SINGLE_REGISTER:
            case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
                    return "Holding Register (16 bit)";
            case MODBUS_FC_READ_INPUT_REGISTERS:
                    return "Input Register (16 bit)";
            default:
                    break;
            }
            return "Unknown";
    }

    static bool ModbusIsWriteFunction(int fCode)
    {
            switch(fCode)
            {
            case MODBUS_FC_READ_COILS:
            case MODBUS_FC_READ_DISCRETE_INPUTS:
            case MODBUS_FC_READ_HOLDING_REGISTERS:
            case MODBUS_FC_READ_INPUT_REGISTERS:
                return false;

            case MODBUS_FC_WRITE_SINGLE_COIL:
            case MODBUS_FC_WRITE_MULTIPLE_COILS:
            case MODBUS_FC_WRITE_SINGLE_REGISTER:
            case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
                 return true;

            default:
                    break;
            }
            return false;
    }

    static bool ModbusIsWriteCoilsFunction(int fCode)
    {
            switch(fCode)
            {
            case MODBUS_FC_READ_COILS:
            case MODBUS_FC_READ_DISCRETE_INPUTS:
            case MODBUS_FC_READ_HOLDING_REGISTERS:
            case MODBUS_FC_READ_INPUT_REGISTERS:
            case MODBUS_FC_WRITE_SINGLE_REGISTER:
            case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
                return false;

            case MODBUS_FC_WRITE_SINGLE_COIL:
            case MODBUS_FC_WRITE_MULTIPLE_COILS:
                 return true;

            default:
                    break;
            }
            return false;
    }

    static bool ModbusIsWriteRegistersFunction(int fCode)
    {
            switch(fCode)
            {
            case MODBUS_FC_READ_COILS:
            case MODBUS_FC_READ_DISCRETE_INPUTS:
            case MODBUS_FC_READ_HOLDING_REGISTERS:
            case MODBUS_FC_READ_INPUT_REGISTERS:
            case MODBUS_FC_WRITE_SINGLE_COIL:
            case MODBUS_FC_WRITE_MULTIPLE_COILS:
                return false;

            case MODBUS_FC_WRITE_SINGLE_REGISTER:
            case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
                 return true;

            default:
                    break;
            }
            return false;
    }

    static int ModbusFunctionCount()
    {
        return static_cast<int>(sizeof(ModbusFunctionCodes) / sizeof(ModbusFunctionCodes[0]));
    }

    static QString ModbusFunctionName(int index)
    {
        if (index < 0 || index >= ModbusFunctionCount())
            return "Unknown";
        return ModbusFunctionNames[index];
    }

    static int ModbusFunctionCode(int index)
    {
        if (index < 0 || index >= ModbusFunctionCount())
            return 0;
        return ModbusFunctionCodes[index];
    }

    static QString ModeStamp(int md)
    {
        if (md < 0 || md >= static_cast<int>(sizeof(ModbusModeStamp) / sizeof(ModbusModeStamp[0])))
            return QString();
        return ModbusModeStamp[md];
    }

    static QString TxTimeStamp(int md)
    {
        return (ModeStamp(md) + "Tx > " + QTime::currentTime().toString("HH:mm:ss:zzz"));
    }

    static QString RxTimeStamp(int md)
    {
        return (ModeStamp(md) + "Rx > " + QTime::currentTime().toString("HH:mm:ss:zzz"));
    }

    static QString SysTimeStamp()
    {
        return ("Sys > " + QTime::currentTime().toString("HH:mm:ss:zzz"));
    }

    static QChar parity(QString p)
    {
        //the first char is what we need
        if (p.isEmpty())
            return QChar();
        return p.at(0);
    }

    static QString endianness(int endian)
    {
        switch (endian)
        {
        case 0:
            return "Little";
        case 1:
            return "Big";
        default:
            return "N/A";
        }
    }

    static enum {RTU = 0, TCP = 1, None = 2} ModbusMode;

    static enum {Bin = 2, Dec = 10, Float = 11, Hex = 16} NumberFormat;
    static enum {Little =0, Big = 1} Endianness;

    static enum {ReadCoils = 0x1, ReadDisInputs = 0x2,
                ReadHoldRegs = 0x3, ReadInputRegs = 0x4,
                WriteSingleCoil = 0x5, WriteSingleReg = 0x6,
                WriteMultiCoils = 0xf, WriteMultiRegs = 0x10} FunctionCodes;

    static QString formatValue(int value,int frmt, bool is16Bit, bool isSigned);

    static QString formatValue32(int valueHi, int valueLo, int endian, int precision);
    static QString formatValue32(float value,  int precision);

    static QString libmodbus_strerror(int errnum);

};

#endif // EUTILS_H
