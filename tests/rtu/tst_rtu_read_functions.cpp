#include <QtTest/QtTest>
#include <QSignalSpy>

#include "eutils.h"
#include "modbus.h"
#include "adaptertestfixture.h"

using FakeModbus::OpType;
using FakeModbus::FakeLibModbus;

class TestRtuReadFunctions : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void cleanup();

    void readCoilsSingleMultipleAndBoundaries();
    void readDiscreteInputsSingleMultipleAndBoundaries();
    void readHoldingRegistersIntegerAndFloat();
    void readInputRegistersIntegerAndFloat();
    void readErrorsForEveryFunctionCode();
    void baseAddressIsDisplayOnly();
    void rejectedRequestsHaveNoIoOrCounters();
    void transportTimeoutFailuresMarkValuesAndFlush();
    void shortResponseAndExceptionFailures();
    void flushFailureDoesNotMaskReadFailure();
    void setSlaveFailureAbortsRead();
    void noContextRejectsWithoutIoOrRefresh();
    void successClearsPriorErrorAndRefreshes();
    void unsupportedFunctionCodesRejected();

private:
    void connectMode();
    AdapterTestFixture *m_fixture = nullptr;
};

void TestRtuReadFunctions::init()
{
    m_fixture = new AdapterTestFixture();
}

void TestRtuReadFunctions::cleanup()
{
    m_fixture->destroyAdapter();
    QString error;
    QVERIFY2(m_fixture->lifecycleClean(&error), qPrintable(error));
    delete m_fixture;
    m_fixture = nullptr;
}

void TestRtuReadFunctions::connectMode()
{
    m_fixture->connectRtu();
}

void TestRtuReadFunctions::readCoilsSingleMultipleAndBoundaries()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    fake.setCoil(0, 1);
    m_fixture->configureTransaction(1, MODBUS_FC_READ_COILS, 0, 1, EUtils::Bin);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1"));
    const auto readOp = fake.lastOperation(OpType::ReadBits);
    QVERIFY(readOp != nullptr);
    QCOMPARE(readOp->address, 0);
    QCOMPARE(readOp->count, 1);
    QCOMPARE(readOp->slave, 1);
    QCOMPARE(readOp->result, 1);

    fake.setCoil(10, 1);
    fake.setCoil(11, 0);
    fake.setCoil(12, 1);
    fake.setCoil(13, 0);
    m_fixture->configureTransaction(9, MODBUS_FC_READ_COILS, 10, 4, EUtils::Bin);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 2);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::ReadBits)->slave, 9);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("0"));
    QCOMPARE(m_fixture->cellText(2), QStringLiteral("1"));
    QCOMPARE(m_fixture->cellText(3), QStringLiteral("0"));

    // Max read quantity and the end of the 16-bit address space.
    m_fixture->configureTransaction(1, MODBUS_FC_READ_COILS, 63536, 2000, EUtils::Bin);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 3);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::ReadBits)->address, 63536);
    QCOMPARE(fake.lastOperation(OpType::ReadBits)->count, 2000);
    QCOMPARE(m_fixture->cellText(1999), QStringLiteral("0"));

    fake.setCoil(65535, 1);
    m_fixture->configureTransaction(1, MODBUS_FC_READ_COILS, 65535, 1, EUtils::Bin);
    adapter->modbusTransaction();
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1"));
}

void TestRtuReadFunctions::readDiscreteInputsSingleMultipleAndBoundaries()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    fake.setDiscreteInput(0, 1);
    m_fixture->configureTransaction(2, MODBUS_FC_READ_DISCRETE_INPUTS, 0, 1, EUtils::Bin);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1"));

    fake.setDiscreteInput(5, 1);
    fake.setDiscreteInput(6, 1);
    fake.setDiscreteInput(7, 0);
    m_fixture->configureTransaction(2, MODBUS_FC_READ_DISCRETE_INPUTS, 5, 3, EUtils::Bin);
    adapter->modbusTransaction();

    QCOMPARE(adapter->packets(), 2);
    QCOMPARE(adapter->errors(), 0);
    const auto readOp = fake.lastOperation(OpType::ReadInputBits);
    QVERIFY(readOp != nullptr);
    QCOMPARE(readOp->address, 5);
    QCOMPARE(readOp->count, 3);
    QCOMPARE(readOp->slave, 2);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("1"));
    QCOMPARE(m_fixture->cellText(2), QStringLiteral("0"));

    m_fixture->configureTransaction(1, MODBUS_FC_READ_DISCRETE_INPUTS, 63536, 2000, EUtils::Bin);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 3);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::ReadInputBits)->count, 2000);
}

void TestRtuReadFunctions::readHoldingRegistersIntegerAndFloat()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    fake.setHoldingRegister(0, 0x1234);
    fake.setHoldingRegister(1, 0xFFFF);
    fake.setHoldingRegister(2, 0x0000);
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 3,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::ReadRegisters)->address, 0);
    QCOMPARE(fake.lastOperation(OpType::ReadRegisters)->count, 3);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("4660"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("65535"));
    QCOMPARE(m_fixture->cellText(2), QStringLiteral("0"));

    // Signed rendering
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 1, 1,
                                    EUtils::Dec, true);
    adapter->modbusTransaction();
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-1"));

    // Float little-endian pair
    const auto f1 = registersForFloat(1.5f, EUtils::Little);
    const auto f2 = registersForFloat(-2.25f, EUtils::Little);
    fake.setHoldingRegister(10, f1.first);
    fake.setHoldingRegister(11, f1.second);
    fake.setHoldingRegister(12, f2.first);
    fake.setHoldingRegister(13, f2.second);
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 10, 4,
                                    EUtils::Float, false);
    adapter->modbusTransaction();
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1.5"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("-2.25"));

    // Float big-endian pair
    const auto big = registersForFloat(3.25f, EUtils::Big);
    fake.setHoldingRegister(20, big.first);
    fake.setHoldingRegister(21, big.second);
    adapter->regModel->setEndian(EUtils::Big);
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 20, 2,
                                    EUtils::Float, false);
    adapter->modbusTransaction();
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("3.25"));

    // Boundary quantities/addresses
    fake.setHoldingRegister(65535, 0xBEEF);
    adapter->regModel->setEndian(EUtils::Little);
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 65535, 1,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("48879"));
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 65411, 125,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::ReadRegisters)->address, 65411);
    QCOMPARE(fake.lastOperation(OpType::ReadRegisters)->count, 125);
}

void TestRtuReadFunctions::readInputRegistersIntegerAndFloat()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    fake.setInputRegister(3, 42);
    fake.setInputRegister(4, 65535);
    m_fixture->configureTransaction(4, MODBUS_FC_READ_INPUT_REGISTERS, 3, 2,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);
    const auto op = fake.lastOperation(OpType::ReadInputRegisters);
    QVERIFY(op != nullptr);
    QCOMPARE(op->address, 3);
    QCOMPARE(op->count, 2);
    QCOMPARE(op->slave, 4);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("42"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("65535"));

    const auto words = registersForFloat(12.5f, EUtils::Little);
    fake.setInputRegister(30, words.first);
    fake.setInputRegister(31, words.second);
    m_fixture->configureTransaction(4, MODBUS_FC_READ_INPUT_REGISTERS, 30, 2,
                                    EUtils::Float, false);
    adapter->modbusTransaction();
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("12.5"));

    fake.setInputRegister(65535, 0xCAFE);
    m_fixture->configureTransaction(4, MODBUS_FC_READ_INPUT_REGISTERS, 65535, 1,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("51966"));

    m_fixture->configureTransaction(4, MODBUS_FC_READ_INPUT_REGISTERS, 65411, 125,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::ReadInputRegisters)->count, 125);
}

void TestRtuReadFunctions::readErrorsForEveryFunctionCode()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    const QList<QPair<int, OpType>> functions = {
        {MODBUS_FC_READ_COILS, OpType::ReadBits},
        {MODBUS_FC_READ_DISCRETE_INPUTS, OpType::ReadInputBits},
        {MODBUS_FC_READ_HOLDING_REGISTERS, OpType::ReadRegisters},
        {MODBUS_FC_READ_INPUT_REGISTERS, OpType::ReadInputRegisters}
    };

    for (const auto &entry : functions) {
        const int fc = entry.first;
        const OpType readType = entry.second;
        const int format = (fc == MODBUS_FC_READ_COILS || fc == MODBUS_FC_READ_DISCRETE_INPUTS)
                ? EUtils::Bin : EUtils::Dec;
        m_fixture->configureTransaction(1, fc, 0, 2, format, false);

        auto expectFailure = [&](int errnoValue, int returnValue) {
            const int packetsBefore = adapter->packets();
            const int errorsBefore = adapter->errors();
            const int flushesBefore = fake.countOperations(OpType::Flush);
            fake.failNext(readType, errnoValue, returnValue);
            QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
            adapter->modbusTransaction();
            QCOMPARE(adapter->packets(), packetsBefore + 1);
            QCOMPARE(adapter->errors(), errorsBefore + 1);
            QCOMPARE(errorSpy.count(), 1);
            QCOMPARE(fake.countOperations(OpType::Flush), flushesBefore + 1);
            QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));
            QCOMPARE(m_fixture->cellText(1), QStringLiteral("-/-"));
        };

        expectFailure(ETIMEDOUT, -1);
        expectFailure(0, 1);
        expectFailure(EMBXILADD, -1);

        const int packetsBefore = adapter->packets();
        const int errorsBefore = adapter->errors();
        const int readsBefore = fake.countOperations(readType);
        const int flushesBefore = fake.countOperations(OpType::Flush);
        fake.failNext(OpType::SetSlave, EINVAL);
        QSignalSpy slaveErrorSpy(adapter, &ModbusAdapter::errorOccurred);
        adapter->modbusTransaction();
        QCOMPARE(adapter->packets(), packetsBefore + 1);
        QCOMPARE(adapter->errors(), errorsBefore + 1);
        QCOMPARE(slaveErrorSpy.count(), 1);
        QCOMPARE(fake.countOperations(readType), readsBefore);
        QCOMPARE(fake.countOperations(OpType::Flush), flushesBefore);
        QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));
        QCOMPARE(m_fixture->cellText(1), QStringLiteral("-/-"));
    }
}

void TestRtuReadFunctions::baseAddressIsDisplayOnly()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    fake.setHoldingRegister(0, 42);
    m_fixture->configureAdapter(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 1);
    adapter->setBaseAddr(100);
    m_fixture->configureModel(EUtils::Dec, true, false);
    adapter->addItems();
    QCOMPARE(adapter->regModel->model->headerData(0, Qt::Vertical).toString(),
             QStringLiteral("100"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::ReadRegisters)->address, 0);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("42"));
    QCOMPARE(adapter->regModel->model->index(0, 0).data(Qt::ToolTipRole).toString(),
             QStringLiteral("ADDRESS : 100"));
}

void TestRtuReadFunctions::rejectedRequestsHaveNoIoOrCounters()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();
    const int initialOps = static_cast<int>(fake.operations().size());

    struct Case {
        int fc;
        int start;
        int count;
        int format;
    };
    const QList<Case> cases = {
        {MODBUS_FC_READ_COILS, 0, 0, EUtils::Bin},
        {MODBUS_FC_READ_COILS, 0, 2001, EUtils::Bin},
        {MODBUS_FC_READ_COILS, -1, 1, EUtils::Bin},
        {MODBUS_FC_READ_COILS, 65536, 1, EUtils::Bin},
        {MODBUS_FC_READ_COILS, 65535, 2, EUtils::Bin},
        {MODBUS_FC_READ_DISCRETE_INPUTS, 0, 0, EUtils::Bin},
        {MODBUS_FC_READ_DISCRETE_INPUTS, 0, 2001, EUtils::Bin},
        {MODBUS_FC_READ_DISCRETE_INPUTS, -1, 1, EUtils::Bin},
        {MODBUS_FC_READ_DISCRETE_INPUTS, 65536, 1, EUtils::Bin},
        {MODBUS_FC_READ_DISCRETE_INPUTS, 65535, 2, EUtils::Bin},
        {MODBUS_FC_READ_HOLDING_REGISTERS, 0, 0, EUtils::Dec},
        {MODBUS_FC_READ_HOLDING_REGISTERS, 0, 126, EUtils::Dec},
        {MODBUS_FC_READ_HOLDING_REGISTERS, -1, 1, EUtils::Dec},
        {MODBUS_FC_READ_HOLDING_REGISTERS, 65536, 1, EUtils::Dec},
        {MODBUS_FC_READ_HOLDING_REGISTERS, 65535, 2, EUtils::Dec},
        {MODBUS_FC_READ_HOLDING_REGISTERS, 0, 3, EUtils::Float},
        {MODBUS_FC_READ_HOLDING_REGISTERS, 0, 1, EUtils::Float},
        {MODBUS_FC_READ_INPUT_REGISTERS, 0, 0, EUtils::Dec},
        {MODBUS_FC_READ_INPUT_REGISTERS, 0, 3, EUtils::Float},
        {MODBUS_FC_READ_INPUT_REGISTERS, 0, 126, EUtils::Dec},
        {MODBUS_FC_READ_INPUT_REGISTERS, -1, 1, EUtils::Dec},
        {MODBUS_FC_READ_INPUT_REGISTERS, 65536, 1, EUtils::Dec},
        {MODBUS_FC_READ_INPUT_REGISTERS, 65535, 2, EUtils::Dec},
        {MODBUS_FC_REPORT_SLAVE_ID, 0, 1, EUtils::Dec},
        {MODBUS_FC_READ_EXCEPTION_STATUS, 0, 1, EUtils::Dec}
    };

    for (const Case &c : cases) {
        m_fixture->configureAdapter(1, c.fc, c.start, c.count);
        m_fixture->configureModel(c.format, true, false);
        QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
        QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
        QSignalSpy busySpy(adapter, &ModbusAdapter::transactionBusyChanged);
        adapter->modbusTransaction();
        QCOMPARE(errorSpy.count(), 1);
        QVERIFY(!errorSpy.at(0).at(0).toString().isEmpty());
        QCOMPARE(refreshSpy.count(), 0);
        QCOMPARE(busySpy.count(), 0);
        QCOMPARE(adapter->packets(), 0);
        QCOMPARE(adapter->errors(), 0);
        QCOMPARE(static_cast<int>(fake.operations().size()), initialOps);
    }
}

void TestRtuReadFunctions::transportTimeoutFailuresMarkValuesAndFlush()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    fake.setHoldingRegister(5, 111);
    fake.setHoldingRegister(6, 222);
    fake.setHoldingRegister(7, 333);
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 5, 3,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("111"));

    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
    fake.failNext(OpType::ReadRegisters, ETIMEDOUT);
    adapter->modbusTransaction();

    QCOMPARE(adapter->packets(), 2);
    QCOMPARE(adapter->errors(), 1);
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(!errorSpy.at(0).at(0).toString().isEmpty());
    QVERIFY(refreshSpy.count() >= 1);
    QCOMPARE(fake.countOperations(OpType::Flush), 1);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(m_fixture->cellText(i), QStringLiteral("-/-"));
    QVERIFY(!adapter->regModel->parsedValue(0, nullptr));
}

void TestRtuReadFunctions::shortResponseAndExceptionFailures()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    // Short positive count from a register read.
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 3,
                                    EUtils::Dec, false);
    fake.failNext(OpType::ReadRegisters, 0, 2);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 1);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(fake.countOperations(OpType::Flush), 1);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(m_fixture->cellText(i), QStringLiteral("-/-"));

    // Protocol exception on a bit read.
    m_fixture->configureTransaction(1, MODBUS_FC_READ_COILS, 0, 4, EUtils::Bin);
    fake.failNext(OpType::ReadBits, EMBXILADD);
    QSignalSpy errorSpy2(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 2);
    QCOMPARE(adapter->errors(), 2);
    QCOMPARE(errorSpy2.count(), 1);
    QCOMPARE(fake.countOperations(OpType::Flush), 2);
    for (int i = 0; i < 4; ++i)
        QCOMPARE(m_fixture->cellText(i), QStringLiteral("-/-"));
}

void TestRtuReadFunctions::flushFailureDoesNotMaskReadFailure()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 2,
                                    EUtils::Dec, false);
    fake.failNext(OpType::ReadRegisters, ETIMEDOUT);
    fake.failNext(OpType::Flush, EIO);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusTransaction();

    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 1);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(fake.countOperations(OpType::Flush), 1);
    QCOMPARE(fake.lastOperation(OpType::Flush)->result, -1);
    QCOMPARE(fake.lastOperation(OpType::Flush)->errnoValue, EIO);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("-/-"));
}

void TestRtuReadFunctions::setSlaveFailureAbortsRead()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 2,
                                    EUtils::Dec, false);
    const int readsBefore = fake.countOperations(OpType::ReadRegisters);
    const int flushesBefore = fake.countOperations(OpType::Flush);
    const int slavesBefore = fake.countOperations(OpType::SetSlave);
    fake.failNext(OpType::SetSlave, EINVAL);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusTransaction();

    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 1);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(fake.countOperations(OpType::SetSlave), slavesBefore + 1);
    QCOMPARE(fake.lastOperation(OpType::SetSlave)->result, -1);
    QCOMPARE(fake.countOperations(OpType::ReadRegisters), readsBefore);
    QCOMPARE(fake.countOperations(OpType::Flush), flushesBefore);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("-/-"));
}

void TestRtuReadFunctions::noContextRejectsWithoutIoOrRefresh()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();
    m_fixture->configureAdapter(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 2);
    m_fixture->configureModel(EUtils::Dec, true, false);
    const int opsBefore = static_cast<int>(fake.operations().size());

    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
    QSignalSpy busySpy(adapter, &ModbusAdapter::transactionBusyChanged);
    adapter->modbusTransaction();

    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(errorSpy.at(0).at(0).toString().contains(QStringLiteral("protocol context"),
                                                     Qt::CaseInsensitive));
    QCOMPARE(refreshSpy.count(), 0);
    QCOMPARE(busySpy.count(), 0);
    QCOMPARE(adapter->packets(), 0);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(static_cast<int>(fake.operations().size()), opsBefore);
}

void TestRtuReadFunctions::successClearsPriorErrorAndRefreshes()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 2,
                                    EUtils::Dec, false);
    fake.failNext(OpType::ReadRegisters, ETIMEDOUT);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    QSignalSpy clearedSpy(adapter, &ModbusAdapter::errorCleared);
    adapter->modbusTransaction();
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(clearedSpy.count(), 0);
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 1);

    fake.setHoldingRegister(0, 7);
    fake.setHoldingRegister(1, 8);
    QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
    QSignalSpy busySpy(adapter, &ModbusAdapter::transactionBusyChanged);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 2);
    QCOMPARE(adapter->errors(), 1);
    QCOMPARE(clearedSpy.count(), 1);
    QCOMPARE(refreshSpy.count(), 1);
    QCOMPARE(busySpy.count(), 2);
    QCOMPARE(busySpy.at(0).at(0).toBool(), true);
    QCOMPARE(busySpy.at(1).at(0).toBool(), false);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("7"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("8"));

    adapter->resetCounters();
    QCOMPARE(adapter->packets(), 0);
    QCOMPARE(adapter->errors(), 0);
}

void TestRtuReadFunctions::unsupportedFunctionCodesRejected()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();
    connectMode();
    m_fixture->configureModel(EUtils::Dec, true, false);
    const int readsBefore = fake.countOperations(OpType::ReadRegisters)
            + fake.countOperations(OpType::ReadBits)
            + fake.countOperations(OpType::ReadInputBits)
            + fake.countOperations(OpType::ReadInputRegisters);
    const int writesBefore = static_cast<int>(fake.operations().size());

    for (int fc : {0, MODBUS_FC_READ_EXCEPTION_STATUS, MODBUS_FC_REPORT_SLAVE_ID, 0x16, 0x17, 99}) {
        m_fixture->configureAdapter(1, fc, 0, 1);
        QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
        QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
        adapter->modbusTransaction();
        QCOMPARE(errorSpy.count(), 1);
        QCOMPARE(refreshSpy.count(), 0);
        QCOMPARE(adapter->packets(), 0);
        QCOMPARE(adapter->errors(), 0);
    }
    const int readsAfter = fake.countOperations(OpType::ReadRegisters)
            + fake.countOperations(OpType::ReadBits)
            + fake.countOperations(OpType::ReadInputBits)
            + fake.countOperations(OpType::ReadInputRegisters);
    QCOMPARE(readsAfter, readsBefore);
    QCOMPARE(static_cast<int>(fake.operations().size()), writesBefore);
}

QTEST_MAIN(TestRtuReadFunctions)
#include "tst_rtu_read_functions.moc"
