#ifndef MODBUSVALIDATOR_H
#define MODBUSVALIDATOR_H

#include <QChar>
#include <QString>

class ModbusValidator
{
public:
    struct Result
    {
        bool valid;
        QString error;

        Result() : valid(false) {}
        Result(bool ok, const QString &message) : valid(ok), error(message) {}

        static Result ok() { return Result(true, QString()); }
        static Result fail(const QString &message) { return Result(false, message); }
    };

    static bool isSupportedFunctionCode(int functionCode);
    static int maxQuantityForFunction(int functionCode);

    static Result validateRequest(int functionCode, int startAddress, int quantity, int format);

    static Result validateRtu(const QString &port, int baud, QChar parity,
                              int dataBits, int stopBits, int timeoutSeconds);
    static Result validateTcp(const QString &ip, int port, int timeoutSeconds);
    static bool normalizeIPv4(const QString &ip, QString *normalized);

    static Result validateScanRate(int scanRate);

    static Result validateCoilText(const QString &text, int *outValue);
    static Result validateRegisterText(const QString &text, int format,
                                       bool is16Bit, bool isSigned, int *outValue);
    static Result validateFloatText(const QString &text, float *outValue);
};

#endif // MODBUSVALIDATOR_H
