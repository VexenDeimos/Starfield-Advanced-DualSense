#include <StarfieldDualSense/EdgeButtonProbe.h>
#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace sds;
static void check(bool ok, const char* msg) {
    if (!ok) { std::cerr << "FAIL: " << msg << '\n'; std::exit(1); }
}

template<std::size_t N> void run(ConnectionType transport, std::uint8_t id, std::size_t off) {
    std::array<std::uint8_t,N> r{};
    r[0] = id; r[off+7] = 8;
    EdgeButtonProbe probe;
    auto observe = [&] { return probe.observe(ControllerType::DualSenseEdge, transport, r); };
    auto s = observe();
    check(s && s->baseline && s->held == 0 && s->pressed == 0 && s->released == 0, "baseline");
    check(!observe(), "unchanged suppressed");
    for (auto bit : {kEdgeLeftFn,kEdgeRightFn,kEdgeLeftBack,kEdgeRightBack}) {
        r[off+9] = bit; s = observe();
        check(s && !s->baseline && s->held == bit && s->pressed == bit && !s->released, "individual press");
        check(!observe(), "hold suppressed");
        r[off+9] = 0; s = observe();
        check(s && !s->held && !s->pressed && s->released == bit, "individual release");
    }
    r[off+9] = 0x50; s = observe();
    check(s && s->held == 0x50 && s->pressed == 0x50, "simultaneous press");
    r[off+9] = 0xA0; s = observe();
    check(s && s->pressed == 0xA0 && s->released == 0x50, "mixed simultaneous transitions");
    r[off+9] = 0xA7;
    check(!observe(), "standard low bits ignored");
    auto invalid = r; invalid[0] = 0;
    check(!probe.observe(ControllerType::DualSenseEdge, transport, invalid), "invalid report ID ignored");
    check(!probe.observe(ControllerType::DualSenseEdge, transport, std::span(r).first(N-1)), "truncated report ignored");
    check(!observe(), "invalid reports retain previous state");
    probe.reset(); s = observe();
    check(s && s->baseline && s->held == 0xA0 && !s->pressed && !s->released, "reconnect held baseline");
    check(!probe.observe(ControllerType::DualSense, transport, r), "standard DualSense ignored");
    s = observe(); check(s && s->baseline, "model change resets observer");
    probe.reset();
    std::vector<std::string> logs;
    auto log = [&](std::string_view line) { logs.emplace_back(line); };
    r[off+9] = 0;
    probe.trace(ControllerType::DualSenseEdge, transport, r, log);
    r[off+9] = 0x10;
    probe.trace(ControllerType::DualSenseEdge, transport, r, log);
    probe.trace(ControllerType::DualSenseEdge, transport, r, log);
    check(logs.size() == 2 && logs[1].find("pressed=0x10") != std::string::npos && logs[1].find("FnL=1 FnR=0 BackL=0 BackR=0") != std::string::npos, "transition log");
    std::cout << "PASS: " << (transport == ConnectionType::Usb ? "USB" : "Bluetooth") << " Edge button probe\n";
}
int main() {
    run<64>(ConnectionType::Usb, 0x01, 1);
    run<78>(ConnectionType::Bluetooth, 0x31, 2);
}
