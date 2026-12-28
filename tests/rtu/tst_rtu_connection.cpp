#include <QtTest/QtTest>
#include <QSignalSpy>

#include "eutils.h"
#include "modbusvalidator.h"
#include "adaptertestfixture.h"
#include "QsLog.h"

using FakeModbus::OpType;
using FakeModbus::FakeLibModbus;

class TestRtuConnection : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void cleanup();

    void connectParametersAndObserver();
    void debugLoggingSetsDebugFlag();
    void connectValidationRejectsBeforeIo();
    void connectFailureStagesCleanup();
    void disconnectAndReconnectLifecycle();
    void connectWhileConnectedReplacesContext();

private:
    AdapterTestFixture *m_fixture = nullptr;
};

void TestRtuConnection::init()
{
    m_fixture = new AdapterTestFixture();
}

void TestRtuConnection::cleanup()
{
    m_fixture->destroyAdapter();
    QString error;
    QVERIFY2(m_fixture->lifecycleClean(&error), qPrintable(error));
    delete m_fixture;
    m_fixture = nullptr;
}

void TestRtuConnection::connectParametersAndObserver()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    QSignalSpy clearedSpy(adapter, &ModbusAdapter::errorCleared);

    adapter->setSlave(5);
    m_fixture->connectRtu(QStringLiteral("/dev/ttyS4"), 19200, QChar('E'), 7, 2, 3000);

    QVERIFY(adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::RTU));
    QCOMPARE(adapter->endpoint(), QStringLiteral("/dev/ttyS4"));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(clearedSpy.count(), 1);
    QCOMPARE(fake.liveContextCount(), 1);

    const auto create = fake.lastOperation(OpType::CreateRtu);
    QVERIFY(create != nullptr);
    QCOMPARE(QString::fromStdString(create->text), QStringLiteral("/dev/ttyS4"));
    QCOMPARE(create->value, 19200);
    QCOMPARE(create->flag, int('E'));
    QCOMPARE(create->address, 7);
    QCOMPARE(create->count, 2);

    const auto slave = fake.lastOperation(OpType::SetSlave);
    QVERIFY(slave != nullptr);
    QCOMPARE(slave->value, 5);

    const auto connect = fake.lastOperation(OpType::Connect);
    QVERIFY(connect != nullptr);
    QCOMPARE(connect->result, 0);

    const auto recovery = fake.lastOperation(OpType::SetErrorRecovery);
    QVERIFY(recovery != nullptr);
    QCOMPARE(recovery->value, int(MODBUS_ERROR_RECOVERY_PROTOCOL));

    const auto timeout = fake.lastOperation(OpType::SetResponseTimeout);
    QVERIFY(timeout != nullptr);
    QCOMPARE(timeout->value, 3);
    QCOMPARE(timeout->second, 0);

    const auto observe = fake.lastOperation(OpType::SetObserveCallback);
    QVERIFY(observe != nullptr);
    QCOMPARE(observe->value, 1);
    QCOMPARE(fake.countOperations(OpType::SetObserveCallback), 1);

    const FakeModbus::ContextInfo *info = fake.lastLiveContextInfo();
    QVERIFY(info != nullptr);
    QVERIFY(!info->isTcp);
    QVERIFY(info->connected);
    QVERIFY(info->observerRegistered);
    QCOMPARE(QString::fromStdString(info->device), QStringLiteral("/dev/ttyS4"));
    QCOMPARE(info->baud, 19200);
    QCOMPARE(int(info->parity), int('E'));
    QCOMPARE(info->dataBits, 7);
    QCOMPARE(info->stopBits, 2);
    QCOMPARE(info->slave, 5);
    QCOMPARE(info->errorRecovery, int(MODBUS_ERROR_RECOVERY_PROTOCOL));
    QCOMPARE(info->timeoutSec, uint32_t(3));
    QCOMPARE(info->timeoutUsec, uint32_t(0));

    // Minimum timeout and whitespace-trimmed port are accepted.
    adapter->modbusDisConnect();
    fake.clearFailures();
    m_fixture->connectRtu(QStringLiteral(" /dev/ttyS2 "), 9600, QChar('N'), 8, 1, 50);
    QVERIFY(adapter->isConnected());
    QCOMPARE(adapter->endpoint(), QStringLiteral("/dev/ttyS2"));
    const auto minTimeout = fake.lastOperation(OpType::SetResponseTimeout);
    QVERIFY(minTimeout != nullptr);
    QCOMPARE(minTimeout->value, 0);
    QCOMPARE(minTimeout->second, 50000);
    QCOMPARE(QString::fromStdString(fake.lastOperation(OpType::CreateRtu)->text),
             QStringLiteral("/dev/ttyS2"));
}

void TestRtuConnection::debugLoggingSetsDebugFlag()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    QsLogging::Logger::instance().setLoggingLevel(QsLogging::DebugLevel);
    m_fixture->connectRtu();
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.countOperations(OpType::SetDebug), 1);
    QCOMPARE(fake.lastOperation(OpType::SetDebug)->value, 1);
    QVERIFY(fake.lastLiveContextInfo()->debug);

    adapter->modbusDisConnect();
    QsLogging::Logger::instance().setLoggingLevel(QsLogging::OffLevel);
    m_fixture->connectRtu();
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.countOperations(OpType::SetDebug), 1);
    QVERIFY(!fake.lastLiveContextInfo()->debug);
}

void TestRtuConnection::connectValidationRejectsBeforeIo()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    struct Case {
        QString port;
        int baud;
        QChar parity;
        int dataBits;
        int stopBits;
        int timeout;
    };
    const QList<Case> cases = {
        {QString(), 9600, QChar('N'), 8, 1, 1},
        {QStringLiteral("   "), 9600, QChar('N'), 8, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 0, QChar('N'), 8, 1, 1},
        {QStringLiteral("/dev/ttyS0"), -5, QChar('N'), 8, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('X'), 8, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('n'), 8, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('e'), 8, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('o'), 8, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar(), 8, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 4, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 9, 1, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 8, 0, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 8, 3, 1},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 8, 1, 0},
        {QStringLiteral("/dev/ttyS0"), 9600, QChar('N'), 8, 1, -1}
    };

    int expectedErrors = 0;
    for (const Case &c : cases) {
        QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
        m_fixture->connectRtu(c.port, c.baud, c.parity, c.dataBits, c.stopBits, c.timeout);
        expectedErrors += 1;
        QVERIFY(!adapter->isConnected());
        QCOMPARE(adapter->modbusMode(), int(EUtils::None));
        QVERIFY(adapter->endpoint().isEmpty());
        QVERIFY(adapter->m_modbus == nullptr);
        QCOMPARE(fake.liveContextCount(), 0);
        QCOMPARE(fake.countOperations(OpType::CreateRtu), 0);
        QCOMPARE(fake.countOperations(OpType::Connect), 0);
        QCOMPARE(errorSpy.count(), 1);
        QVERIFY(!errorSpy.at(0).at(0).toString().isEmpty());
    }
    Q_UNUSED(expectedErrors)
}

void TestRtuConnection::connectFailureStagesCleanup()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    // Creation failure
    fake.failNext(OpType::CreateRtu, EACCES);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->connectRtu();
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QVERIFY(adapter->m_modbus == nullptr);
    QCOMPARE(fake.liveContextCount(), 0);
    QCOMPARE(fake.countOperations(OpType::CreateRtu), 1);
    QCOMPARE(fake.countOperations(OpType::Free), 0);
    QCOMPARE(fake.countOperations(OpType::Connect), 0);
    QCOMPARE(fake.countOperations(OpType::SetObserveCallback), 0);
    QCOMPARE(fake.lastOperation(OpType::CreateRtu)->result, -1);

    // set_slave failure frees the freshly created context.
    fake.clearFailures();
    fake.failNext(OpType::SetSlave, EINVAL);
    QSignalSpy errorSpy2(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->connectRtu();
    QCOMPARE(errorSpy2.count(), 1);
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QVERIFY(adapter->m_modbus == nullptr);
    QCOMPARE(fake.liveContextCount(), 0);
    QCOMPARE(fake.countOperations(OpType::CreateRtu), 2);
    QCOMPARE(fake.countOperations(OpType::Free), 1);
    QCOMPARE(fake.countOperations(OpType::Connect), 0);
    QCOMPARE(fake.countOperations(OpType::Close), 0);
    QCOMPARE(fake.countOperations(OpType::SetObserveCallback), 0);

    // Connect failure frees the context and leaves no observer/close call.
    fake.clearFailures();
    fake.failNext(OpType::Connect, ECONNREFUSED);
    QSignalSpy errorSpy3(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->connectRtu();
    QCOMPARE(errorSpy3.count(), 1);
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QVERIFY(adapter->m_modbus == nullptr);
    QCOMPARE(fake.liveContextCount(), 0);
    QCOMPARE(fake.countOperations(OpType::CreateRtu), 3);
    QCOMPARE(fake.countOperations(OpType::Free), 2);
    QCOMPARE(fake.countOperations(OpType::Connect), 1);
    QCOMPARE(fake.countOperations(OpType::Close), 0);
    QCOMPARE(fake.countOperations(OpType::SetObserveCallback), 0);

    // A subsequent valid connect succeeds with a clean lifecycle.
    QSignalSpy clearedSpy(adapter, &ModbusAdapter::errorCleared);
    m_fixture->connectRtu();
    QVERIFY(adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::RTU));
    QCOMPARE(clearedSpy.count(), 1);
    QCOMPARE(fake.liveContextCount(), 1);
}

void TestRtuConnection::disconnectAndReconnectLifecycle()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    m_fixture->connectRtu();
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.countOperations(OpType::SetObserveCallback), 1);
    QCOMPARE(fake.lastOperation(OpType::SetObserveCallback)->value, 1);

    adapter->modbusDisConnect();
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QVERIFY(adapter->m_modbus == nullptr);
    QCOMPARE(fake.liveContextCount(), 0);

    const auto ops = fake.operations();
    int observeClearIndex = -1;
    int closeIndex = -1;
    int freeIndex = -1;
    for (int i = 0; i < static_cast<int>(ops.size()); ++i) {
        if (ops[i].type == OpType::SetObserveCallback && ops[i].value == 0)
            observeClearIndex = i;
        if (ops[i].type == OpType::Close)
            closeIndex = i;
        if (ops[i].type == OpType::Free)
            freeIndex = i;
    }
    QVERIFY(observeClearIndex >= 0);
    QVERIFY(closeIndex > observeClearIndex);
    QVERIFY(freeIndex > closeIndex);

    const int opsBeforeSecondDisconnect = static_cast<int>(fake.operations().size());
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusDisConnect();
    QCOMPARE(static_cast<int>(fake.operations().size()), opsBeforeSecondDisconnect);
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));

    // Re-register the observer on reconnect.
    m_fixture->connectRtu();
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.countOperations(OpType::SetObserveCallback), 3);
    const auto observeOps = fake.operationsOfType(OpType::SetObserveCallback);
    QCOMPARE(observeOps[0].value, 1);
    QCOMPARE(observeOps[1].value, 0);
    QCOMPARE(observeOps[2].value, 1);
    QCOMPARE(fake.liveContextCount(), 1);

    adapter->modbusDisConnect();
    QCOMPARE(fake.liveContextCount(), 0);
}

void TestRtuConnection::connectWhileConnectedReplacesContext()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    m_fixture->connectRtu(QStringLiteral("/dev/ttyS0"));
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.liveContextCount(), 1);

    m_fixture->connectRtu(QStringLiteral("/dev/ttyS5"), 38400, QChar('O'), 8, 2, 2000);
    QVERIFY(adapter->isConnected());
    QCOMPARE(adapter->endpoint(), QStringLiteral("/dev/ttyS5"));
    QCOMPARE(fake.liveContextCount(), 1);
    QCOMPARE(fake.countOperations(OpType::Close), 1);
    QCOMPARE(fake.countOperations(OpType::Free), 1);
    QCOMPARE(fake.countOperations(OpType::CreateRtu), 2);

    fake.failNext(OpType::CreateRtu, EACCES);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->connectRtu();
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QCOMPARE(fake.liveContextCount(), 0);
    QCOMPARE(fake.countOperations(OpType::Close), 2);
    QCOMPARE(fake.countOperations(OpType::Free), 2);
}

QTEST_MAIN(TestRtuConnection)
#include "tst_rtu_connection.moc"
