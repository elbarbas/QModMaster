#include "modbusvalidator.h"

#include <cmath>
#include "eutils.h"
#include "modbus.h"

namespace {

const int kMaxAddress = 65535;
const int kMinSigned16 = -32768;
const int kMaxSigned16 = 32767;

bool isPlaceholder(const QString &text)
{
    return text.isEmpty() || text == QLatin1String("-/-")
            || text == QLatin1String("-") || text == QLatin1String("x")
            || text == QLatin1String("X");
}

}

bool ModbusValidator::isSupportedFunctionCode(int functionCode)
{
    switch (functionCode) {
    case MODBUS_FC_READ_COILS:
    case MODBUS_FC_READ_DISCRETE_INPUTS:
    case MODBUS_FC_READ_HOLDING_REGISTERS:
    case MODBUS_FC_READ_INPUT_REGISTERS:
    case MODBUS_FC_WRITE_SINGLE_COIL:
    case MODBUS_FC_WRITE_SINGLE_REGISTER:
    case MODBUS_FC_WRITE_MULTIPLE_COILS:
    case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        return true;
    default:
        return false;
    }
}

int ModbusValidator::maxQuantityForFunction(int functionCode)
{
    switch (functionCode) {
    case MODBUS_FC_READ_COILS:
    case MODBUS_FC_READ_DISCRETE_INPUTS:
        return MODBUS_MAX_READ_BITS;
    case MODBUS_FC_READ_HOLDING_REGISTERS:
    case MODBUS_FC_READ_INPUT_REGISTERS:
        return MODBUS_MAX_READ_REGISTERS;
    case MODBUS_FC_WRITE_SINGLE_COIL:
    case MODBUS_FC_WRITE_SINGLE_REGISTER:
        return 1;
    case MODBUS_FC_WRITE_MULTIPLE_COILS:
        return MODBUS_MAX_WRITE_BITS;
    case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        return MODBUS_MAX_WRITE_REGISTERS;
    default:
        return 0;
    }
}

ModbusValidator::Result ModbusValidator::validateRequest(int functionCode, int startAddress,
                                                         int quantity, int format)
{
    if (!isSupportedFunctionCode(functionCode))
        return Result::fail(QStringLiteral("Unsupported Modbus function code."));

    if (startAddress < 0 || startAddress > kMaxAddress)
        return Result::fail(QStringLiteral("Start address is out of range."));

    const int maxQuantity = maxQuantityForFunction(functionCode);
    if (quantity < 1 || quantity > maxQuantity)
        return Result::fail(QStringLiteral("Quantity is out of range for this function."));

    const long long endAddress = static_cast<long long>(startAddress) + quantity - 1;
    if (endAddress > kMaxAddress)
        return Result::fail(QStringLiteral("Address range exceeds the Modbus address space."));

    if (format == EUtils::Float
            && (functionCode == MODBUS_FC_READ_HOLDING_REGISTERS
                || functionCode == MODBUS_FC_READ_INPUT_REGISTERS
                || functionCode == MODBUS_FC_WRITE_MULTIPLE_REGISTERS)) {
        if (quantity < 2 || (quantity % 2) != 0)
            return Result::fail(QStringLiteral("Float format requires an even quantity of at least two."));
    }

    return Result::ok();
}

ModbusValidator::Result ModbusValidator::validateRtu(const QString &port, int baud, QChar parity,
                                                     int dataBits, int stopBits, int timeoutSeconds)
{
    if (port.trimmed().isEmpty())
        return Result::fail(QStringLiteral("Serial port must not be blank."));
    if (baud <= 0)
        return Result::fail(QStringLiteral("Baud rate must be positive."));
    if (parity != QLatin1Char('N') && parity != QLatin1Char('E') && parity != QLatin1Char('O'))
        return Result::fail(QStringLiteral("Parity must be N, E, or O."));
    if (dataBits < 5 || dataBits > 8)
        return Result::fail(QStringLiteral("Data bits must be between 5 and 8."));
    if (stopBits < 1 || stopBits > 2)
        return Result::fail(QStringLiteral("Stop bits must be 1 or 2."));
    if (timeoutSeconds < 1)
        return Result::fail(QStringLiteral("Timeout must be at least 1 second."));

    return Result::ok();
}

ModbusValidator::Result ModbusValidator::validateTcp(const QString &ip, int port, int timeoutSeconds)
{
    QString normalized;
    if (!normalizeIPv4(ip, &normalized))
        return Result::fail(QStringLiteral("Invalid IPv4 address."));
    if (port < 1 || port > 65535)
        return Result::fail(QStringLiteral("TCP port must be between 1 and 65535."));
    if (timeoutSeconds < 1)
        return Result::fail(QStringLiteral("Timeout must be at least 1 second."));

    return Result::ok();
}

bool ModbusValidator::normalizeIPv4(const QString &ip, QString *normalized)
{
    const QString trimmed = ip.trimmed();
    if (trimmed.isEmpty())
        return false;

    const QStringList parts = trimmed.split(QLatin1Char('.'));
    if (parts.size() != 4)
        return false;

    QStringList octets;
    for (const QString &part : parts) {
        if (part.isEmpty())
            return false;

        int value = 0;
        for (const QChar ch : part) {
            const ushort digit = ch.unicode();
            if (digit < '0' || digit > '9')
                return false;
            value = value * 10 + static_cast<int>(digit - '0');
            if (value > 255)
                return false;
        }
        octets << QString::number(value);
    }

    if (normalized != nullptr)
        *normalized = octets.join(QLatin1Char('.'));
    return true;
}

ModbusValidator::Result ModbusValidator::validateScanRate(int scanRate)
{
    if (scanRate <= 0)
        return Result::fail(QStringLiteral("Scan rate must be positive."));
    return Result::ok();
}

ModbusValidator::Result ModbusValidator::validateCoilText(const QString &text, int *outValue)
{
    const QString trimmed = text.trimmed();
    if (trimmed == QLatin1String("0")) {
        if (outValue != nullptr)
            *outValue = 0;
        return Result::ok();
    }
    if (trimmed == QLatin1String("1")) {
        if (outValue != nullptr)
            *outValue = 1;
        return Result::ok();
    }
    return Result::fail(QStringLiteral("Coil value must be 0 or 1."));
}

ModbusValidator::Result ModbusValidator::validateRegisterText(const QString &text, int format,
                                                             bool is16Bit, bool isSigned,
                                                             int *outValue)
{
    const QString trimmed = text.trimmed();
    if (isPlaceholder(trimmed))
        return Result::fail(QStringLiteral("Register value is missing."));

    bool ok = false;
    int value = 0;

    switch (format) {
    case EUtils::Bin:
        for (const QChar ch : trimmed) {
            if (ch != QLatin1Char('0') && ch != QLatin1Char('1'))
                return Result::fail(QStringLiteral("Invalid binary value."));
        }
        value = trimmed.toInt(&ok, 2);
        if (!ok)
            return Result::fail(QStringLiteral("Invalid binary value."));
        if (!is16Bit) {
            if (value < 0 || value > 1)
                return Result::fail(QStringLiteral("Coil value must be 0 or 1."));
        } else if (value < 0 || value > kMaxAddress) {
            return Result::fail(QStringLiteral("Value is out of the 16-bit range."));
        }
        break;
    case EUtils::Dec:
        value = trimmed.toInt(&ok, 10);
        if (!ok)
            return Result::fail(QStringLiteral("Invalid decimal value."));
        if (isSigned) {
            if (value < kMinSigned16 || value > kMaxSigned16)
                return Result::fail(QStringLiteral("Value is out of the signed 16-bit range."));
        } else if (value < 0 || value > kMaxAddress) {
            return Result::fail(QStringLiteral("Value is out of the unsigned 16-bit range."));
        }
        break;
    case EUtils::Hex:
        value = trimmed.toInt(&ok, 16);
        if (!ok)
            return Result::fail(QStringLiteral("Invalid hexadecimal value."));
        if (value < 0 || value > kMaxAddress)
            return Result::fail(QStringLiteral("Value is out of the 16-bit range."));
        break;
    default:
        return Result::fail(QStringLiteral("Unsupported register format."));
    }

    if (outValue != nullptr)
        *outValue = value;
    return Result::ok();
}

ModbusValidator::Result ModbusValidator::validateFloatText(const QString &text, float *outValue)
{
    const QString trimmed = text.trimmed();
    if (isPlaceholder(trimmed))
        return Result::fail(QStringLiteral("Float value is missing."));

    bool ok = false;
    const float value = trimmed.toFloat(&ok);
    if (!ok || !std::isfinite(value))
        return Result::fail(QStringLiteral("Invalid float value."));

    if (outValue != nullptr)
        *outValue = value;
    return Result::ok();
}
