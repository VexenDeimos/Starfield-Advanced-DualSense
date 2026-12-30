// Build with src/core/DualSenseReports.cpp and src/core/BluetoothDualSenseReports.cpp.
#include <StarfieldDualSense/CompanionLed.h>
#include <StarfieldDualSense/DualSenseReports.h>
#include <StarfieldDualSense/BluetoothDualSenseReports.h>
#include <StarfieldDualSense/HidOutputOwnership.h>
#include <cstdio>

namespace {
using namespace sds;
using namespace std::chrono_literals;
int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) {std::fprintf(stderr, "FAIL at line %d: %s\n", __LINE__, #x); return 1;} } while(false)

bool validCrc(const BluetoothDualSenseOutputReport& bytes)
{
    std::uint32_t crc = ~0U;
    auto feed = [&](std::uint8_t b) {
        crc ^= b;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320U : 0U);
    };
    feed(0xa2);
    for (unsigned i = 0; i < 74; ++i) feed(bytes[i]);
    for (unsigned i = 0; i < 4; ++i)
        if (bytes[74+i] != static_cast<std::uint8_t>((~crc) >> (8*i))) return false;
    return true;
}
}

int main()
{
    const auto t = CompanionLedLease::Time{} + 10s;
    CompanionLedLease lease;
    CHECK(lease.request(t) == MuteLed::Unmanaged);
    lease.publish(1, t);
    CHECK(lease.request(t) == MuteLed::Off);
    lease.publish(2, t + 10ms);
    lease.publish(2, t + 500ms);
    lease.publish(3, t + 800ms);
    CHECK(lease.request(t + 2499ms) == MuteLed::On);
    CHECK(lease.request(t + 2500ms) == MuteLed::Unmanaged);
    lease.publish(2, t + 3s);
    lease.publish(0, t + 4s);
    CHECK(lease.request(t + 4s) == MuteLed::Unmanaged);
    CHECK(nextMuteLed(MuteLed::On, MuteLed::Unmanaged) == MuteLed::Off);
    CHECK(nextMuteLed(MuteLed::Off, MuteLed::Unmanaged) == MuteLed::Unmanaged);

    CompanionLedInput input;
    input.observe(true, t);
    input.observe(true, t + 20ms);
    CHECK(!input.reassert(MuteLed::On, t + 99ms));
    CHECK(input.reassert(MuteLed::On, t + 100ms));
    CHECK(!input.reassert(MuteLed::On, t + 110ms));
    input.observe(false, t + 120ms);
    CHECK(!input.reassert(MuteLed::Unmanaged, t + 125ms));
    CHECK(!input.reassert(MuteLed::Off, t + 300ms));

    OutputState state{};
    state.lightbar = {10, 20, 60};
    state.playerLeds = 0x15;
    state.rightTrigger.mode = TriggerEffectMode::ContinuousResistance;
    state.rightTrigger.force = 123;
    state.rightTrigger.startPosition = 15;
    const auto plain = buildUsbOutputReport(state);
    CHECK((plain[2] & 3) == 0);
    for (auto led : {MuteLed::Off, MuteLed::On}) {
        state.muteLed = led;
        auto expected = plain;
        expected[2] |= 1;
        expected[9] = led == MuteLed::On ? 1 : 0;
        auto usb = buildUsbOutputReport(state);
        CHECK(usb == expected);
        applyUsbInternalSpeakerRouting(usb);
        CHECK((usb[2] & 3) == 1 && usb[9] == expected[9] && usb[10] == 0);
        applyUsbInternalSpeakerRoutingDisabled(usb);
        CHECK((usb[2] & 3) == 1 && usb[9] == expected[9] && usb[10] == 0);
        for (bool rgb : {false, true}) {
            auto bt = buildBluetoothOutputReport(state, 7, rgb);
            CHECK(bt[1] == 0x70 && bt[4] == (rgb ? 0x15 : 1) && bt[11] == expected[9]);
            CHECK(bt[12] == 0 && validCrc(bt));
            applyBluetoothCompatibleVibration(bt, 12, 34);
            applyBluetoothLightbarRelease(bt);
            CHECK(bt[11] == expected[9] && (bt[4] & 3) == 1 && validCrc(bt));
            CHECK(bt[5] == 34 && bt[6] == 12 && bt[13] == plain[11] && bt[48] == 20);
        }
    }
    resetControllerOutput(state);
    CHECK(state.muteLed == MuteLed::Off && state.rightTrigger.mode == TriggerEffectMode::Off);
    resetControllerOutput(state);
    CHECK(state.muteLed == MuteLed::Unmanaged);

    auto native = plain;
    native[1] = 0;
    native[2] = 0x83;
    native[9] = 1;
    native[10] = 0x10;
    const auto writer = kStarfieldNativeDualSenseWriterRva;
    CHECK(!filterCompetingNativeDualSenseWriteInPlace(native,true,false,writer).changed);
    companionMuteLed(1);
    CHECK(!filterCompetingNativeDualSenseWriteInPlace(native,true,true,writer).changed);
    CHECK(!filterCompetingNativeDualSenseWriteInPlace(native,true,false,writer+1).changed);
    CHECK(!filterCompetingNativeDualSenseWriteInPlace(native,false,false,writer).changed);
    CHECK(filterCompetingNativeDualSenseWriteInPlace(native,true,false,writer).changed);
    CHECK(native[2] == 0x83 && native[9] == 0 && native[10] == 0x10);
    CHECK(!filterCompetingNativeDualSenseWriteInPlace(native,true,false,writer).changed);
    // A report that never targeted the indicator must not acquire it.
    native[2] = 0x82;
    native[9] = 2;
    const auto powerOnly = native;
    CHECK(!filterCompetingNativeDualSenseWriteInPlace(native,true,false,writer).changed);
    CHECK(native == powerOnly);

    // Replay the observed game writer flags. Keep the mic mute, speaker,
    // haptic and power bits, and the Edge's 16 extra USB bytes, unchanged.
    for (unsigned mode : {2U, 1U, 0U}) {
        companionMuteLed(mode);
        for (unsigned original : {0U, 1U, 2U}) {
            for (unsigned power = 0; power < 256; ++power) {
                std::array<std::uint8_t, 64> packet{};
                packet.fill(0xA5);
                packet[0] = 0x02;
                packet[1] = 0x0C;
                packet[2] = 0x17;
                packet[9] = static_cast<std::uint8_t>(original);
                packet[10] = static_cast<std::uint8_t>(power);
                auto wanted = packet;
                wanted[1] = 0;
                wanted[2] = 3;
                if (mode) wanted[9] = mode == 2 ? 1 : 0;
                const auto result = filterCompetingNativeDualSenseWriteInPlace(
                    std::span(packet).first<48>(), true, false, writer);
                CHECK(result.changed && packet == wanted);
            }
        }
    }
    companionMuteLed(0);
    native[2] = 0x83;
    CHECK(!filterCompetingNativeDualSenseWriteInPlace(native,true,false,writer).changed);
    std::printf("PASS %d companion LED checks\n", checks);
}
