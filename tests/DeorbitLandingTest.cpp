#include <StarfieldDualSense/ShipLaunchLandingReconProbe.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>

using namespace std::chrono_literals;

namespace
{
    using Probe = sds::ShipLaunchLandingReconProbe;
    using Time = std::chrono::microseconds;
    using Transition = sds::ShipLaunchLandingTransition;
    const auto fade = std::chrono::steady_clock::time_point{} + 60s;
    unsigned checks{};
    void check(bool ok, const char* name)
    {
        ++checks;
        if (!ok) {
            std::fprintf(stderr, "FAIL  %s\n", name);
            std::exit(EXIT_FAILURE);
        }
    }

    // Offsets from FaderMenu opening in three Deorbit 1.2.0.0 landings
    // and the separate standard approach. Touchdown is a simulated ship-state change.
    struct Trace
    {
        Time mapClose, cruise, enter, load, hudClose, loadClose, fadeClose, touchdown;
    };
    constexpr Trace trips[] = {
        { -8936901us, -1406398us, -1406335us, 18147us, 10717341us, 13430947us, 14759206us, 45548ms },
        { -6012476us, -1398386us, -1398332us, 20984us, 12001332us, 14706624us, 16028027us, 44676ms },
        { -6197013us, -1405793us, -1405733us, 11686us, 10010269us, 12978370us, 13767179us, 42611ms },
    };
    constexpr Trace regular{ -134us, 0us, 0us, 8981us, 2210162us, 4777475us, 5439237us, 18053857us };

    enum class Cue { Pair, Neither, One, Reverse, Failed, WrongObject, StopSite, Delayed, Expired };

    void approach(Probe& p, const Trace& t, Cue cue, bool ready, bool deorbit)
    {
        p.setPilotActive(true);
        p.observeMenu("SpaceshipHudMenu", true, fade - 12s);
        (void)p.observeShipState({}, fade - 11s);
        p.observeMenu("GalaxyStarMapMenu", true, fade - 10s);
        p.observeMenu("GalaxyStarMapMenu", false, fade + t.mapClose);
        if (cue != Cue::Neither) {
            const auto shift = cue == Cue::Expired ? -1s : 0s;
            p.observeWwise({ 1, cue == Cue::Reverse ? 0xAE4F2BD8u : 0x0FDE5DFCu,
                3, 0xF1C21D, 126, fade + t.cruise + shift });
            if (cue != Cue::One) {
                p.observeWwise({ 2, cue == Cue::Reverse ? 0x0FDE5DFCu : 0xAE4F2BD8u,
                    cue == Cue::WrongObject ? 4u : 3u, cue == Cue::StopSite ? 0xF1C4ABu : 0xF1C21Du,
                    cue == Cue::Failed ? 0u : 127u, fade + t.enter + shift + (cue == Cue::Delayed ? 150ms : 0ms) });
            }
        }
        check(!p.landingFeedback().active() && !p.confirmDeorbitLanding(ready), "no start from map or cruise");
        p.observeMenu("FaderMenu", true, fade);
        p.observeMenu("LoadingMenu", true, fade + t.load);
        check(!p.confirmDeorbitLanding(ready) && !p.landingFeedback().active(), "wait for pilot reset");
        p.setPilotActive(false);
        check(p.confirmDeorbitLanding(ready) == deorbit, "expected landing type");
        check(!p.confirmDeorbitLanding(ready), "cannot arm twice");
        check(p.landingFeedback().active() == deorbit && !p.requiresPrecisionTouchdownPolling(),
            "early rumble only on confirmed Deorbit, normal polling while loading");
    }

    void finishLoad(Probe& p, const Trace& t, bool deorbit)
    {
        (void)p.observeShipState({}, fade + t.load + 10ms);
        p.observeMenu("SpaceshipHudMenu", false, fade + t.hudClose);
        p.observeMenu("LoadingMenu", false, fade + t.loadClose);
        p.setPilotActive(false);
        check(p.landingFeedback().active() == deorbit && !p.requiresPrecisionTouchdownPolling(),
            "keep early feedback across pilot exit");
        p.observeMenu("FaderMenu", false, fade + t.fadeClose);
        const auto feedback = p.landingFeedback();
        check(feedback.active() && feedback.precisionPoll && feedback.deorbit == deorbit,
            "precision polling starts at fade close, no gap or second start");
    }

    void land(Probe& p, const Trace& t, bool menuFirst = false)
    {
        if (menuFirst) {
            p.observeMenu("TakeoffMenu", true, fade + t.touchdown - 16ms);
        }
        check(!p.takeReadyReport(fade + t.touchdown - 1ms) && p.landingFeedback().active(),
            "feedback until actual ship boundary");
        const auto edge = p.observeShipState({ .landed = true }, fade + t.touchdown);
        check(edge && edge->type == Transition::Touchdown && !p.landingFeedback().active(),
            "touchdown ends feedback");
        check(!p.observeShipState({ .landed = true }, fade + t.touchdown + 1ms), "no second touchdown");
        const auto report = p.takeReadyReport(fade + t.touchdown + 2001ms);
        check(report && report->touchdownObservedDeltaMicros == t.touchdown.count() &&
            !p.requiresWwiseCapture(), "completed landing releases tracking");
    }
}

int main()
{
    for (const auto& t : trips) {
        Probe p;
        approach(p, t, Cue::Pair, true, true);
        finishLoad(p, t, true);
        (void)p.observeShipState({}, fade + t.fadeClose + 1ms);
        p.observeWwise({ 3, 42, 3, 0xF1C21D, 200, fade + 30001ms });
        check(p.requiresPrecisionTouchdownPolling(), "long descent survives old timeout");
        land(p, t, true);
    }
    for (const bool ready : { false, true }) {
        Probe p;
        approach(p, regular, Cue::Neither, ready, false);
        finishLoad(p, regular, false);
        land(p, regular);
    }
    const auto& t = trips[0];
    {
        Probe p;
        approach(p, t, Cue::Pair, true, true);
        finishLoad(p, t, true);
        land(p, t);
        // Reuse the same probe in a later session without relying on a fresh DLL.
        const auto next = fade + 90s;
        p.setPilotActive(true);
        p.observeMenu("SpaceshipHudMenu", true, next - 6s);
        (void)p.observeShipState({}, next - 5s);
        p.observeMenu("GalaxyStarMapMenu", true, next - 4s);
        p.observeMenu("GalaxyStarMapMenu", false, next - 2s);
        p.observeMenu("FaderMenu", true, next);
        p.observeMenu("LoadingMenu", true, next + 15ms);
        p.setPilotActive(false);
        check(!p.confirmDeorbitLanding(true) && !p.landingFeedback().active(),
            "a regular trip cannot inherit a previous Deorbit landing");
    }
    for (const auto cue : { Cue::Pair, Cue::Neither, Cue::One, Cue::Reverse, Cue::Failed,
        Cue::WrongObject, Cue::StopSite, Cue::Delayed, Cue::Expired }) {
        Probe p;
        approach(p, t, cue, cue != Cue::Pair, false); // Even identical cues without Deorbit stay normal.
        finishLoad(p, t, false);
        (void)p.observeShipState({}, fade + 16s);
        (void)p.takeReadyReport(fade + 30001ms);
        check(!p.landingFeedback().active() && !p.requiresWwiseCapture(), "standard 30 s limit unchanged");
    }
    {
        Probe p;
        auto late = t;
        late.load = 800ms;
        approach(p, late, Cue::Pair, true, false);
    }
    for (const auto menu : { "MainMenu", "GalaxyStarMapMenu", "LoadingMenu" }) {
        Probe p;
        approach(p, t, Cue::Pair, true, true);
        finishLoad(p, t, true);
        p.observeMenu(menu, true, fade + 16s);
        check(!p.landingFeedback().active(), "interrupted descent stops");
    }
    {
        Probe p;
        approach(p, t, Cue::Pair, true, true);
        finishLoad(p, t, true);
        p.observeMenu("TakeoffMenu", true, fade + 43s);
        check(p.landingFeedback().active(), "seated menu alone cannot generate a touchdown");
        (void)p.takeReadyReport(fade + 44001ms);
        check(!p.landingFeedback().active(), "lost landing sample at the seated menu releases feedback");
    }
    {
        Probe p;
        approach(p, t, Cue::Pair, true, true);
        finishLoad(p, t, true);
        check(!p.observeShipState({ .landed = true, .docked = true }, fade + 16s) &&
            !p.landingFeedback().active(), "docking cancels without a thump");
    }
    {
        Probe p;
        approach(p, t, Cue::Pair, true, true);
        p.observeMenu("LoadingMenu", false, fade + 2s);
        p.observeMenu("FaderMenu", false, fade + 3s);
        check(!p.landingFeedback().active(), "ordinary flight resume releases early feedback");
    }
    {
        Probe p;
        approach(p, t, Cue::Pair, true, true);
        finishLoad(p, t, true);
        (void)p.observeShipState({}, fade + 16s);
        (void)p.takeReadyReport(fade + 90001ms);
        check(!p.landingFeedback().active() && !p.requiresWwiseCapture(), "lost touchdown has a hard limit");
    }
    std::printf("PASS  Deorbit landing timing and standard fallback (%u checks)\n", checks);
}
