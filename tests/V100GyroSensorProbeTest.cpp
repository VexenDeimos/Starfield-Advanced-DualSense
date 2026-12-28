#include <StarfieldDualSense/GyroSensorProbe.h>

#include <array>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace sds;
using namespace std::chrono_literals;

template<std::size_t N>
void put(std::array<std::uint8_t, N>& packet, std::size_t offset,
    std::array<std::int16_t, 6> values, std::uint32_t tick)
{
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto u = static_cast<std::uint16_t>(values[i]);
        packet[offset + 15 + 2*i] = static_cast<std::uint8_t>(u);
        packet[offset + 16 + 2*i] = static_cast<std::uint8_t>(u >> 8);
    }
    for (std::size_t i = 0; i < 4; ++i)
        packet[offset + 27 + i] = static_cast<std::uint8_t>(tick >> (8*i));
}

int main()
{
    std::array<std::uint8_t, 64> usb{};
    std::array<std::uint8_t, 78> bt{};
    usb[0] = 0x01;
    bt[0] = 0x31;
    const std::array<std::int16_t, 6> values = {-32768, 32767, -1234, 0, 256, -8192};
    const auto assertDecoded = [&](const auto& data, ControllerType type, ConnectionType transport) {
        const auto s = decodeGyroSensorReport(type, transport, data);
        assert(s);
        assert(s->gyro == (std::array<std::int16_t, 3>{-32768, 32767, -1234}));
        assert(s->accel == (std::array<std::int16_t, 3>{0, 256, -8192}));
        assert(s->timestamp == 0x89abcdefu);
    };
    put(usb, 1, values, 0x89abcdefu);
    put(bt, 2, values, 0x89abcdefu);
    for (const auto type : {ControllerType::DualSense, ControllerType::DualSenseEdge}) {
        assertDecoded(usb, type, ConnectionType::Usb);
        assertDecoded(bt, type, ConnectionType::Bluetooth);
    }
    assert(!decodeGyroSensorReport(ControllerType::Unknown, ConnectionType::Usb, usb));
    assert(!decodeGyroSensorReport(ControllerType::DualSense, ConnectionType::Usb, bt));
    assert(!decodeGyroSensorReport(ControllerType::DualSense, ConnectionType::Bluetooth, usb));
    assert(!decodeGyroSensorReport(ControllerType::DualSense, ConnectionType::Virtual, usb));
    assert(!decodeGyroSensorReport(ControllerType::DualSense, ConnectionType::Usb, std::span(usb).first(63)));
    bt[0] = 1;
    assert(!decodeGyroSensorReport(ControllerType::DualSense, ConnectionType::Bluetooth, bt));
    bt[0] = 0x31;

    GyroSensorProbe probe;
    TouchState input{};
    std::vector<std::string> log;
    auto logger = [&](std::string_view s) { log.emplace_back(s); };
    const auto t = GyroSensorProbe::Clock::time_point{};
    auto sendUsb = [&](auto elapsed, std::uint32_t tick) {
        put(usb, 1, values, tick);
        probe.report(ControllerType::DualSenseEdge, ConnectionType::Usb, usb, input, t + elapsed, logger);
    };
    for (unsigned i = 0; i != 10; ++i) sendUsb(100ms * i, 10000u * i);
    assert(log.size() == 1 && log[0].find("READY transport=USB model=Edge") != std::string::npos);
    input.l2 = 32;
    // Sample timestamp wraps, including one duplicate and one timer gap.
    const std::uint32_t start = 0xfffff000u;
    for (unsigned i = 0; i <= 10; ++i) {
        const auto tick = i == 3 ? start + 2u*30000u : start + i*30000u;
        sendUsb(1s + 100ms * i, tick);
    }
    assert(log.size() == 2 && log.back().find("WINDOW transport=USB") != std::string::npos);
    assert(log.back().find("samples=11") != std::string::npos);
    assert(log.back().find("gyroMin=-32768/32767/-1234") != std::string::npos);
    assert(log.back().find("gyroMean=-32768.0/32767.0/-1234.0") != std::string::npos);
    assert(log.back().find("tickDeltaMin=30000 tickDeltaMax=60000") != std::string::npos);
    assert(log.back().find("timed=9 duplicate=1 gap=0") != std::string::npos);

    // Release discards partially captured samples.
    sendUsb(2100ms, 320000);
    input.l2 = 0;
    sendUsb(2200ms, 350000);
    input.l2 = 255;
    sendUsb(2300ms, 380000);
    sendUsb(2400ms, 410000);
    probe.suspendCapture();
    for (unsigned i = 0; i <= 10; ++i) sendUsb(2500ms + i * 100ms, 500000u + i*30000u);
    assert(log.size() == 3 && log.back().find("samples=11") != std::string::npos);

    // Long host gap drops the partial window, not an accumulated delta.
    sendUsb(3600ms, 810000);
    sendUsb(4500ms, 0);
    for (unsigned i = 1; i <= 10; ++i) sendUsb(4500ms + i * 100ms, i * 30000u);
    assert(log.size() == 4 && log.back().find("samples=11") != std::string::npos);
    // Same instance switched to BT: new connection baseline.
    probe.report(ControllerType::DualSense, ConnectionType::Bluetooth, bt, input, t + 6s, logger);
    assert(log.size() == 5 && log.back().find("READY transport=BT model=DualSense") != std::string::npos);
    for (unsigned i = 1; i <= 10; ++i) {
        // One large timestamp gap within a continuous host stream.
        put(bt, 2, values, 0x89abcdefu + i*30000u + (i >= 5 ? 1000000u : 0u));
        probe.report(ControllerType::DualSense, ConnectionType::Bluetooth, bt, input, t + 6s + i*100ms, logger);
    }
    assert(log.size() == 6 && log.back().find("gap=1") != std::string::npos);
    probe.reset();
    probe.report(ControllerType::DualSense, ConnectionType::Bluetooth, bt, input, t + 8s, logger);
    assert(log.size() == 7 && log.back().find("READY") != std::string::npos);

    // Exceptions in logging must never escape the HID report observer.
    probe.reset();
    auto throwing = [](std::string_view) { throw 1; };
    probe.report(ControllerType::DualSense, ConnectionType::Bluetooth, bt, input, t, throwing);
    std::cout << "Phase 11 Build 1: gyro report and observation tests PASS\n";
}
