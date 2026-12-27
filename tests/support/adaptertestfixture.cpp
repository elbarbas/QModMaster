#include "adaptertestfixture.h"

#include <QStringList>

#include "QsLog.h"
#include "eutils.h"

AdapterTestFixture::AdapterTestFixture()
{
    FakeModbus::FakeLibModbus::instance().reset();
    QsLogging::Logger::instance().setLoggingLevel(QsLogging::OffLevel);
    m_adapter = new ModbusAdapter();
}

AdapterTestFixture::~AdapterTestFixture()
{
    destroyAdapter();
}

void AdapterTestFixture::destroyAdapter()
{
    delete m_adapter;
    m_adapter = nullptr;
}

bool AdapterTestFixture::lifecycleClean(QString *error) const
{
    const FakeModbus::FakeLibModbus &f = FakeModbus::FakeLibModbus::instance();
    QStringList problems;
    if (f.liveContextCount() != 0)
        problems << QStringLiteral("liveContexts=%1").arg(f.liveContextCount());
    if (f.doubleFreeCount() != 0)
        problems << QStringLiteral("doubleFree=%1").arg(f.doubleFreeCount());
    if (f.invalidFreeCount() != 0)
        problems << QStringLiteral("invalidFree=%1").arg(f.invalidFreeCount());
    if (f.useAfterFreeCount() != 0)
        problems << QStringLiteral("useAfterFree=%1").arg(f.useAfterFreeCount());
    if (f.invalidContextOpCount() != 0)
        problems << QStringLiteral("invalidContextOps=%1").arg(f.invalidContextOpCount());
    if (!problems.isEmpty()) {
        if (error != nullptr)
            *error = problems.join(QLatin1Char(','));
        return false;
    }
    if (error != nullptr)
        error->clear();
    return true;
}

void AdapterTestFixture::connectRtu(const QString &port, int baud, QChar parity,
                                    int dataBits, int stopBits, int timeoutSeconds)
{
    m_adapter->modbusConnectRTU(port, baud, parity, dataBits, stopBits, timeoutSeconds);
}

void AdapterTestFixture::connectTcp(const QString &ip, int port, int timeoutSeconds)
{
    m_adapter->modbusConnectTCP(ip, port, timeoutSeconds);
}

void AdapterTestFixture::configureAdapter(int slave, int functionCode, int startAddress, int count)
{
    m_adapter->setSlave(slave);
    m_adapter->setFunctionCode(functionCode);
    m_adapter->setStartAddr(startAddress);
    m_adapter->setNumOfRegs(count);
}

void AdapterTestFixture::configureModel(int format, bool is16Bit, bool isSigned)
{
    RegistersModel *regModel = m_adapter->regModel;
    regModel->setIs16Bit(is16Bit);
    regModel->setIsSigned(isSigned);
    regModel->setFrmt(format);
}

void AdapterTestFixture::configureTransaction(int slave, int functionCode, int startAddress,
                                              int count, int format, bool isSigned,
                                              bool addModel)
{
    configureAdapter(slave, functionCode, startAddress, count);
    const bool is16Bit = (functionCode == MODBUS_FC_READ_HOLDING_REGISTERS
                          || functionCode == MODBUS_FC_READ_INPUT_REGISTERS
                          || functionCode == MODBUS_FC_WRITE_SINGLE_REGISTER
                          || functionCode == MODBUS_FC_WRITE_MULTIPLE_REGISTERS);
    int useFormat = format;
    if (!is16Bit)
        useFormat = EUtils::Bin;
    configureModel(useFormat, is16Bit, is16Bit ? isSigned : false);
    if (addModel)
        m_adapter->addItems();
}

void AdapterTestFixture::setCellText(int cellIndex, const QString &text)
{
    QStandardItemModel *model = m_adapter->regModel->model;
    const int row = cellIndex / 10;
    const int col = cellIndex % 10;
    const QModelIndex index = model->index(row, col);
    model->setData(index, text, Qt::EditRole);
    model->setData(index, text, Qt::DisplayRole);
}

QString AdapterTestFixture::cellText(int cellIndex)
{
    return m_adapter->regModel->strValue(cellIndex);
}

FloatWords floatToWords(float value)
{
    union {
        struct {
            uint16_t low;
            uint16_t high;
        } reg;
        float value;
    } data;
    data.value = value;
    return FloatWords{data.reg.low, data.reg.high};
}

std::pair<uint16_t, uint16_t> registersForFloat(float value, int endian)
{
    const FloatWords words = floatToWords(value);
    if (endian == EUtils::Little)
        return std::make_pair(words.low, words.high);
    return std::make_pair(words.high, words.low);
}

std::pair<uint16_t, uint16_t> registersForFloat(float value, bool bigEndian)
{
    return registersForFloat(value, bigEndian ? EUtils::Big : EUtils::Little);
}
