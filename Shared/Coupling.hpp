#pragma once
#include "Model.hpp"
#include "Trace.hpp"
#include <array>
#include <cstdint>
#include <mutex>
#include <span>
#include <optional>
#include <thread>
#include <atomic>
namespace hydra {
// Zero-based Modbus addresses, separate holding (command) and input (feedback) banks.
struct BoundMapping {Mapping mapping; unsigned field; double minimum,maximum,value; bool enumerated=false; std::optional<double> pending;};
struct CouplingStatus {bool configured=false; std::string revision; std::vector<BoundMapping> fields; std::uint64_t requests=0,rejected=0,accepted=0,applied=0,failed=0;};
class CouplingBank {
    mutable std::mutex mutex_; CouplingStatus status_; Trace& trace_;
public:
    explicit CouplingBank(Trace& t):trace_(t){}
    void configure(std::string revision,std::vector<BoundMapping> fields);
    void clear(); CouplingStatus status() const;
    // PDU handler is also the in-process loopback adapter; no network I/O here.
    std::vector<std::uint8_t> request(std::span<const std::uint8_t> pdu);
    void take(std::vector<std::pair<unsigned,double>>& commands);
    void publish(std::span<const std::pair<unsigned,double>> values,bool applied,bool failed);
};
// First IPv4 address of this computer (not loopback); "127.0.0.1" when there is none. Shown as the SIMIT "Localhost" address.
std::string localHostAddress();
class ModbusServer {
    CouplingBank& bank_; Trace& trace_; std::thread thread_; std::atomic<bool> stop_{false},listening_{false},connected_{false}; std::atomic<unsigned> port_{0};
public:
    ModbusServer(CouplingBank& b,Trace& t):bank_(b),trace_(t){}
    ~ModbusServer(){stop();} ModbusServer(const ModbusServer&)=delete; ModbusServer& operator=(const ModbusServer&)=delete;
    void start(unsigned port); void stop(); bool listening()const{return listening_;} bool connected()const{return connected_;} unsigned port()const{return port_;}
};
std::vector<std::uint8_t> commandPdu(const Mapping&,double);
std::string serializeMappings(const std::vector<Mapping>&); std::vector<Mapping> parseMappings(const std::string&);
}
