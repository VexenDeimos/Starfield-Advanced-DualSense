#include <StarfieldDualSense/BluetoothDigipick.h>
#include <StarfieldDualSense/Types.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
    using namespace std::chrono_literals;
    using sds::BluetoothDigipick;
    using sds::TouchState;
    using Clock = std::chrono::steady_clock;

    void check(bool ok, const std::string& label)
    {
        std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
        if (!ok) std::exit(EXIT_FAILURE);
    }

    bool quiet(const TouchState& s)
    {
        return s.dpad == 8 && !s.l1 && !s.r1;
    }

    struct Session
    {
        BluetoothDigipick route{};
        Clock::time_point now{10s};
        std::uint64_t generation{};
        TouchState input{};

        TouchState tick(bool open = true, bool interactive = true, bool fresh = true)
        {
            now += 5ms;
            if (fresh) ++generation;
            return route.update(input, open, interactive, generation, now);
        }
    };

    // Count distinct down edges, not the number of frames a button stays down.
    bool hold(int hz, bool right)
    {
        Session s;
        s.tick();
        s.input.leftX = s.input.rightX = right ? 255 : 0;
        const auto first = s.now + 5ms;
        const auto frame = std::chrono::microseconds{1'000'000 / hz};
        int turns = 0, selections = 0;
        TouchState prior{};
        for (auto elapsed = 0us; elapsed < 1500ms; elapsed += frame) {
            const auto t = first + elapsed;
            const auto out = s.route.update(s.input, true, true, ++s.generation, t);
            if (out.leftX != 128 || out.rightX != 128 || (right ? out.l1 : out.r1))
                return false;
            if (out.dpad != 8 && out.dpad != (right ? 2 : 6)) return false;
            if (out.dpad != 8 && prior.dpad == 8) {
                const auto due = turns == 0 ? 0ms : 500ms + 100ms * (turns - 1);
                if (elapsed < due || elapsed >= due + frame) return false;
                ++turns;
            }
            if ((out.l1 || out.r1) && !prior.l1 && !prior.r1) ++selections;
            if (elapsed == 0us && (turns != 1 || selections != 1)) return false;
            prior = out;
        }
        return turns == 11 && selections == 1 && quiet(prior);
    }
}

int main()
{
    Session s;
    s.input.leftX = 0;
    s.input.rightX = 255;
    s.input.l2 = 223;
    s.input.r2 = 45;
    s.input.l3 = s.input.r3 = true;
    check(s.tick(false) == s.input, "Gameplay input passes through unchanged");
    auto mirror = s.input;
    BluetoothDigipick::maskHorizontal(mirror);
    auto expected = s.input;
    expected.leftX = expected.rightX = 128;
    check(mirror == expected, "Masking the mirror preserves other controller inputs");
    check(quiet(s.tick()), "Entering the menu with both sticks held produces no press");
    s.input.leftX = 128;
    s.tick();
    s.input.leftX = 0;
    expected.dpad = 6;
    check(s.tick() == expected, "Each axis arms independently and unrelated buttons survive");

    for (int hz : {30, 60, 120, 144, 240}) {
        check(hold(hz, false) && hold(hz, true),
              std::to_string(hz) + " Hz, both directions rotate immediately, repeat after 500 ms at 100 ms intervals and select once");
    }

    Session slow;
    slow.tick();
    slow.input.leftX = 255;
    slow.tick();
    for (int i = 0; i < 99; ++i) slow.tick();
    // Jump from +495 ms to +625 ms, skipping two repeat deadlines.
    slow.now += 125ms;
    check(slow.tick().dpad == 2, "A slow frame delivers one due step");
    bool noBurst = true;
    for (int i = 1; i < 20; ++i) {
        const auto step = slow.tick();
        if (i >= 6) noBurst &= quiet(step);
    }
    check(noBurst && slow.tick().dpad == 2, "Skipped repeats do not arrive as a burst");

    Session tap;
    tap.tick();
    tap.input.leftX = tap.input.rightX = 255;
    auto out = tap.tick();
    check(out.dpad == 2 && out.r1 && !out.l1, "Rightward nudge maps to D-pad right and R1");
    for (int i = 0; i < 8; ++i) out = tap.tick();
    check(quiet(out), "Short pulses release before native button auto-repeat");
    tap.input.leftX = tap.input.rightX = 0;
    out = tap.tick();
    check(out.dpad == 6 && out.l1 && !out.r1, "Direct reversal selects and rotates in the other direction");
    tap.input = {};
    bool stopped = true;
    for (int i = 0; i < 160; ++i) stopped &= quiet(tap.tick());
    check(stopped, "Returning to center cancels all pending repeats");
    tap.input.rightX = 0;
    check(tap.tick().l1, "Recentering rearms the same pattern direction");

    Session vertical;
    vertical.tick();
    vertical.input.leftX = 212;
    vertical.input.leftY = 0;
    vertical.input.rightX = 42;
    vertical.input.rightY = 255;
    check(quiet(vertical.tick()), "Vertical-dominant movement does not turn or select");
    vertical.input = {};
    vertical.input.leftX = 134;
    vertical.input.rightX = 122;
    check(quiet(vertical.tick()), "Small center drift produces no button events");
    vertical.input.leftX = vertical.input.rightX = 225;
    out = vertical.tick();
    check(out.dpad == 2 && out.r1, "Both axes engage on a deliberate horizontal nudge");
    for (int i = 0; i < 10; ++i) vertical.tick();
    vertical.input.leftY = vertical.input.rightY = 20;
    vertical.tick();
    vertical.input.leftY = vertical.input.rightY = 128;
    check(quiet(vertical.tick()), "Crossing the diagonal and back without centering X cannot trigger extra steps");

    Session physical;
    physical.tick();
    physical.input.leftX = physical.input.rightX = 255;
    physical.input.dpad = 7;
    out = physical.tick();
    check(out.dpad == 7 && out.r1 && !out.l1, "A real diagonal D-pad input wins without blocking selection");
    physical.input.dpad = 8;
    for (int i = 0; i < 120; ++i) out = physical.tick();
    check(quiet(out), "D-pad release cannot restart an overlapping stick hold");
    physical.input = {};
    physical.tick();
    physical.input.leftX = physical.input.rightX = 0;
    physical.input.r1 = true;
    out = physical.tick();
    check(out.dpad == 6 && !out.l1 && out.r1, "Existing R1 wins over left selection without blocking rotation");
    physical.input.r1 = false;
    check(!physical.tick().l1, "Shoulder release cannot cause a delayed pattern step");
    physical.input = {};
    physical.tick();
    physical.input.leftX = physical.input.rightX = 255;
    physical.tick();
    physical.input.dpad = 6;
    physical.input.l1 = true;
    out = physical.tick();
    check(out.dpad == 6 && out.l1 && !out.r1, "Opposing physical controls take over mid-pulse without a chord");
    physical.input.dpad = 8;
    physical.input.l1 = false;
    bool noReplay = true;
    for (int i = 0; i < 125; ++i) noReplay &= quiet(physical.tick());
    check(noReplay, "A held stick cannot resume after a physical override until neutral");

    Session gate;
    gate.tick();
    gate.input.leftX = gate.input.rightX = 255;
    gate.tick();
    check(quiet(gate.tick(true, false)) && quiet(gate.tick()), "Focus loss cancels the press until neutral");
    gate.input = {};
    gate.tick();
    gate.input.leftX = gate.input.rightX = 255;
    gate.tick();
    check(gate.tick(false) == gate.input && quiet(gate.tick()), "Closing and reopening the lock clears an active press");
    gate.input = {};
    gate.tick();
    gate.input.leftX = gate.input.rightX = 0;
    gate.tick();
    gate.route.reset();
    check(quiet(gate.tick()), "Disconnect and reconnect cannot replay a held stick");
    gate.input = {};
    gate.tick();
    gate.input.leftX = gate.input.rightX = 0;
    gate.tick();
    bool staleQuiet = true;
    for (int i = 0; i < 150; ++i) {
        out = gate.tick(true, true, false);
        if (i >= 30) staleQuiet &= quiet(out);
    }
    for (int i = 0; i < 120; ++i) staleQuiet &= quiet(gate.tick());
    check(staleQuiet, "Frozen HID generations cannot repeat or replay on recovery");
    gate.input = {};
    gate.tick();
    gate.input.leftX = gate.input.rightX = 0;
    out = gate.tick();
    check(out.dpad == 6 && out.l1 && !out.r1, "Neutral and a fresh nudge recover both axes");
    return EXIT_SUCCESS;
}
