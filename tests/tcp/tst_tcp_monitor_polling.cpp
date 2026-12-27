#include <QtTest/QtTest>
#include <QSignalSpy>

#include "eutils.h"
#include "modbus.h"
#include "adaptertestfixture.h"

using FakeModbus::OpType;
using FakeModbus::FakeLibModbus;

class TestTcpMonitorPolling : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void cleanup();

    void busMonitorFormatsTxAndRx();
    void busMonitorDisabledSuppressesAndClearWorks();
    void busMonitorUnconnectedUsesNonePrefix();
    void pollingRepeatsTransactionsAndStops();
    void invalidScanRateDoesNotStartTimer();
    void resetCountersAndStopPollSafe();

private:
    void connectMode();
    AdapterTestFixture *m_fixture = nullptr;
};

void TestTcpMonitorPolling::init()
{
    m_fixture = new AdapterTestFixture();
}

void TestTcpMonitorPolling::cleanup()
{
    m_fixture->destroyAdapter();
    QString error;
    QVERIFY2(m_fixture->lifecycleClean(&error), qPrintable(error));
    delete m_fixture;
    m_fixture = nullptr;
}

void TestTcpMonitorPolling::connectMode()
{
    m_fixture->connectTcp();
}

void TestTcpMonitorPolling::busMonitorFormatsTxAndRx()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();

    adapter->rawModel->clear();
    adapter->rawModel->enableAddLines(true);
    adapter->rawModel->setMaxNoOfLines(0);

    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 10, 2,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 0);

    const QStringList lines = adapter->rawModel->model->stringList();
    QCOMPARE(lines.size(), 2);
    QVERIFY(lines.at(0).startsWith(QStringLiteral("[TCP]>Tx > ")));
    QVERIFY(lines.at(0).contains(QStringLiteral("01  03  00  0A  AB  CD")));
    QVERIFY(lines.at(1).startsWith(QStringLiteral("[TCP]>Rx > ")));
    QVERIFY(lines.at(1).contains(QStringLiteral("01  03  02  DE  AD")));
    QVERIFY(!lines.at(0).contains(QStringLiteral("ab")));
    QVERIFY(!lines.at(1).contains(QStringLiteral("de")));
}

void TestTcpMonitorPolling::busMonitorDisabledSuppressesAndClearWorks()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();
    adapter->rawModel->clear();
    adapter->rawModel->enableAddLines(false);

    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 1,
                                    EUtils::Dec, false);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->rawModel->model->rowCount(), 0);

    adapter->rawModel->enableAddLines(true);
    adapter->modbusTransaction();
    QCOMPARE(adapter->rawModel->model->rowCount(), 2);

    adapter->rawModel->clear();
    QCOMPARE(adapter->rawModel->model->rowCount(), 0);

    adapter->modbusTransaction();
    QCOMPARE(adapter->rawModel->model->rowCount(), 2);
}

void TestTcpMonitorPolling::busMonitorUnconnectedUsesNonePrefix()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    adapter->rawModel->enableAddLines(true);
    adapter->rawModel->setMaxNoOfLines(0);

    const uint8_t tx[] = {0x0A, 0xBC};
    const uint8_t rx[] = {0x0D, 0xEF};
    adapter->busMonitorRequestData(tx, 2);
    adapter->busMonitorResponseData(rx, 2);

    const QStringList lines = adapter->rawModel->model->stringList();
    QCOMPARE(lines.size(), 2);
    QVERIFY(lines.at(0).startsWith(QStringLiteral("Tx > ")));
    QVERIFY(lines.at(0).contains(QStringLiteral("0A  BC")));
    QVERIFY(!lines.at(0).startsWith(QLatin1Char('[')));
    QVERIFY(lines.at(1).startsWith(QStringLiteral("Rx > ")));
    QVERIFY(lines.at(1).contains(QStringLiteral("0D  EF")));
    QVERIFY(!lines.at(1).startsWith(QLatin1Char('[')));
    QCOMPARE(adapter->modbusMode(), int(EUtils::None));
    QCOMPARE(adapter->packets(), 0);
    QCOMPARE(adapter->errors(), 0);
}

void TestTcpMonitorPolling::pollingRepeatsTransactionsAndStops()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();
    connectMode();

    fake.setHoldingRegister(0, 42);
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 1,
                                    EUtils::Dec, false);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("-"));

    QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
    adapter->setScanRate(20);
    adapter->startPollTimer();
    QVERIFY(adapter->isPolling());
    QTRY_VERIFY_WITH_TIMEOUT(adapter->packets() >= 2, 1000);
    QCOMPARE(adapter->errors(), 0);
    QVERIFY(refreshSpy.count() >= 2);
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("42"));

    adapter->stopPollTimer();
    QVERIFY(!adapter->isPolling());
    const int packetsAtStop = adapter->packets();
    QTest::qWait(60);
    QCOMPARE(adapter->packets(), packetsAtStop);

    fake.setHoldingRegister(0, 43);
    adapter->setScanRate(15);
    adapter->startPollTimer();
    QVERIFY(adapter->isPolling());
    QTRY_VERIFY_WITH_TIMEOUT(adapter->packets() > packetsAtStop, 1000);
    adapter->stopPollTimer();
    QCOMPARE(m_fixture->cellText(0), QStringLiteral("43"));
    QCOMPARE(adapter->errors(), 0);
}

void TestTcpMonitorPolling::invalidScanRateDoesNotStartTimer()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    connectMode();
    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 1,
                                    EUtils::Dec, false);

    for (int rate : {0, -1, -1000}) {
        adapter->setScanRate(rate);
        QSignalSpy errorSpy(adapter, &ModbusAdapter::errorOccurred);
        adapter->startPollTimer();
        QCOMPARE(errorSpy.count(), 1);
        QVERIFY(!errorSpy.at(0).at(0).toString().isEmpty());
        QVERIFY(!adapter->isPolling());
        QTest::qWait(40);
        QCOMPARE(adapter->packets(), 0);
    }
}

void TestTcpMonitorPolling::resetCountersAndStopPollSafe()
{
    ModbusAdapter *adapter = m_fixture->adapter();
    FakeLibModbus &fake = m_fixture->fake();
    connectMode();

    adapter->stopPollTimer();
    QVERIFY(!adapter->isPolling());

    m_fixture->configureTransaction(1, MODBUS_FC_READ_HOLDING_REGISTERS, 0, 2,
                                    EUtils::Dec, false);
    fake.failNext(OpType::ReadRegisters, ETIMEDOUT);
    adapter->modbusTransaction();
    QCOMPARE(adapter->packets(), 1);
    QCOMPARE(adapter->errors(), 1);

    const int opsBefore = static_cast<int>(fake.operations().size());
    QSignalSpy refreshSpy(adapter, &ModbusAdapter::refreshView);
    adapter->resetCounters();
    QCOMPARE(adapter->packets(), 0);
    QCOMPARE(adapter->errors(), 0);
    QCOMPARE(refreshSpy.count(), 1);
    QCOMPARE(static_cast<int>(fake.operations().size()), opsBefore);
}

QTEST_MAIN(TestTcpMonitorPolling)
#include "tst_tcp_monitor_polling.moc"
