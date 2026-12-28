#include <QtTest/QtTest>
#include <QSignalSpy>

#include "eutils.h"
#include "adaptertestfixture.h"
#include "QsLog.h"

using FakeModbus::OpType;
using FakeModbus::FakeLibModbus;

class TestTcpConnection : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void cleanup();

    void connectParametersIPv4NormalizationAndObserver();
    void debugLoggingSetsDebugFlag();
    void connectValidationRejectsBeforeIo();
    void connectFailureStagesCleanup();
    void disconnectAndReconnectLifecycle();
    void connectWhileConnectedReplacesContext();

private:
    AdapterTestFixture *m_fixture = nullptr;
};

void TestTcpConnection::init()
{
    m_fixture = new AdapterTestFixture();
}

void TestTcpConnection::cleanup()
{
    m_fixture->destroyAdapter();
    QString error;
    QVERIFY2(m_fixture->lifecycleClean(&error), qPrintable(error));
    delete m_fixture;
    m_fixture = nullptr;
}

void TestTcpConnection::connectParametersIPv4NormalizationAndObserver()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    QSignalSpy clearedSpy(adapter, &ModbusAdapter::errorCleared);

    adapter->setSlave(7);
    m_fixture->connectTcp(QStringLiteral("127.000.000.001"), 1502, 3000);

    QVERIFY(adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::TCP));
    QCOMPARE(adapter->endpoint(), QStringLiteral("127.0.0.1:1502"));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(clearedSpy.count(), 1);
    QCOMPARE(fake.liveContextCount(), 1);

    const auto create = fake.lastOperation(OpType::CreateTcp);
    QVERIFY(create != nullptr);
    QCOMPARE(QString::fromStdString(create->text), QStringLiteral("127.0.0.1"));
    QCOMPARE(create->value, 1502);
    QCOMPARE(fake.countOperations(OpType::CreateRtu), 0);

    // TCP connection does not perform a connect-time set_slave.
    QCOMPARE(fake.countOperations(OpType::SetSlave), 0);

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
    QVERIFY(info->isTcp);
    QVERIFY(info->connected);
    QVERIFY(info->observerRegistered);
    QCOMPARE(QString::fromStdString(info->ip), QStringLiteral("127.0.0.1"));
    QCOMPARE(info->port, 1502);
    QCOMPARE(info->errorRecovery, int(MODBUS_ERROR_RECOVERY_PROTOCOL));
    QCOMPARE(info->timeoutSec, uint32_t(3));
    QCOMPARE(info->timeoutUsec, uint32_t(0));

    // Minimum timeout and whitespace-padded IPv4 with leading zeroes.
    adapter->modbusDisConnect();
    fake.clearFailures();
    m_fixture->connectTcp(QStringLiteral(" 192.168.001.010 "), 502, 50);
    QVERIFY(adapter->isConnected());
    QCOMPARE(adapter->endpoint(), QStringLiteral("192.168.1.10:502"));
    const auto minTimeout = fake.lastOperation(OpType::SetResponseTimeout);
    QVERIFY(minTimeout != nullptr);
    QCOMPARE(minTimeout->value, 0);
    QCOMPARE(minTimeout->second, 50000);
    QCOMPARE(QString::fromStdString(fake.lastOperation(OpType::CreateTcp)->text),
             QStringLiteral("192.168.1.10"));
    QCOMPARE(fake.lastOperation(OpType::CreateTcp)->value, 502);
}

void TestTcpConnection::debugLoggingSetsDebugFlag()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    QsLogging::Logger::instance().setLoggingLevel(QsLogging::DebugLevel);
    m_fixture->connectTcp();
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.countOperations(OpType::SetDebug), 1);
    QCOMPARE(fake.lastOperation(OpType::SetDebug)->value, 1);
    QVERIFY(fake.lastLiveContextInfo()->debug);

    adapter->modbusDisConnect();
    QsLogging::Logger::instance().setLoggingLevel(QsLogging::OffLevel);
    m_fixture->connectTcp();
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.countOperations(OpType::SetDebug), 1);
    QVERIFY(!fake.lastLiveContextInfo()->debug);
}

void TestTcpConnection::connectValidationRejectsBeforeIo()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    struct Case {
        QString ip;
        int port;
        int timeout;
    };
    const QList<Case> cases = {
        {QString(), 502, 1},
        {QStringLiteral("   "), 502, 1},
        {QStringLiteral("999.1.1.1"), 502, 1},
        {QStringLiteral("1.2.3"), 502, 1},
        {QStringLiteral("1.2.3.4.5"), 502, 1},
        {QStringLiteral("abc"), 502, 1},
        {QStringLiteral("127.0.0.1"), 0, 1},
        {QStringLiteral("127.0.0.1"), 65536, 1},
        {QStringLiteral("127.0.0.1"), 502, 0},
        {QStringLiteral("127.0.0.1"), 502, -1}
    };

    for (const Case &c : cases) {
        QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
        m_fixture->connectTcp(c.ip, c.port, c.timeout);
        QVERIFY(!adapter->isConnected());
        QCOMPARE(adapter->modbusMode(), int(EUtils::None));
        QVERIFY(adapter->endpoint().isEmpty());
        QVERIFY(adapter->m_modbus == nullptr);
        QCOMPARE(fake.liveContextCount(), 0);
        QCOMPARE(fake.countOperations(OpType::CreateTcp), 0);
        QCOMPARE(fake.countOperations(OpType::Connect), 0);
        QCOMPARE(errorSpy.count(), 1);
        QVERIFY(!errorSpy.at(0).at(0).toString().isEmpty());
    }
}

void TestTcpConnection::connectFailureStagesCleanup()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    fake.failNext(OpType::CreateTcp, EACCES);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->connectTcp();
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QVERIFY(adapter->m_modbus == nullptr);
    QCOMPARE(fake.liveContextCount(), 0);
    QCOMPARE(fake.countOperations(OpType::CreateTcp), 1);
    QCOMPARE(fake.countOperations(OpType::Free), 0);
    QCOMPARE(fake.countOperations(OpType::Connect), 0);
    QCOMPARE(fake.countOperations(OpType::SetObserveCallback), 0);

    fake.clearFailures();
    fake.failNext(OpType::Connect, ECONNREFUSED);
    QSignalSpy errorSpy2(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->connectTcp();
    QCOMPARE(errorSpy2.count(), 1);
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QVERIFY(adapter->m_modbus == nullptr);
    QCOMPARE(fake.liveContextCount(), 0);
    QCOMPARE(fake.countOperations(OpType::CreateTcp), 2);
    QCOMPARE(fake.countOperations(OpType::Free), 1);
    QCOMPARE(fake.countOperations(OpType::Connect), 1);
    QCOMPARE(fake.countOperations(OpType::Close), 0);
    QCOMPARE(fake.countOperations(OpType::SetObserveCallback), 0);

    QSignalSpy clearedSpy(adapter, &ModbusAdapter::errorCleared);
    m_fixture->connectTcp();
    QVERIFY(adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::TCP));
    QCOMPARE(clearedSpy.count(), 1);
    QCOMPARE(fake.liveContextCount(), 1);
}

void TestTcpConnection::disconnectAndReconnectLifecycle()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    m_fixture->connectTcp();
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.lastOperation(OpType::SetObserveCallback)->value, 1);

    adapter->modbusDisConnect();
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QVERIFY(adapter->m_modbus == nullptr);
    QCOMPARE(fake.liveContextCount(), 0);

    const auto ops = fake.operations();
    int clearIndex = -1;
    int closeIndex = -1;
    int freeIndex = -1;
    for (int i = 0; i < static_cast<int>(ops.size()); ++i) {
        if (ops[i].type == OpType::SetObserveCallback && ops[i].value == 0)
            clearIndex = i;
        if (ops[i].type == OpType::Close)
            closeIndex = i;
        if (ops[i].type == OpType::Free)
            freeIndex = i;
    }
    QVERIFY(clearIndex >= 0);
    QVERIFY(closeIndex > clearIndex);
    QVERIFY(freeIndex > closeIndex);

    const int countBefore = static_cast<int>(fake.operations().size());
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    adapter->modbusDisConnect();
    QCOMPARE(static_cast<int>(fake.operations().size()), countBefore);
    QCOMPARE(errorSpy.count(), 0);

    m_fixture->connectTcp();
    QVERIFY(adapter->isConnected());
    const auto observeOps = fake.operationsOfType(OpType::SetObserveCallback);
    QCOMPARE(observeOps.size(), size_t(3));
    QCOMPARE(observeOps[0].value, 1);
    QCOMPARE(observeOps[1].value, 0);
    QCOMPARE(observeOps[2].value, 1);
    QCOMPARE(fake.liveContextCount(), 1);

    adapter->modbusDisConnect();
    QCOMPARE(fake.liveContextCount(), 0);
}

void TestTcpConnection::connectWhileConnectedReplacesContext()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();

    m_fixture->connectTcp(QStringLiteral("127.0.0.1"), 502, 50);
    QVERIFY(adapter->isConnected());
    QCOMPARE(fake.liveContextCount(), 1);

    m_fixture->connectTcp(QStringLiteral("10.0.0.5"), 1502, 2000);
    QVERIFY(adapter->isConnected());
    QCOMPARE(adapter->endpoint(), QStringLiteral("10.0.0.5:1502"));
    QCOMPARE(fake.liveContextCount(), 1);
    QCOMPARE(fake.countOperations(OpType::Close), 1);
    QCOMPARE(fake.countOperations(OpType::Free), 1);
    QCOMPARE(fake.countOperations(OpType::CreateTcp), 2);

    fake.failNext(OpType::CreateTcp, EACCES);
    QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
    m_fixture->connectTcp();
    QCOMPARE(errorSpy.count(), 1);
    QVERIFY(!adapter->isConnected());
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QVERIFY(adapter->endpoint().isEmpty());
    QCOMPARE(fake.liveContextCount(), 0);
    QCOMPARE(fake.countOperations(OpType::Close), 2);
    QCOMPARE(fake.countOperations(OpType::Free), 2);
}

QTEST_MAIN(TestTcpConnection)
#include "tst_tcp_connection.moc"
