#include "fake_libmodbus.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <string>

namespace FakeModbus {

namespace {

const int kAddressSpace = 65536;

const uint8_t kTxBytes[] = {0x01, 0x03, 0x00, 0x0A, 0xAB, 0xCD};
const uint8_t kRxBytes[] = {0x01, 0x03, 0x02, 0xDE, 0xAD};

void notifyObserver(FakeContext *ctx)
{
    if (ctx == nullptr || ctx->observer == nullptr)
        return;
    modbus_t *self = reinterpret_cast<modbus_t *>(ctx);
    ctx->observer(ctx->observerUserData, self, MODBUS_DIR_TX,
                  kTxBytes, static_cast<int>(sizeof(kTxBytes)));
    ctx->observer(ctx->observerUserData, self, MODBUS_DIR_RX,
                  kRxBytes, static_cast<int>(sizeof(kRxBytes)));
}

} // namespace

FakeLibModbus::FakeLibModbus()
{
    reset();
}

FakeLibModbus &FakeLibModbus::instance()
{
    static FakeLibModbus fake;
    return fake;
}

void FakeLibModbus::reset()
{
    for (auto &entry : m_liveContexts)
        delete entry.second;
    m_liveContexts.clear();
    m_freedContexts.clear();
    m_operations.clear();
    m_failures.clear();
    m_contextHistory.clear();
    m_coils.assign(kAddressSpace, 0);
    m_discreteInputs.assign(kAddressSpace, 0);
    m_holdingRegisters.assign(kAddressSpace, 0);
    m_inputRegisters.assign(kAddressSpace, 0);
    m_nextContextId = 1;
    m_doubleFreeCount = 0;
    m_invalidFreeCount = 0;
    m_useAfterFreeCount = 0;
    m_invalidContextOpCount = 0;
    m_lastObserverRegistered = 0;
}

void FakeLibModbus::setCoil(int address, uint8_t value)
{
    if (address >= 0 && address < kAddressSpace)
        m_coils[address] = value ? 1 : 0;
}

uint8_t FakeLibModbus::coil(int address) const
{
    if (address < 0 || address >= kAddressSpace)
        return 0;
    return m_coils[address];
}

void FakeLibModbus::setDiscreteInput(int address, uint8_t value)
{
    if (address >= 0 && address < kAddressSpace)
        m_discreteInputs[address] = value ? 1 : 0;
}

uint8_t FakeLibModbus::discreteInput(int address) const
{
    if (address < 0 || address >= kAddressSpace)
        return 0;
    return m_discreteInputs[address];
}

void FakeLibModbus::setHoldingRegister(int address, uint16_t value)
{
    if (address >= 0 && address < kAddressSpace)
        m_holdingRegisters[address] = value;
}

uint16_t FakeLibModbus::holdingRegister(int address) const
{
    if (address < 0 || address >= kAddressSpace)
        return 0;
    return m_holdingRegisters[address];
}

void FakeLibModbus::setInputRegister(int address, uint16_t value)
{
    if (address >= 0 && address < kAddressSpace)
        m_inputRegisters[address] = value;
}

uint16_t FakeLibModbus::inputRegister(int address) const
{
    if (address < 0 || address >= kAddressSpace)
        return 0;
    return m_inputRegisters[address];
}

void FakeLibModbus::clearSlaveData()
{
    std::fill(m_coils.begin(), m_coils.end(), 0);
    std::fill(m_discreteInputs.begin(), m_discreteInputs.end(), 0);
    std::fill(m_holdingRegisters.begin(), m_holdingRegisters.end(), 0);
    std::fill(m_inputRegisters.begin(), m_inputRegisters.end(), 0);
}

void FakeLibModbus::failNext(OpType type, int errnoValue, int returnValue)
{
    ScriptedFailure failure;
    failure.errnoValue = errnoValue;
    failure.returnValue = returnValue;
    m_failures[type].push_back(failure);
}

void FakeLibModbus::clearFailures()
{
    m_failures.clear();
}

int FakeLibModbus::countOperations(OpType type) const
{
    int count = 0;
    for (const Operation &op : m_operations) {
        if (op.type == type)
            ++count;
    }
    return count;
}

const Operation *FakeLibModbus::lastOperation(OpType type) const
{
    for (auto it = m_operations.rbegin(); it != m_operations.rend(); ++it) {
        if (it->type == type)
            return &(*it);
    }
    return nullptr;
}

std::vector<Operation> FakeLibModbus::operationsOfType(OpType type) const
{
    std::vector<Operation> result;
    for (const Operation &op : m_operations) {
        if (op.type == type)
            result.push_back(op);
    }
    return result;
}

bool FakeLibModbus::hasLifecycleErrors() const
{
    return liveContextCount() != 0 || m_doubleFreeCount != 0
            || m_invalidFreeCount != 0 || m_useAfterFreeCount != 0
            || m_invalidContextOpCount != 0;
}

const ContextInfo *FakeLibModbus::lastLiveContextInfo() const
{
    if (m_liveContexts.empty())
        return nullptr;
    return &m_liveContexts.rbegin()->second->info;
}

char FakeLibModbus::lastObserverCallbackRegistered() const
{
    return m_lastObserverRegistered;
}

void FakeLibModbus::recordOperation(const Operation &op)
{
    m_operations.push_back(op);
}

bool FakeLibModbus::takeFailure(OpType type, ScriptedFailure *out)
{
    auto it = m_failures.find(type);
    if (it == m_failures.end() || it->second.empty())
        return false;
    if (out != nullptr)
        *out = it->second.front();
    it->second.erase(it->second.begin());
    return true;
}

FakeContext *FakeLibModbus::createContext(bool isTcp)
{
    FakeContext *ctx = new FakeContext;
    ctx->info.id = nextContextId();
    ctx->info.isTcp = isTcp;
    ctx->info.slave = 1;
    modbus_t *key = reinterpret_cast<modbus_t *>(ctx);
    m_liveContexts[key] = ctx;
    return ctx;
}

FakeContext *FakeLibModbus::lookupContext(modbus_t *ctx, OpType operation)
{
    (void)operation;
    if (ctx == nullptr) {
        m_invalidContextOpCount += 1;
        return nullptr;
    }
    auto it = m_liveContexts.find(ctx);
    if (it == m_liveContexts.end()) {
        if (m_freedContexts.find(ctx) != m_freedContexts.end())
            m_useAfterFreeCount += 1;
        else
            m_invalidContextOpCount += 1;
        return nullptr;
    }
    return it->second;
}

bool FakeLibModbus::freeContext(modbus_t *ctx)
{
    Operation op;
    op.type = OpType::Free;
    if (ctx == nullptr)
        return false;

    auto it = m_liveContexts.find(ctx);
    if (it == m_liveContexts.end()) {
        if (m_freedContexts.find(ctx) != m_freedContexts.end())
            m_doubleFreeCount += 1;
        else
            m_invalidFreeCount += 1;
        op.result = -1;
        op.errnoValue = EINVAL;
        recordOperation(op);
        return false;
    }

    FakeContext *fc = it->second;
    op.contextId = fc->info.id;
    op.text = fc->info.isTcp ? fc->info.ip : fc->info.device;
    op.result = 0;
    recordOperation(op);
    m_liveContexts.erase(it);
    m_freedContexts.insert(ctx);
    delete fc;
    return true;
}

void FakeLibModbus::appendContextHistory(const ContextInfo &info)
{
    m_contextHistory.push_back(info);
}

int FakeLibModbus::nextContextId()
{
    return m_nextContextId++;
}

} // namespace FakeModbus

using namespace FakeModbus;

namespace {

FakeLibModbus &fake()
{
    return FakeLibModbus::instance();
}

int failOperation(OpType type, Operation *base, int *outErrno)
{
    ScriptedFailure failure;
    if (!fake().takeFailure(type, &failure))
        return 0;
    if (outErrno != nullptr)
        *outErrno = failure.errnoValue;
    base->result = failure.returnValue;
    base->errnoValue = failure.errnoValue;
    fake().recordOperation(*base);
    errno = failure.errnoValue;
    return 1;
}

int readRegistersCommon(modbus_t *ctx, int addr, int nb, uint8_t *destBits,
                        uint16_t *destWords, bool words, bool inputs)
{
    const OpType type = words
            ? (inputs ? OpType::ReadInputRegisters : OpType::ReadRegisters)
            : (inputs ? OpType::ReadInputBits : OpType::ReadBits);
    FakeContext *fc = fake().lookupContext(ctx, type);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }

    Operation op;
    op.type = type;
    op.contextId = fc->info.id;
    op.slave = fc->info.slave;
    op.address = addr;
    op.count = nb;

    if (destBits == nullptr && destWords == nullptr) {
        op.result = -1;
        op.errnoValue = EINVAL;
        fake().recordOperation(op);
        errno = EINVAL;
        return -1;
    }
    const int maxQuantity = words ? MODBUS_MAX_READ_REGISTERS : MODBUS_MAX_READ_BITS;
    if (nb < 1 || nb > maxQuantity) {
        op.result = -1;
        op.errnoValue = EMBXILVAL;
        fake().recordOperation(op);
        errno = EMBXILVAL;
        return -1;
    }
    if (addr < 0 || addr > kAddressSpace - nb) {
        op.result = -1;
        op.errnoValue = EINVAL;
        fake().recordOperation(op);
        errno = EINVAL;
        return -1;
    }
    if (!fc->info.connected) {
        op.result = -1;
        op.errnoValue = EIO;
        fake().recordOperation(op);
        errno = EIO;
        return -1;
    }
    if (failOperation(type, &op, &op.errnoValue))
        return op.result;

    if (words) {
        for (int i = 0; i < nb; ++i) {
            const uint16_t value = inputs ? fake().inputRegister(addr + i)
                                          : fake().holdingRegister(addr + i);
            if (destWords != nullptr)
                destWords[i] = value;
        }
    } else {
        for (int i = 0; i < nb; ++i) {
            const uint8_t value = inputs ? fake().discreteInput(addr + i)
                                         : fake().coil(addr + i);
            if (destBits != nullptr)
                destBits[i] = value;
        }
    }
    op.result = nb;
    fake().recordOperation(op);
    notifyObserver(fc);
    return nb;
}

} // namespace

extern "C" {

modbus_t *modbus_new_rtu(const char *device, int baud, char parity, int data_bit, int stop_bit)
{
    Operation op;
    op.type = OpType::CreateRtu;
    op.text = device != nullptr ? device : "";
    op.value = baud;
    op.flag = static_cast<unsigned char>(parity);
    op.address = data_bit;
    op.count = stop_bit;

    if (device == nullptr || device[0] == '\0' || baud <= 0) {
        op.result = -1;
        op.errnoValue = EINVAL;
        fake().recordOperation(op);
        errno = EINVAL;
        return nullptr;
    }

    if (failOperation(OpType::CreateRtu, &op, &op.errnoValue))
        return nullptr;

    FakeContext *ctx = fake().createContext(false);
    ctx->info.device = device;
    ctx->info.baud = baud;
    ctx->info.parity = parity;
    ctx->info.dataBits = data_bit;
    ctx->info.stopBits = stop_bit;
    fake().appendContextHistory(ctx->info);
    op.contextId = ctx->info.id;
    op.result = 0;
    fake().recordOperation(op);
    return reinterpret_cast<modbus_t *>(ctx);
}

modbus_t *modbus_new_tcp(const char *ip_address, int port)
{
    Operation op;
    op.type = OpType::CreateTcp;
    op.text = ip_address != nullptr ? ip_address : "";
    op.value = port;

    if (ip_address == nullptr || ip_address[0] == '\0' || port < 1 || port > 65535) {
        op.result = -1;
        op.errnoValue = EINVAL;
        fake().recordOperation(op);
        errno = EINVAL;
        return nullptr;
    }

    if (failOperation(OpType::CreateTcp, &op, &op.errnoValue))
        return nullptr;

    FakeContext *ctx = fake().createContext(true);
    ctx->info.ip = ip_address;
    ctx->info.port = port;
    fake().appendContextHistory(ctx->info);
    op.contextId = ctx->info.id;
    op.result = 0;
    fake().recordOperation(op);
    return reinterpret_cast<modbus_t *>(ctx);
}

void modbus_free(modbus_t *ctx)
{
    if (ctx == nullptr)
        return;
    fake().freeContext(ctx);
}

int modbus_connect(modbus_t *ctx)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::Connect);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::Connect;
    op.contextId = fc->info.id;
    ScriptedFailure failure;
    if (fake().takeFailure(OpType::Connect, &failure)) {
        op.result = failure.returnValue;
        op.errnoValue = failure.errnoValue;
        fake().recordOperation(op);
        errno = failure.errnoValue;
        return failure.returnValue;
    }
    fc->info.connected = true;
    op.result = 0;
    fake().recordOperation(op);
    return 0;
}

void modbus_close(modbus_t *ctx)
{
    if (ctx == nullptr)
        return;
    FakeContext *fc = fake().lookupContext(ctx, OpType::Close);
    if (fc == nullptr)
        return;
    Operation op;
    op.type = OpType::Close;
    op.contextId = fc->info.id;
    fc->info.connected = false;
    op.result = 0;
    fake().recordOperation(op);
}

int modbus_set_slave(modbus_t *ctx, int slave)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::SetSlave);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::SetSlave;
    op.contextId = fc->info.id;
    op.value = slave;
    ScriptedFailure failure;
    if (fake().takeFailure(OpType::SetSlave, &failure)) {
        op.result = failure.returnValue;
        op.errnoValue = failure.errnoValue;
        fake().recordOperation(op);
        errno = failure.errnoValue;
        return failure.returnValue;
    }
    if (slave < 0 || slave > 255) {
        op.result = -1;
        op.errnoValue = EINVAL;
        fake().recordOperation(op);
        errno = EINVAL;
        return -1;
    }
    fc->info.slave = slave;
    op.slave = slave;
    op.result = 0;
    fake().recordOperation(op);
    return 0;
}

int modbus_get_slave(modbus_t *ctx)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::Connect);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    return fc->info.slave;
}

int modbus_set_error_recovery(modbus_t *ctx, modbus_error_recovery_mode error_recovery)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::SetErrorRecovery);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::SetErrorRecovery;
    op.contextId = fc->info.id;
    op.value = static_cast<int>(error_recovery);
    ScriptedFailure failure;
    if (fake().takeFailure(OpType::SetErrorRecovery, &failure)) {
        op.result = failure.returnValue;
        op.errnoValue = failure.errnoValue;
        fake().recordOperation(op);
        errno = failure.errnoValue;
        return failure.returnValue;
    }
    fc->info.errorRecovery = static_cast<int>(error_recovery);
    op.result = 0;
    fake().recordOperation(op);
    return 0;
}

int modbus_set_response_timeout(modbus_t *ctx, uint32_t to_sec, uint32_t to_usec)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::SetResponseTimeout);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    if (to_usec > 999999) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::SetResponseTimeout;
    op.contextId = fc->info.id;
    op.value = static_cast<int>(to_sec);
    op.second = static_cast<int>(to_usec);
    ScriptedFailure failure;
    if (fake().takeFailure(OpType::SetResponseTimeout, &failure)) {
        op.result = failure.returnValue;
        op.errnoValue = failure.errnoValue;
        fake().recordOperation(op);
        errno = failure.errnoValue;
        return failure.returnValue;
    }
    fc->info.timeoutSec = to_sec;
    fc->info.timeoutUsec = to_usec;
    op.result = 0;
    fake().recordOperation(op);
    return 0;
}

int modbus_set_debug(modbus_t *ctx, int flag)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::SetDebug);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::SetDebug;
    op.contextId = fc->info.id;
    op.value = flag;
    ScriptedFailure failure;
    if (fake().takeFailure(OpType::SetDebug, &failure)) {
        op.result = failure.returnValue;
        op.errnoValue = failure.errnoValue;
        fake().recordOperation(op);
        errno = failure.errnoValue;
        return failure.returnValue;
    }
    fc->info.debug = flag != 0;
    op.result = 0;
    fake().recordOperation(op);
    return 0;
}

int modbus_set_observe_callback(modbus_t *ctx, modbus_observe_fn cb, void *user_data)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::SetObserveCallback);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::SetObserveCallback;
    op.contextId = fc->info.id;
    op.value = cb != nullptr ? 1 : 0;
    ScriptedFailure failure;
    if (fake().takeFailure(OpType::SetObserveCallback, &failure)) {
        op.result = failure.returnValue;
        op.errnoValue = failure.errnoValue;
        fake().recordOperation(op);
        errno = failure.errnoValue;
        return failure.returnValue;
    }
    fc->observer = cb;
    fc->observerUserData = user_data;
    fc->info.observerRegistered = cb != nullptr;
    op.result = 0;
    fake().recordOperation(op);
    return 0;
}

int modbus_flush(modbus_t *ctx)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::Flush);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::Flush;
    op.contextId = fc->info.id;
    ScriptedFailure failure;
    if (fake().takeFailure(OpType::Flush, &failure)) {
        op.result = failure.returnValue;
        op.errnoValue = failure.errnoValue;
        fake().recordOperation(op);
        errno = failure.errnoValue;
        return failure.returnValue;
    }
    op.result = 0;
    fake().recordOperation(op);
    return 0;
}

const char *modbus_strerror(int errnum)
{
    switch (errnum) {
    case EMBXILFUN:
        return "Illegal function";
    case EMBXILADD:
        return "Illegal data address";
    case EMBXILVAL:
        return "Illegal data value";
    case EMBXSFAIL:
        return "Slave device or server failure";
    case EMBXACK:
        return "Acknowledge";
    case EMBXSBUSY:
        return "Slave device or server is busy";
    case EMBXNACK:
        return "Negative acknowledge";
    case EMBXMEMPAR:
        return "Memory parity error";
    case EMBXGPATH:
        return "Gateway path unavailable";
    case EMBXGTAR:
        return "Target device failed to respond";
    case EMBBADCRC:
        return "Invalid CRC";
    case EMBBADDATA:
        return "Invalid data";
    case EMBBADEXC:
        return "Invalid exception code";
    case EMBMDATA:
        return "Too many data";
    case EMBBADSLAVE:
        return "Response not from requested slave";
    default:
        return strerror(errnum);
    }
}

int modbus_read_bits(modbus_t *ctx, int addr, int nb, uint8_t *dest)
{
    return readRegistersCommon(ctx, addr, nb, dest, nullptr, false, false);
}

int modbus_read_input_bits(modbus_t *ctx, int addr, int nb, uint8_t *dest)
{
    return readRegistersCommon(ctx, addr, nb, dest, nullptr, false, true);
}

int modbus_read_registers(modbus_t *ctx, int addr, int nb, uint16_t *dest)
{
    return readRegistersCommon(ctx, addr, nb, nullptr, dest, true, false);
}

int modbus_read_input_registers(modbus_t *ctx, int addr, int nb, uint16_t *dest)
{
    return readRegistersCommon(ctx, addr, nb, nullptr, dest, true, true);
}

int modbus_write_bit(modbus_t *ctx, int coil_addr, int status)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::WriteBit);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::WriteBit;
    op.contextId = fc->info.id;
    op.slave = fc->info.slave;
    op.address = coil_addr;
    op.value = status ? 1 : 0;
    if (!fc->info.connected) {
        op.result = -1;
        op.errnoValue = EIO;
        fake().recordOperation(op);
        errno = EIO;
        return -1;
    }
    if (coil_addr < 0 || coil_addr >= kAddressSpace) {
        op.result = -1;
        op.errnoValue = EINVAL;
        fake().recordOperation(op);
        errno = EINVAL;
        return -1;
    }
    if (failOperation(OpType::WriteBit, &op, &op.errnoValue))
        return op.result;
    fake().setCoil(coil_addr, status ? 1 : 0);
    op.result = 1;
    fake().recordOperation(op);
    notifyObserver(fc);
    return 1;
}

int modbus_write_register(modbus_t *ctx, int reg_addr, const uint16_t value)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::WriteRegister);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::WriteRegister;
    op.contextId = fc->info.id;
    op.slave = fc->info.slave;
    op.address = reg_addr;
    op.value = static_cast<int>(value);
    if (!fc->info.connected) {
        op.result = -1;
        op.errnoValue = EIO;
        fake().recordOperation(op);
        errno = EIO;
        return -1;
    }
    if (reg_addr < 0 || reg_addr >= kAddressSpace) {
        op.result = -1;
        op.errnoValue = EINVAL;
        fake().recordOperation(op);
        errno = EINVAL;
        return -1;
    }
    if (failOperation(OpType::WriteRegister, &op, &op.errnoValue))
        return op.result;
    fake().setHoldingRegister(reg_addr, value);
    op.result = 1;
    fake().recordOperation(op);
    notifyObserver(fc);
    return 1;
}

int modbus_write_bits(modbus_t *ctx, int addr, int nb, const uint8_t *src)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::WriteBits);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::WriteBits;
    op.contextId = fc->info.id;
    op.slave = fc->info.slave;
    op.address = addr;
    op.count = nb;
    if (src != nullptr && nb > 0 && nb <= 4096) {
        op.bytes.assign(src, src + nb);
        for (uint8_t &b : op.bytes)
            b = b ? 1 : 0;
    }
    if (!fc->info.connected) {
        op.result = -1;
        op.errnoValue = EIO;
        fake().recordOperation(op);
        errno = EIO;
        return -1;
    }
    if (src == nullptr || nb < 1 || nb > MODBUS_MAX_WRITE_BITS
            || addr < 0 || addr > kAddressSpace - nb) {
        op.result = -1;
        op.errnoValue = EMBXILVAL;
        fake().recordOperation(op);
        errno = EMBXILVAL;
        return -1;
    }
    if (failOperation(OpType::WriteBits, &op, &op.errnoValue))
        return op.result;
    for (int i = 0; i < nb; ++i)
        fake().setCoil(addr + i, src[i] ? 1 : 0);
    op.result = nb;
    fake().recordOperation(op);
    notifyObserver(fc);
    return nb;
}

int modbus_write_registers(modbus_t *ctx, int addr, int nb, const uint16_t *src)
{
    FakeContext *fc = fake().lookupContext(ctx, OpType::WriteRegisters);
    if (fc == nullptr) {
        errno = EINVAL;
        return -1;
    }
    Operation op;
    op.type = OpType::WriteRegisters;
    op.contextId = fc->info.id;
    op.slave = fc->info.slave;
    op.address = addr;
    op.count = nb;
    if (src != nullptr && nb > 0 && nb <= 4096)
        op.words.assign(src, src + nb);
    if (!fc->info.connected) {
        op.result = -1;
        op.errnoValue = EIO;
        fake().recordOperation(op);
        errno = EIO;
        return -1;
    }
    if (src == nullptr || nb < 1 || nb > MODBUS_MAX_WRITE_REGISTERS
            || addr < 0 || addr > kAddressSpace - nb) {
        op.result = -1;
        op.errnoValue = EMBXILVAL;
        fake().recordOperation(op);
        errno = EMBXILVAL;
        return -1;
    }
    if (failOperation(OpType::WriteRegisters, &op, &op.errnoValue))
        return op.result;
    for (int i = 0; i < nb; ++i)
        fake().setHoldingRegister(addr + i, src[i]);
    op.result = nb;
    fake().recordOperation(op);
    notifyObserver(fc);
    return nb;
}

} // extern "C"
