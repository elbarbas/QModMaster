#include <QtTest/QtTest>

#include <cerrno>
#include <cstdint>
#include <cstring>

#include "modbus-private.h"

namespace {

int g_selectCalls = 0;

unsigned int fakeIsConnected(modbus_t *ctx)
{
    Q_UNUSED(ctx)
    return 1;
}

int fakeSelect(modbus_t *ctx, fd_set *rset, struct timeval *tv, int lengthToRead)
{
    Q_UNUSED(ctx)
    Q_UNUSED(rset)
    Q_UNUSED(tv)
    Q_UNUSED(lengthToRead)
    ++g_selectCalls;
    errno = ETIMEDOUT;
    return -1;
}

} // namespace

class TestLibmodbusRtuReceive : public QObject
{
    Q_OBJECT
private slots:
    void init();

    void receiveMsgUsesBackendSelectWithRtuBackend();
    void receiveMsgRejectsNullContext();
};

void TestLibmodbusRtuReceive::init()
{
    g_selectCalls = 0;
}

void TestLibmodbusRtuReceive::receiveMsgUsesBackendSelectWithRtuBackend()
{
    modbus_backend_t backend;
    std::memset(&backend, 0, sizeof(backend));
    backend.backend_type = _MODBUS_BACKEND_TYPE_RTU;
    backend.is_connected = fakeIsConnected;
    backend.select = fakeSelect;

    modbus_t ctx;
    std::memset(&ctx, 0, sizeof(ctx));
    // Windows RTU keeps its serial HANDLE in backend_data->w_ser.fd and
    // leaves ctx->s at -1. Regression: _modbus_receive_msg used to reject
    // this with EINVAL before ever invoking the backend select callback.
    ctx.s = -1;
    ctx.backend = &backend;
    ctx.response_timeout.tv_sec = 0;
    ctx.response_timeout.tv_usec = 1000;

    uint8_t msg[256];
    errno = 0;
    const int rc = _modbus_receive_msg(&ctx, msg, MSG_CONFIRMATION);

    QCOMPARE(rc, -1);
#ifdef _WIN32
    QCOMPARE(g_selectCalls, 1);
    QCOMPARE(errno, ETIMEDOUT);
#else
    // POSIX backends still require a valid descriptor in ctx->s.
    QCOMPARE(g_selectCalls, 0);
    QCOMPARE(errno, EINVAL);
#endif
}

void TestLibmodbusRtuReceive::receiveMsgRejectsNullContext()
{
    uint8_t msg[256];
    errno = 0;
    QCOMPARE(_modbus_receive_msg(nullptr, msg, MSG_CONFIRMATION), -1);
    QCOMPARE(errno, EINVAL);
}

QTEST_MAIN(TestLibmodbusRtuReceive)
#include "tst_libmodbus_rtu_receive.moc"
