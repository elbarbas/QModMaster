#ifndef FAKE_LIBMODBUS_H
#define FAKE_LIBMODBUS_H

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "modbus.h"

namespace FakeModbus {

enum class OpType {
    CreateRtu,
    CreateTcp,
    Free,
    Connect,
    Close,
    SetSlave,
    SetErrorRecovery,
    SetResponseTimeout,
    SetDebug,
    SetObserveCallback,
    ReadBits,
    ReadInputBits,
    ReadRegisters,
    ReadInputRegisters,
    WriteBit,
    WriteRegister,
    WriteBits,
    WriteRegisters,
    Flush
};

struct Operation {
    OpType type = OpType::Flush;
    int contextId = 0;
    int slave = 0;
    int address = 0;
    int count = 0;
    int value = 0;
    int second = 0;
    int flag = 0;
    int result = 0;
    int errnoValue = 0;
    std::string text;
    std::vector<uint8_t> bytes;
    std::vector<uint16_t> words;
};

struct ContextInfo {
    int id = 0;
    bool isTcp = false;
    bool connected = false;
    bool observerRegistered = false;
    bool debug = false;
    std::string device;
    std::string ip;
    int port = 0;
    int baud = 0;
    char parity = 0;
    int dataBits = 0;
    int stopBits = 0;
    int slave = 0;
    int errorRecovery = 0;
    uint32_t timeoutSec = 0;
    uint32_t timeoutUsec = 0;
};

struct ScriptedFailure {
    int errnoValue = 0;
    int returnValue = -1;
};

struct FakeContext {
    ContextInfo info;
    modbus_observe_fn observer = nullptr;
    void *observerUserData = nullptr;
};

class FakeLibModbus {
public:
    static FakeLibModbus &instance();

    void reset();

    void setCoil(int address, uint8_t value);
    uint8_t coil(int address) const;
    void setDiscreteInput(int address, uint8_t value);
    uint8_t discreteInput(int address) const;
    void setHoldingRegister(int address, uint16_t value);
    uint16_t holdingRegister(int address) const;
    void setInputRegister(int address, uint16_t value);
    uint16_t inputRegister(int address) const;
    void clearSlaveData();

    void failNext(OpType type, int errnoValue, int returnValue = -1);
    void clearFailures();

    const std::vector<Operation> &operations() const { return m_operations; }
    int countOperations(OpType type) const;
    const Operation *lastOperation(OpType type) const;
    std::vector<Operation> operationsOfType(OpType type) const;

    int liveContextCount() const { return static_cast<int>(m_liveContexts.size()); }
    int doubleFreeCount() const { return m_doubleFreeCount; }
    int invalidFreeCount() const { return m_invalidFreeCount; }
    int useAfterFreeCount() const { return m_useAfterFreeCount; }
    int invalidContextOpCount() const { return m_invalidContextOpCount; }
    bool hasLifecycleErrors() const;

    const ContextInfo *lastLiveContextInfo() const;
    std::vector<ContextInfo> contextHistory() const { return m_contextHistory; }
    char lastObserverCallbackRegistered() const;

    // Internal helpers used by the C shim
    void recordOperation(const Operation &op);
    bool takeFailure(OpType type, ScriptedFailure *out);
    FakeContext *createContext(bool isTcp);
    FakeContext *lookupContext(modbus_t *ctx, OpType operation);
    bool freeContext(modbus_t *ctx);
    void appendContextHistory(const ContextInfo &info);
    int nextContextId();

private:
    FakeLibModbus();

    std::vector<Operation> m_operations;
    std::map<OpType, std::vector<ScriptedFailure>> m_failures;
    std::map<modbus_t *, FakeContext *> m_liveContexts;
    std::set<modbus_t *> m_freedContexts;
    std::vector<ContextInfo> m_contextHistory;
    std::vector<uint8_t> m_coils;
    std::vector<uint8_t> m_discreteInputs;
    std::vector<uint16_t> m_holdingRegisters;
    std::vector<uint16_t> m_inputRegisters;
    int m_nextContextId = 1;
    int m_doubleFreeCount = 0;
    int m_invalidFreeCount = 0;
    int m_useAfterFreeCount = 0;
    int m_invalidContextOpCount = 0;
    char m_lastObserverRegistered = 0;
};

} // namespace FakeModbus

#endif // FAKE_LIBMODBUS_H
