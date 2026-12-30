#include <QDebug>
#include <errno.h>
#include "eutils.h"

EUtils::EUtils()
{
}

QString EUtils::formatValue(int value,int frmt, bool is16Bit, bool isSigned=false)
{
    QString convertedValue;
    const quint16 bits = static_cast<quint16>(value);

    switch(frmt){

        case EUtils::Bin://Binary
        if (is16Bit)
            convertedValue = QString("%1").arg(bits,16,2,QLatin1Char('0'));
        else
            convertedValue = QString("%1").arg(value,0,2);
        break;

        case EUtils::Dec://Decimal - Unsigned Integer
            if (is16Bit) {
                if (isSigned)
                    convertedValue = QString("%1").arg(static_cast<qint16>(bits),0,10);
                else
                    convertedValue = QString("%1").arg(bits,0,10);
            } else {
                convertedValue = QString("%1").arg(value,0,10);
            }
        break;

        case EUtils::Hex://Hex
            if (is16Bit)
                convertedValue = QString("%1").arg(bits,4,16,QLatin1Char('0'));
            else
                convertedValue = QString("%1").arg(value,0,16);
        break;

        default://Default
        convertedValue = QString("%1").arg(value,0,10);

    }

    return convertedValue.toUpper();

}

QString EUtils::formatValue32(int valueHi, int valueLo, int endian = EUtils::Little, int precision = -1)
{
    union{
        struct{quint16 low, high;} reg;
        float value;
    } data;
    data.value = 0.0f;
    QString convertedValue;

    if (endian == EUtils::Little){
        data.reg.high = static_cast<quint16>(valueLo);
        data.reg.low = static_cast<quint16>(valueHi);
    }
    else if (endian == EUtils::Big){
        data.reg.high = static_cast<quint16>(valueHi);
        data.reg.low = static_cast<quint16>(valueLo);
    }

    convertedValue = QString("%1").arg(data.value, 0, 'G', precision);

    return convertedValue.toUpper();

}

QString EUtils::formatValue32(float value, int precision = -1)
{

    QString convertedValue;

    convertedValue = QString("%1").arg(value, 0, 'G', precision);

    return convertedValue.toUpper();

}

QString EUtils::libmodbus_strerror(int errnum)
{
    switch (errnum) {

        case EINVAL:
            return "Invalid argument (invalid socket descriptor or parameter)";

        case ETIMEDOUT:
            return "Timeout";

        case ECONNRESET:
            return "Connection reset";

        case ECONNREFUSED:
            return "Connection refused";

        case EADDRNOTAVAIL:
            return "Address not available";

        case ENETUNREACH:
            return "Network unreachable";

        case EHOSTUNREACH:
            return "Host unreachable";

        case EPIPE:
            return "Socket error";

        default://Default
            return modbus_strerror(errnum);

    }

}

