#include <QtTest/QtTest>
#include <QSignalSpy>

#include "eutils.h"
#include "modbus.h"
#include "adaptertestfixture.h"

using FakeModbus::OpType;
using FakeModbus::FakeLibModbus;

class TestTcpWriteFunctions : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void cleanup();

    void writeSingleCoilValidAndBoundaries();
    void writeSingleRegisterValidSignedUnsignedAndBoundaries();
    void writeMultipleCoilsValidAndPackedValues();
    void writeMultipleRegistersIntegerAndFloat();
    void rejectedWriteInputsHaveNoIoOrCounters();
    void writeTransportFailureMarksValuesAndFlush();
    void writeShortResponseAndSetSlaveFailure();
    void writesWithoutPrewriteReadRejectPlaceholders();
    void prewriteReadsAffectWritesAndRespectToggle();
    void prewriteReadValidationRejectsInvalidWrites();
    void noContextWriteRejected();

private:
    void connectMode();
    AdapterTestFixture *m_fixture = nullptr;
};

void TestTcpWriteFunctions::init()
{
    m_fixture = new AdapterTestFixture();
}

void TestTcpWriteFunctions::cleanup()
{
    m_fixture->destroyAdapter();
    QString error;
    QVERIFY2(m_fixture->lifecycleClean(&error), qPrintable(error));
    delete m_fixture;
    m_fixture = nullptr;
}

void TestTcpWriteFunctions::connectMode()
{
    m_fixture->connectTcp();
    m_fixture->adapter()->setReadOutputsBeforeWrite(false);
}

void TestTcpWriteFunctions::writeSingleCoilValidAndBoundaries()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();
    QSignalSpy clearedSpy(adapter, &ModbusAdapter::errorCleared);

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_COIL, 0, 1, EUtils::Bin);
    m_fixture->setCellText(0, QStringLiteral("1"));
    adapter->modbusTransaction();

    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(clearedSpy.count(), 1);
    const auto onOp = fake.lastOperation(OpType::WriteBit);
    QVERIFY(onOp != nullptr);
    QCOMPARE(onOp->address, 0);
    QCOMPARE(onOp->value, 1);
    QCOMPARE(onOp->slave, 1);
    QCOMPARE(onOp->result, 1);
    QCOMPARE(fake.coil(0), uint8_t(1));

    m_fixture->configureTransaction(2, MODBUS_FC_WRITE_SINGLE_COIL, 65535, 1, EUtils::Bin);
    m_fixture->setCellText(0, QStringLiteral("0"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 2);
    QCOMPARE(adapter->errors(), 0);
    const auto offOp = fake.lastOperation(OpType::WriteBit);
    QCOMPARE(offOp->address, 65535);
    QCOMPARE(offOp->value, 0);
    QCOMPARE(offOp->slave, 2);
    QCOMPARE(fake.coil(65535), uint8_t(0));
}

void TestTcpWriteFunctions::writeSingleRegisterValidSignedUnsignedAndBoundaries()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1,
                                    EUtils::Dec, false);
    m_fixture->setCellText(0, QStringLiteral("0"));
    adapter->modbusTransaction();
    QCOMPARE(fake.holdingRegister(0), uint16_t(0));
    QCOMPARE(fake.lastOperation(OpType::WriteRegister)->value, 0);
    QCOMPARE(adapter->packets(), 1);

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_REGISTER, 65535, 1,
                                    EUtils::Dec, false);
    m_fixture->setCellText(0, QStringLiteral("65535"));
    adapter->modbusTransaction();
    QCOMPARE(fake.holdingRegister(65535), uint16_t(65535));
    QCOMPARE(fake.lastOperation(OpType::WriteRegister)->value, 65535);
    QCOMPARE(fake.lastOperation(OpType::WriteRegister)->address, 65535);

    // Signed -1 must be transmitted as 0xFFFF and not confused with failure.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_REGISTER, 7, 1,
                                    EUtils::Dec, true);
    m_fixture->setCellText(0, QStringLiteral("-1"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::WriteRegister)->value, 65535);
    QCOMPARE(fake.holdingRegister(7), uint16_t(65535));

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_REGISTER, 8, 1,
                                    EUtils::Dec, true);
    m_fixture->setCellText(0, QStringLiteral("-32768"));
    adapter->modbusTransaction();
    QCOMPARE(fake.holdingRegister(8), uint16_t(0x8000));
}

void TestTcpWriteFunctions::writeMultipleCoilsValidAndPackedValues()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_COILS, 100, 10, EUtils::Bin);
    const QString pattern = QStringLiteral("1010101010");
    for (int i = 0; i < pattern.size(); ++i)
        m_fixture->setCellText(i, QString(pattern.at(i)));
    adapter->modbusTransaction();

    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);
    const auto op = fake.lastOperation(OpType::WriteBits);
    QVERIFY(op != nullptr);
    QCOMPARE(op->address, 100);
    QCOMPARE(op->count, 10);
    QCOMPARE(int(op->bytes.size()), 10);
    for (int i = 0; i < 10; ++i) {
        const uint8_t expected = pattern.at(i) == QLatin1Char('1') ? 1 : 0;
        QCOMPARE(int(op->bytes[i]), int(expected));
        QCOMPARE(fake.coil(100 + i), expected);
    }

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_COILS, 65535, 1, EUtils::Bin);
    m_fixture->setCellText(0, QStringLiteral("1"));
    adapter->modbusTransaction();
    QCOMPARE(fake.coil(65535), uint8_t(1));
    QCOMPARE(fake.lastOperation(OpType::WriteBits)->address, 65535);

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_COILS, 65526, 10, EUtils::Bin);
    for (int i = 0; i < 10; ++i)
        m_fixture->setCellText(i, QStringLiteral("1"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.coil(65535), uint8_t(1));
    QCOMPARE(fake.lastOperation(OpType::WriteBits)->count, 10);

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 1968, EUtils::Bin);
    for (int i = 0; i < 1968; ++i)
        m_fixture->setCellText(i, QStringLiteral("0"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::WriteBits)->count, 1968);
}

void TestTcpWriteFunctions::writeMultipleRegistersIntegerAndFloat()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();
    adapter->regModel->setFloatPrecision(3);

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 10, 3,
                                    EUtils::Dec, false);
    m_fixture->setCellText(0, QStringLiteral("0"));
    m_fixture->setCellText(1, QStringLiteral("65535"));
    m_fixture->setCellText(2, QStringLiteral("12345"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    const auto intOp = fake.lastOperation(OpType::WriteRegisters);
    QVERIFY(intOp != nullptr);
    QCOMPARE(intOp->count, 3);
    QVERIFY(intOp->words == std::vector<uint16_t>({0, 65535, 12345}));
    QCOMPARE(fake.holdingRegister(12), uint16_t(12345));

    // Signed integers and normalization.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 20, 2,
                                    EUtils::Dec, true);
    m_fixture->setCellText(0, QStringLiteral("-1"));
    m_fixture->setCellText(1, QStringLiteral("-32768"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QVERIFY(fake.lastOperation(OpType::WriteRegisters)->words
            == std::vector<uint16_t>({65535, 32768}));

    // Single-register multiple-write boundary.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 5, 1,
                                    EUtils::Dec, false);
    m_fixture->setCellText(0, QStringLiteral("7"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::WriteRegisters)->count, 1);
    QVERIFY(fake.lastOperation(OpType::WriteRegisters)->words
            == std::vector<uint16_t>({7}));
    QCOMPARE(fake.holdingRegister(5), uint16_t(7));

    // Boundary maximum register count.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 123,
                                    EUtils::Dec, false);
    for (int i = 0; i < 123; ++i)
        m_fixture->setCellText(i, QStringLiteral("0"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::WriteRegisters)->count, 123);

    // Float little-endian words.
    const auto little = registersForFloat(1.5f, EUtils::Little);
    adapter->regModel->setEndian(EUtils::Little);
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 30, 2,
                                    EUtils::Float, false);
    m_fixture->setCellText(0, QStringLiteral("1.5"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QVERIFY(fake.lastOperation(OpType::WriteRegisters)->words
            == std::vector<uint16_t>({little.first, little.second}));
    QCOMPARE(fake.holdingRegister(30), little.first);
    QCOMPARE(fake.holdingRegister(31), little.second);

    // Float big-endian words, multiple floats.
    const auto big1 = registersForFloat(3.25f, EUtils::Big);
    const auto big2 = registersForFloat(-2.5f, EUtils::Big);
    adapter->regModel->setEndian(EUtils::Big);
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 40, 4,
                                    EUtils::Float, false);
    m_fixture->setCellText(0, QStringLiteral("3.25"));
    m_fixture->setCellText(1, QStringLiteral("-2.5"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QVERIFY(fake.lastOperation(OpType::WriteRegisters)->words
            == std::vector<uint16_t>({big1.first, big1.second, big2.first, big2.second}));

    // Maximum even float register count.
    adapter->regModel->setEndian(EUtils::Little);
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 122,
                                    EUtils::Float, false);
    for (int i = 0; i < 61; ++i)
        m_fixture->setCellText(i, QStringLiteral("1.5"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.lastOperation(OpType::WriteRegisters)->count, 122);
    QCOMPARE(int(fake.lastOperation(OpType::WriteRegisters)->words.size()), 122);
}

void TestTcpWriteFunctions::rejectedWriteInputsHaveNoIoOrCounters()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    auto expectRejected = [&](int fc, int start, int count, int format, bool isSigned,
                              const QList<QString> &cells) {
        m_fixture->configureAdapter(1, fc, start, count);
        m_fixture->configureModel(format, true, isSigned);
        adapter->addItems();
        for (int i = 0; i < cells.size(); ++i) {
            if (!cells[i].isNull())
                m_fixture->setCellText(i, cells[i]);
        }
        const int opsBefore = static_cast<int>(fake.operations().size());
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
        QCOMPARE(static_cast<int>(fake.operations().size()), opsBefore);
    };

    // Invalid quantities/addresses rejected by request validation.
    expectRejected(MODBUS_FC_WRITE_SINGLE_COIL, 0, 0, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_COIL, 0, 2, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_COIL, -1, 1, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_COIL, 65536, 1, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 0, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 2, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, -1, 1, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 65536, 1, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 0, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 1969, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_COILS, -1, 1, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_COILS, 65536, 1, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_COILS, 65535, 2, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_COILS, 63569, 1968, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 0, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 124, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, -1, 1, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 65536, 1, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 65535, 2, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 3, EUtils::Float, false, {});

    // Payload validation rejects placeholders, malformed text and ranges.
    expectRejected(MODBUS_FC_WRITE_SINGLE_COIL, 0, 1, EUtils::Bin, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_COIL, 0, 1, EUtils::Bin, false,
                   {QStringLiteral("2")});
    expectRejected(MODBUS_FC_WRITE_SINGLE_COIL, 0, 1, EUtils::Bin, false,
                   {QStringLiteral("x")});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1, EUtils::Dec, false, {});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1, EUtils::Dec, false,
                   {QStringLiteral("-1")});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1, EUtils::Dec, false,
                   {QStringLiteral("65536")});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1, EUtils::Dec, true,
                   {QStringLiteral("32768")});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1, EUtils::Dec, true,
                   {QStringLiteral("-32769")});
    expectRejected(MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1, EUtils::Dec, false,
                   {QStringLiteral("abc")});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 2, EUtils::Bin, false,
                   {QStringLiteral("1"), QStringLiteral("2")});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 2, EUtils::Bin, false,
                   {QStringLiteral("1"), QString()});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 2, EUtils::Dec, false,
                   {QStringLiteral("1"), QStringLiteral("abc")});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 2, EUtils::Dec, false,
                   {QStringLiteral("1"), QStringLiteral("65536")});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 2, EUtils::Dec, true,
                   {QStringLiteral("1"), QStringLiteral("32768")});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 4, EUtils::Float, false,
                   {QStringLiteral("1.5"), QStringLiteral("bad")});
    expectRejected(MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 2, EUtils::Float, false, {});
}

void TestTcpWriteFunctions::writeTransportFailureMarksValuesAndFlush()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1,
                                    EUtils::Dec, false);
    m_fixture->setCellText(0, QStringLiteral("1"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.holdingRegister(0), uint16_t(1));

    fake.failNext(OpType::WriteRegister, ETIMEDOUT);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
    adapter->modbusTransaction();

    QCOMPARE(adapter->packets(), 2);
    QCOMPARE(adapter->errors(), 1);
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(refreshSpy.count() >= 1);
    QCOMPARE(fake.countOperations(OpType::Flush), 1);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));

    // A following successful write clears the error state.
    m_fixture->setCellText(0, QStringLiteral("2"));
    QSignalSpy clearedSpy(adapter, &ModbusAdapter::errorCleared);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 3);
    QCOMPARE(adapter->errors(), 1);
    QCOMPARE(clearedSpy.count(), 1);
    QCOMPARE(fake.holdingRegister(0), uint16_t(2));
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("2"));

    // Multi-coil write failure marks every logical cell invalid.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_COILS, 4, 3, EUtils::Bin);
    m_fixture->setCellText(0, QStringLiteral("1"));
    m_fixture->setCellText(1, QStringLiteral("0"));
    m_fixture->setCellText(2, QStringLiteral("1"));
    fake.failNext(OpType::WriteBits, EIO);
    const int flushesBefore = fake.countOperations(OpType::Flush);
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 2);
    QCOMPARE(fake.countOperations(OpType::Flush), flushesBefore + 1);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(m_fixture->cellText(i), QStringLiteral("-/-"));

    // Single-coil transport failure.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_COIL, 2, 1, EUtils::Bin);
    m_fixture->setCellText(0, QStringLiteral("1"));
    {
        const int p = adapter->packets();
        const int e = adapter->errors();
        const int f = fake.countOperations(OpType::Flush);
        fake.failNext(OpType::WriteBit, EIO);
        QSignalSpy spy(adapter, &ModbusAdapter::errorOccurred);
        adapter->modbusTransaction();
        QCOMPARE(adapter->packets(), p + 1);
        QCOMPARE(adapter->errors(), e + 1);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(fake.countOperations(OpType::Flush), f + 1);
        QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));
    }

    // Multiple-register transport failure.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 2,
                                    EUtils::Dec, false);
    m_fixture->setCellText(0, QStringLiteral("1"));
    m_fixture->setCellText(1, QStringLiteral("2"));
    {
        const int p = adapter->packets();
        const int e = adapter->errors();
        const int f = fake.countOperations(OpType::Flush);
        fake.failNext(OpType::WriteRegisters, ETIMEDOUT);
        QSignalSpy spy(adapter, &ModbusAdapter::errorOccurred);
        adapter->modbusTransaction();
        QCOMPARE(adapter->packets(), p + 1);
        QCOMPARE(adapter->errors(), e + 1);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(fake.countOperations(OpType::Flush), f + 1);
        QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));
        QCOMPARE(m_fixture->cellText(1), QStringLiteral("-/-"));
    }
}

void TestTcpWriteFunctions::writeShortResponseAndSetSlaveFailure()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    // set_slave failure aborts before any write function call.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 2,
                                    EUtils::Dec, false);
    m_fixture->setCellText(0, QStringLiteral("1"));
    m_fixture->setCellText(1, QStringLiteral("2"));
    fake.failNext(OpType::SetSlave, EINVAL);
    const int writesBefore = fake.countOperations(OpType::WriteRegisters);
    const int flushesBefore = fake.countOperations(OpType::Flush);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 1);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(fake.countOperations(OpType::WriteRegisters), writesBefore);
    QCOMPARE(fake.countOperations(OpType::Flush), flushesBefore);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("-/-"));

    // Positive short write response.
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 2, EUtils::Bin);
    m_fixture->setCellText(0, QStringLiteral("1"));
    m_fixture->setCellText(1, QStringLiteral("0"));
    fake.failNext(OpType::WriteBits, 0, 1);
    QSignalSpy errorSpy2(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 2);
    QCOMPARE(adapter->errors(), 2);
    QCOMPARE(errorSpy2.count(), 1);
    QCOMPARE(fake.countOperations(OpType::Flush), flushesBefore + 1);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-/-"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("-/-"));
}

void TestTcpWriteFunctions::writesWithoutPrewriteReadRejectPlaceholders()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_COIL, 0, 1, EUtils::Bin);
    QCOMPARE(fake.countOperations(OpType::ReadBits), 0);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-"));

    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusTransaction();
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(fake.countOperations(OpType::WriteBit), 0);
    QCOMPARE(adapter->packets(), 0);
    QCOMPARE(adapter->errors(), 0);

    m_fixture->setCellText(0, QStringLiteral("1"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(fake.countOperations(OpType::WriteBit), 1);
    QCOMPARE(fake.countOperations(OpType::ReadBits), 0);
    QCOMPARE(fake.coil(0), uint8_t(1));
}

void TestTcpWriteFunctions::prewriteReadsAffectWritesAndRespectToggle()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();
    adapter->setReadOutputsBeforeWrite(true);

    // Coil write triggers a coil pre-read.
    fake.setCoil(0, 1);
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_COIL, 0, 1, EUtils::Bin);
    QCOMPARE(fake.countOperations(OpType::ReadBits), 1);
    QCOMPARE(fake.lastOperation(OpType::ReadBits)->address, 0);
    QCOMPARE(fake.lastOperation(OpType::ReadBits)->count, 1);
    QCOMPARE(adapter->packets(), 0);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1"));
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(fake.countOperations(OpType::WriteBit), 1);
    const auto ops = fake.operations();
    int readIndex = -1;
    int writeIndex = -1;
    for (int i = 0; i < static_cast<int>(ops.size()); ++i) {
        if (ops[i].type == OpType::ReadBits && readIndex < 0)
            readIndex = i;
        if (ops[i].type == OpType::WriteBit)
            writeIndex = i;
    }
    QVERIFY(readIndex >= 0);
    QVERIFY(writeIndex > readIndex);

    // Multiple coil write triggers a coil pre-read with matching count.
    fake.setCoil(10, 1);
    fake.setCoil(11, 0);
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_COILS, 10, 2, EUtils::Bin);
    QCOMPARE(fake.countOperations(OpType::ReadBits), 2);
    QCOMPARE(fake.lastOperation(OpType::ReadBits)->count, 2);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1"));
    QCOMPARE(m_fixture->cellText(1), QStringLiteral("0"));

    // Register writes trigger holding-register pre-reads.
    fake.setHoldingRegister(0, 0x1234);
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1,
                                    EUtils::Dec, false);
    QCOMPARE(fake.countOperations(OpType::ReadRegisters), 1);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("4660"));
    adapter->modbusTransaction();
    QCOMPARE(fake.holdingRegister(0), uint16_t(0x1234));

    const auto floatWords = registersForFloat(1.5f, EUtils::Little);
    fake.setHoldingRegister(20, floatWords.first);
    fake.setHoldingRegister(21, floatWords.second);
    adapter->regModel->setEndian(EUtils::Little);
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 20, 2,
                                    EUtils::Float, false);
    QCOMPARE(fake.countOperations(OpType::ReadRegisters), 2);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("1.5"));

    // Disabled pre-write reads skip the read.
    adapter->setReadOutputsBeforeWrite(false);
    const int readsBefore = fake.countOperations(OpType::ReadRegisters);
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1,
                                    EUtils::Dec, false);
    QCOMPARE(fake.countOperations(OpType::ReadRegisters), readsBefore);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-"));

    // Disconnected pre-write reads are skipped.
    adapter->modbusDisConnect();
    adapter->setReadOutputsBeforeWrite(true);
    const int totalOpsBefore = static_cast<int>(fake.operations().size());
    m_fixture->configureTransaction(1, MODBUS_FC_WRITE_SINGLE_COIL, 0, 1, EUtils::Bin);
    QCOMPARE(static_cast<int>(fake.operations().size()), totalOpsBefore);
}

void TestTcpWriteFunctions::prewriteReadValidationRejectsInvalidWrites()
{
    FakeLibModbus &fake = m_fixture->fake();
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();
    adapter->setReadOutputsBeforeWrite(true);

    // Odd float register write is rejected during addItems/pre-write.
    const int readsBefore = fake.countOperations(OpType::ReadRegisters);
    QSignalSpy adapterErrorSpy(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->configureAdapter(1, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, 0, 3);
    m_fixture->configureModel(EUtils::Float, true, false);
    adapter->addItems();
    QCOMPARE(adapterErrorSpy.count(), 1);
    QCOMPARE(fake.countOperations(OpType::ReadRegisters), readsBefore);

    // A write quantity beyond the write limit must not cause a pre-read.
    const int bitReadsBefore = fake.countOperations(OpType::ReadBits);
    QSignalSpy errorSpy2(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->configureAdapter(1, MODBUS_FC_WRITE_MULTIPLE_COILS, 0, 1969);
    m_fixture->configureModel(EUtils::Bin, false, false);
    adapter->addItems();
    QCOMPARE(errorSpy2.count(), 1);
    QCOMPARE(fake.countOperations(OpType::ReadBits), bitReadsBefore);
}

void TestTcpWriteFunctions::noContextWriteRejected()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();
    m_fixture->configureAdapter(1, MODBUS_FC_WRITE_SINGLE_REGISTER, 0, 1);
    m_fixture->configureModel(EUtils::Dec, true, false);
    adapter->addItems();
    m_fixture->setCellText(0, QStringLiteral("5"));
    const int opsBefore = static_cast<int>(fake.operations().size());

    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
    QSignalSpy busySpy(adapter, &ModbusAdapter::transactionBusyChanged);
    adapter->modbusTransaction();

    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(refreshSpy.count(), 0);
    QCOMPARE(busySpy.count(), 0);
    QCOMPARE(adapter->packets(), 0);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(static_cast<int>(fake.operations().size()), opsBefore);
}

QTEST_MAIN(TestTcpWriteFunctions)
#include "tst_tcp_write_functions.moc"
