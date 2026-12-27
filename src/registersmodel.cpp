#include "registersmodel.h"
#include "QsLog.h"
#include <QStandardItem>
#include <QtDebug>

#include "eutils.h"
#include "modbusvalidator.h"

RegistersModel::RegistersModel(QObject *parent) :
    QObject(parent),
    model(new QStandardItemModel(0, 0, this)),
    m_startAddress(0),
    m_noOfItems(0),
    m_firstRow(0),
    m_lastRow(-1),
    m_is16Bit(false),
    m_isSigned(false),
    m_startAddrBase(10),
    m_frmt(EUtils::Dec),
    m_endian(EUtils::Little),
    m_floatPrecision(3),
    m_regDataDelegate(new RegistersDataDelegate(0))
{
}

int RegistersModel::cellCount() const
{
    if (m_noOfItems <= 0)
        return 0;
    if (m_noOfItems == 1)
        return 1;
    if (m_frmt == EUtils::Float)
        return m_noOfItems / 2;
    return m_noOfItems;
}

bool RegistersModel::cellPosition(int idx, int *row, int *col) const
{
    if (idx < 0 || idx >= cellCount())
        return false;
    if (m_noOfItems == 1) {
        *row = 0;
        *col = 0;
    } else {
        *row = idx / 10;
        *col = idx % 10;
    }
    return true;
}

void RegistersModel::addItems(int startAddress, int noOfItems, bool valueIsEditable)
{
    const int normalizedCount = noOfItems > 0 ? noOfItems : 0;

    QLOG_TRACE() << "Registers Model Address = " << startAddress
                 << " , noOfItems = " << noOfItems;

    clearInternal();
    m_startAddress = startAddress;
    m_noOfItems = normalizedCount;

    if (m_noOfItems == 0) {
        emit refreshView();
        return;
    }

    if (m_noOfItems == 1) {
        m_firstRow = 0;
        m_lastRow = 0;
        model->setHorizontalHeaderLabels(QStringList() << RegModelHeaderLabels[0]);
        model->setVerticalHeaderLabels(
                    QStringList() << QString("%1").arg(startAddress, 2, 10, QLatin1Char('0')));
        QStandardItem *valueItem = new QStandardItem("-");
        model->setItem(0, 0, valueItem);
        valueItem->setEditable(valueIsEditable);
        emit refreshView();
        return;
    }

    if (m_frmt == EUtils::Float) {
        const int cells = m_noOfItems / 2;
        const int rows = (cells + 9) / 10;
        m_firstRow = 0;
        m_lastRow = rows > 0 ? rows - 1 : -1;

        model->setHorizontalHeaderLabels(QStringList()
            << RegModelFloatHeaderLabels[0] << RegModelFloatHeaderLabels[1]
            << RegModelFloatHeaderLabels[2] << RegModelFloatHeaderLabels[3]
            << RegModelFloatHeaderLabels[4] << RegModelFloatHeaderLabels[5]
            << RegModelFloatHeaderLabels[6] << RegModelFloatHeaderLabels[7]
            << RegModelFloatHeaderLabels[8] << RegModelFloatHeaderLabels[9]);

        QStringList vertHeader;
        for (int i = m_firstRow; i <= m_lastRow; ++i)
            vertHeader << QString("%1").arg(startAddress + i * 20, 2, 10, QLatin1Char('0'));
        model->setVerticalHeaderLabels(vertHeader);

        for (int row = 0; row < rows; ++row) {
            for (int col = 0; col < 10; ++col) {
                const int cellIndex = row * 10 + col;
                if (cellIndex >= cells) {
                    QStandardItem *valueItem = new QStandardItem("x");
                    model->setItem(row, col, valueItem);
                    valueItem->setEditable(false);
                    valueItem->setForeground(QBrush(Qt::red));
                    valueItem->setBackground(QBrush(Qt::lightGray));
                } else {
                    QStandardItem *valueItem = new QStandardItem("-");
                    model->setItem(row, col, valueItem);
                    valueItem->setEditable(valueIsEditable);
                }
            }
        }
    } else {
        const int rows = (m_noOfItems + 9) / 10;
        m_firstRow = 0;
        m_lastRow = rows - 1;

        model->setHorizontalHeaderLabels(QStringList()
            << RegModelHeaderLabels[0] << RegModelHeaderLabels[1]
            << RegModelHeaderLabels[2] << RegModelHeaderLabels[3]
            << RegModelHeaderLabels[4] << RegModelHeaderLabels[5]
            << RegModelHeaderLabels[6] << RegModelHeaderLabels[7]
            << RegModelHeaderLabels[8] << RegModelHeaderLabels[9]);

        QStringList vertHeader;
        for (int i = m_firstRow; i <= m_lastRow; ++i)
            vertHeader << QString("%1").arg(startAddress + i * 10, 2, 10, QLatin1Char('0'));
        model->setVerticalHeaderLabels(vertHeader);

        for (int row = 0; row < rows; ++row) {
            for (int col = 0; col < 10; ++col) {
                const int cellIndex = row * 10 + col;
                if (cellIndex >= m_noOfItems) {
                    QStandardItem *valueItem = new QStandardItem("x");
                    model->setItem(row, col, valueItem);
                    valueItem->setEditable(false);
                    valueItem->setForeground(QBrush(Qt::red));
                    valueItem->setBackground(QBrush(Qt::lightGray));
                } else {
                    QStandardItem *valueItem = new QStandardItem("-");
                    model->setItem(row, col, valueItem);
                    valueItem->setEditable(valueIsEditable);
                }
            }
        }
    }

    emit refreshView();
}

void RegistersModel::setNoValidValues()
{
    const int cells = cellCount();
    for (int i = 0; i < cells; ++i) {
        int row = 0;
        int col = 0;
        if (!cellPosition(i, &row, &col))
            continue;
        const QModelIndex index = model->index(row, col, QModelIndex());
        model->setData(index, QBrush(Qt::red), Qt::ForegroundRole);
        model->setData(index, "-/-", Qt::DisplayRole);
    }
    emit refreshView();
}

void RegistersModel::setValue(int idx, int value)
{
    int row = 0;
    int col = 0;
    if (!cellPosition(idx, &row, &col))
        return;

    const QString convertedValue = EUtils::formatValue(value, m_frmt, m_is16Bit, m_isSigned);
    const QModelIndex index = model->index(row, col, QModelIndex());
    model->setData(index, QBrush(Qt::black), Qt::ForegroundRole);
    model->setData(index, convertedValue, Qt::DisplayRole);
    const int addressOffset = (m_frmt == EUtils::Float) ? 2 * idx : idx;
    model->setData(index, QString("Address : %1")
                   .arg(m_startAddress + addressOffset, 1, m_startAddrBase).toUpper(),
                   Qt::ToolTipRole);
}

void RegistersModel::setValue32(int idx, int valueHi, int valueLo)
{
    int row = 0;
    int col = 0;
    if (!cellPosition(idx, &row, &col))
        return;

    const QString convertedValue = EUtils::formatValue32(valueHi, valueLo, m_endian, m_floatPrecision);
    const QModelIndex index = model->index(row, col, QModelIndex());
    model->setData(index, QBrush(Qt::black), Qt::ForegroundRole);
    model->setData(index, convertedValue, Qt::DisplayRole);
    model->setData(index, QString("Address : %1")
                   .arg(m_startAddress + 2 * idx, 1, m_startAddrBase).toUpper(),
                   Qt::ToolTipRole);
}

bool RegistersModel::parsedValue(int idx, int *outValue)
{
    if (outValue == NULL)
        return false;
    if (m_frmt == EUtils::Float)
        return false;
    if (idx < 0 || idx >= cellCount())
        return false;

    const QString stringVal = strValue(idx);
    const ModbusValidator::Result check = ModbusValidator::validateRegisterText(
                stringVal, m_frmt, m_is16Bit, m_isSigned, outValue);
    if (!check.valid) {
        QLOG_DEBUG() << "model_value_parse_failed idx=" << idx
                     << "raw=\"" << stringVal << "\" format=" << m_frmt
                     << "signed=" << m_isSigned;
        return false;
    }
    return true;
}

bool RegistersModel::parsedFloatValue(int idx, float *outValue)
{
    if (outValue == NULL)
        return false;
    if (m_frmt != EUtils::Float)
        return false;
    if (idx < 0 || idx >= cellCount())
        return false;

    const QString stringVal = strValue(idx);
    const ModbusValidator::Result check = ModbusValidator::validateFloatText(stringVal, outValue);
    if (!check.valid) {
        QLOG_DEBUG() << "model_float_value_parse_failed idx=" << idx
                     << "raw=\"" << stringVal << '"';
        return false;
    }
    return true;
}

int RegistersModel::value(int idx)
{
    int intVal = 0;
    if (parsedValue(idx, &intVal))
        return intVal;
    QLOG_DEBUG() << "model_value_parse_failed idx=" << idx << "raw=\"" << strValue(idx)
                 << "\" format=" << m_frmt;
    return -1;
}

float RegistersModel::floatValue(int idx)
{
    float floatVal = 0.0f;
    if (parsedFloatValue(idx, &floatVal))
        return floatVal;
    QLOG_DEBUG() << "model_float_value_parse_failed idx=" << idx
                 << "raw=\"" << strValue(idx) << '"';
    return -1.0f;
}

QString RegistersModel::strValue(int idx)
{
    int row = 0;
    int col = 0;
    if (!cellPosition(idx, &row, &col))
        return "-/-";

    const QModelIndex index = model->index(row, col, QModelIndex());
    const QVariant value = model->data(index, Qt::DisplayRole);
    if (value.isValid() && value.canConvert<QString>())
        return value.toString();
    return "-/-";
}

void RegistersModel::changeFrmt(int frmt)
{
    const int oldFrmt = m_frmt;
    const int cells = cellCount();

    QLOG_TRACE() << "Registers Model changed format from " << m_frmt << " to " << frmt;

    if (oldFrmt != EUtils::Float && frmt != EUtils::Float) {
        int oldBase = 10;
        if (oldFrmt == EUtils::Bin)
            oldBase = 2;
        else if (oldFrmt == EUtils::Hex)
            oldBase = 16;

        for (int idx = 0; idx < cells; ++idx) {
            int row = 0;
            int col = 0;
            if (!cellPosition(idx, &row, &col))
                continue;
            const QModelIndex index = model->index(row, col, QModelIndex());
            const QString stringVal = model->data(index, Qt::DisplayRole).toString();
            const QString trimmed = stringVal.trimmed();
            QString convertedVal;
            if (trimmed == QLatin1String("-") || trimmed == QLatin1String("-/-")) {
                convertedVal = trimmed;
            } else {
                bool ok = false;
                const int intVal = trimmed.toInt(&ok, oldBase);
                if (ok)
                    convertedVal = EUtils::formatValue(intVal, frmt, m_is16Bit, m_isSigned);
                else
                    convertedVal = "-/-";
            }
            model->setData(index, convertedVal, Qt::DisplayRole);
            const int addressOffset = (frmt == EUtils::Float) ? 2 * idx : idx;
            model->setData(index, QString("Address : %1")
                           .arg(m_startAddress + addressOffset, 1, m_startAddrBase).toUpper(),
                           Qt::ToolTipRole);
        }
    } else if (oldFrmt == EUtils::Float && frmt == EUtils::Float) {
        for (int idx = 0; idx < cells; ++idx) {
            int row = 0;
            int col = 0;
            if (!cellPosition(idx, &row, &col))
                continue;
            const QModelIndex index = model->index(row, col, QModelIndex());
            model->setData(index, QString("Address : %1")
                           .arg(m_startAddress + 2 * idx, 1, m_startAddrBase).toUpper(),
                           Qt::ToolTipRole);
        }
    } else {
        for (int idx = 0; idx < cells; ++idx) {
            int row = 0;
            int col = 0;
            if (!cellPosition(idx, &row, &col))
                continue;
            const QModelIndex index = model->index(row, col, QModelIndex());
            model->setData(index, "-/-", Qt::DisplayRole);
        }
    }

    m_frmt = frmt;
    emit refreshView();
}

void RegistersModel::clearInternal()
{
    model->clear();
    m_noOfItems = 0;
    m_firstRow = 0;
    m_lastRow = -1;
}

void RegistersModel::clear()
{
    QLOG_TRACE() << "Registers Model Cleared";
    clearInternal();
    emit refreshView();
}

void RegistersModel::setStartAddrBase(int base)
{
    QLOG_DEBUG() << "registers_model_set_start_addr_base base=" << base;
    m_startAddrBase = base;
    changeFrmt(m_frmt);
}

void RegistersModel::setFrmt(int frmt)
{
    QLOG_DEBUG() << "registers_model_set_format from=" << m_frmt << "to=" << frmt;
    m_regDataDelegate->setFrmt(frmt);
    changeFrmt(frmt);
}

int RegistersModel::getFrmt()
{
    return m_frmt;
}

void RegistersModel::setIs16Bit(bool is16Bit)
{
    QLOG_DEBUG() << "registers_model_set_is16bit value=" << is16Bit;
    m_is16Bit = is16Bit;
    m_regDataDelegate->setIs16Bit(is16Bit);
}

void RegistersModel::setIsSigned(bool isSigned)
{
    QLOG_DEBUG() << "registers_model_set_is_signed value=" << isSigned;
    m_isSigned = isSigned;
    m_regDataDelegate->setIsSigned(isSigned);
    changeFrmt(m_frmt);
}

void RegistersModel::setEndian(int endian)
{
    QLOG_DEBUG() << "registers_model_set_endianness value=" << endian;
    m_endian = endian;
}

int RegistersModel::getEndian()
{
    return m_endian;
}

void RegistersModel::setFloatPrecision(int precision)
{
    QLOG_DEBUG() << "registers_model_set_float_precision value=" << precision;
    m_floatPrecision = precision;
    m_regDataDelegate->setFloatPrecision(precision);
}

RegistersDataDelegate* RegistersModel::itemDelegate()
{
    return m_regDataDelegate;
}
