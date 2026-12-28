#include <StarfieldDualSense/ShipDualTriggerRouter.h>
#include <chrono>
#include <cstdlib>
#include <iostream>

using namespace std::chrono_literals;
using R = sds::ShipDualTriggerRouter;
using S = R::Side;
using F = R::Family;
using Time = R::Time;

int main()
{
    unsigned failures = 0;
    auto check = [&](bool ok, const char* label) {
        std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
        if (!ok) ++failures;
    };
    constexpr auto t = Time{100s};
    constexpr unsigned laser = 0x7f83a79bu;
    constexpr unsigned cannon = 0x38dbbdf3u;
    for (const bool bt : {false, true}) {
        for (const S first : {S::Left, S::Right}) {
            R r;
            const auto second = first == S::Left ? S::Right : S::Left;
            auto shot = [&](S side, Time when) {
                return side == S::Left ? r.shot(cannon, 0x27, F::Ballistic, when)
                                       : r.shot(laser, 0x26, F::Laser, when);
            };
            auto raw = [&](S side, bool down, Time when) { r.physical(side, down ? 255 : 0, when, bt); };
            auto down = [&](S side, Time when) { raw(side, true, when); r.input(side, true, when); };
            auto up = [&](S side, Time when) { raw(side, false, when); r.input(side, false, when); };
            auto refresh = [&](Time when) { raw(first, true, when); raw(second, true, when); };
            r.setPilot(true);
            down(first,t);
            check(shot(first,t+5ms)==first,"first isolated shot");
            up(first,t+50ms);
            down(second,t+400ms);
            check(shot(second,t+405ms)==second,"other isolated shot");
            up(second,t+450ms);
            // The BT report also occurred before the menu was opened. Known
            // bindings still need one confirmed shot on the first pull.
            down(first,t+660ms);
            refresh(t+685ms);
            check(shot(second,t+688ms)==S::None, "dual HID without first-gun evidence is insufficient");
            up(second,t+700ms);
            check(shot(first,t+710ms)==first, "native first gun establishes this pull");
            refresh(t+755ms);
            bool matched = false;
            const auto recovered = r.shot(second==S::Left ? cannon : laser,
                second==S::Left ? 0x27 : 0x26, second==S::Left ? F::Ballistic : F::Laser, t+760ms, &matched);
            check(recovered==second && matched, "second cue restored without menu or second semantic down");
            r.input(second,false,t+770ms);
            refresh(t+800ms);
            check(shot(second,t+810ms)==S::None, "native up vetoes a still-held physical report");
            up(first,t+845ms); up(second,t+850ms);

            r.setMenu(true,true);
            check(shot(first,t+900ms)==S::None,"blocked during Data Menu");
            r.setMenu(false);
            check(shot(first,t+910ms)==S::None,"menu exit needs fresh authority");

            // RC5 USB sequence: the laser fires about 10 ms after the second
            // pull. The trace has a release, but no corresponding native down.
            const auto a=t+1s;
            down(first,a);
            check(shot(first,a+10ms)==first && shot(first,a+579ms)==first,"first weapon after Data Menu");
            check(shot(second,a+850ms)==S::None,"an early new source cannot latch to an established pull");
            refresh(a+912ms);
            check(shot(second,a+922ms)==second,"matching previous source restores second trigger on dual pull");
            refresh(a+1080ms);
            check(shot(second,a+1089ms)==second && shot(first,a+1089ms)==first,"same-frame callbacks stay independent");
            check(r.shot(7,0x66,F::Missile,a+1120ms)==S::None,"extra unknown source stays silent");
            up(first,a+1140ms);
            raw(second,true,a+1240ms);
            check(shot(second,a+1250ms)==second,"second continues after release of first");
            check(shot(second,a+1500ms)==S::None,"stale physical data cannot sustain recovery");
            up(second,a+1540ms);
            check(shot(second,a+1550ms)==S::None,"release ends recovery");
            down(second,a+1800ms);
            check(shot(second,a+1810ms)==second,"next solo press still works");

            const auto b=t+4s;
            r.setPilot(true);
            down(first,b);
            check(shot(first,b+10ms)==first,"new pilot establishes first side");
            refresh(b+400ms);
            check(shot(second,b+401ms)==S::None,"unknown object with only raw opposite input stays unbound");
            r.input(second,true,b+402ms);
            check(shot(second,b+410ms)==second,"fresh resolved second press can learn during overlap");
            check(shot(second,b+411ms)==S::None,"duplicate rejected");
            up(second,b+460ms);
            check(shot(second,b+500ms)==S::None,"late second shot cannot become first");
            check(shot(first,b+520ms)==first,"held first weapon continues");

            r.setMenu(true,true); r.setMenu(false);
            down(first,b+800ms);
            check(shot(second,b+810ms)==first,"isolated post-menu reassignment overrides a hint");
            up(first,b+860ms);
            r.setPilot(false); r.setPilot(true);
            refresh(b+1s);
            check(shot(first,b+1010ms)==S::None,"raw pair after pilot reset cannot authorize firing");
            r.input(first,true,b+1011ms); r.input(second,true,b+1011ms);
            check(shot(first,b+1020ms)==S::None,"simultaneous unlearned pair is ambiguous");
            r.disconnect();
            down(first,b+1300ms);
            check(shot(first,b+1310ms)==first,"after reconnect only fresh evidence works");
            r.input(S::Other,true,b+1380ms);
            refresh(b+1420ms);
            r.input(second,true,b+1420ms);
            check(shot(second,b+1440ms)==S::None,"third group prevents learning");
            r.setCinematic(true);
            check(shot(first,b+1490ms)==S::None,"cinematic blocks firing");
            r.setCinematic(false);
            check(shot(first,b+1500ms)==S::None,"cinematic end clears pulls");
        }
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
