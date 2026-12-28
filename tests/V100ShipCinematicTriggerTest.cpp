#include <StarfieldDualSense/BluetoothDualSenseReports.h>
#include <StarfieldDualSense/DualSenseReports.h>
#include <StarfieldDualSense/EffectsEngine.h>
#include <StarfieldDualSense/SpeakerInputActivity.h>
#include <StarfieldDualSense/WeaponProfiles.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string_view>

using namespace std::chrono_literals;
using E = sds::GameEventType;
using Seat = sds::ShipTriggerSeatState;
using Mode = sds::TriggerEffectMode;

int main()
{
    unsigned failures = 0;
    auto check = [&](bool ok, std::string_view label) {
        std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
        if (!ok) ++failures;
    };
    sds::EffectsEngine engine;
    sds::SpeakerInputActivity activity;
    sds::ControllerLiveSettings live{};
    auto now = std::chrono::steady_clock::time_point{100s};
    auto send = [&](E type, std::string_view name = {}, float value = 0.0F) {
        sds::GameEvent event{};
        event.type = type;
        event.value = value;
        event.when = now += 1ms;
        std::copy(name.begin(), name.end(), event.text.begin());
        (void)engine.handle(event);
    };
    auto seat = [&](Seat state) {
        send(E::ShipTriggerSeatStateChanged, {}, static_cast<float>(state));
    };
    auto apply = [&] {
        auto effective = live;
        effective.adaptiveTriggers = live.adaptiveTriggers && !activity.triggersSuppressed();
        (void)engine.applyLiveSettings(effective);
        (void)engine.tick(now += 1ms);
    };
    auto pc = [&] { activity.pc(true, true, true); apply(); };
    auto pad = [&] { activity.dualSense(true, true); apply(); };
    auto off = [&] {
        const auto out = engine.state().output;
        return out.leftTrigger == sds::TriggerEffect{} && out.rightTrigger == sds::TriggerEffect{};
    };
    auto cinematic = [&] {
        auto out = engine.state().output;
        const auto usb = sds::buildUsbOutputReport(out);
        engine.applyShipLaserPulse(out, now, {});
        const auto bt = sds::buildBluetoothOutputReport(out, 1);
        return out.leftTrigger == out.rightTrigger && out.rightTrigger.mode == Mode::EffectEx &&
            out.rightTrigger.frequency == 24 && out.rightTrigger.keepEffect &&
            usb[11] == 0x26 && usb[22] == 0x26 && bt[13] == 0x26 && bt[24] == 0x26;
    };

    // RC5 USB log. The HUD closes mid-load. KB/M is active when the
    // landing starts, and the first DualSense sample follows it.
    send(E::ShipPilotEntered);
    seat(Seat::SeatedFlight);
    send(E::MenuOpened, "LoadingMenu");
    send(E::ShipPilotInvalidated);
    pc();
    send(E::MenuClosed, "LoadingMenu");
    send(E::ShipPilotExited);
    send(E::WeaponEquipped, "Maelstrom");
    seat(Seat::SeatedFlight);
    send(E::ShipLaunchLandingHapticsStarted, "landing");
    check(off(), "KB/M before landing keeps both motors off");
    activity.dualSense(true, false);
    apply();
    check(off(), "unfocused input does not restore triggers");
    pad();
    check(cinematic(), "focused controller input restores both landing effects on USB and BT");
    for (auto value : {255, 0}) {
        (void)engine.handleRightTriggerInput(static_cast<std::uint8_t>(value), now += 1ms);
        (void)engine.handleShipLeftTriggerInput(static_cast<std::uint8_t>(value), now += 1ms);
    }
    send(E::WeaponFired, "WeaponFire");
    check(cinematic(), "raw pulls, releases and late fire preserve landing");
    pc();
    check(off(), "switching to KB/M mid-landing mutes both motors");
    send(E::MenuOpened, "DataMenu");
    pad();
    check(off(), "returning to the pad inside a blocking menu stays silent");
    send(E::MenuClosed, "DataMenu");
    check(cinematic(), "closing the menu restores the current landing");
    live.adaptiveTriggers = false;
    apply();
    check(off(), "manual trigger disable still wins");
    live.adaptiveTriggers = true;
    live.triggerStrength = 0.5F;
    apply();
    check(cinematic() && engine.state().output.rightTrigger.beginForce == 110,
        "live re-enable uses current strength");
    seat(Seat::SeatedStationary);
    check(cinematic(), "stationary seat sample does not end the cinematic");
    pc();
    send(E::ShipLaunchLandingHapticsStopped, "landing", 1.0F);
    pad();
    check(off(), "touchdown while muted leaves the seated pilot neutral");

    send(E::ShipPilotEntered);
    seat(Seat::SeatedFlight);
    const auto flight = engine.state().output;
    pc();
    send(E::ShipLaunchLandingHapticsStarted, "takeoff");
    check(off(), "muted takeoff starts silently");
    pad();
    check(cinematic(), "returning to the pad restores ongoing takeoff");
    pc();
    send(E::ShipLaunchLandingHapticsStopped, "takeoff");
    pad();
    check(!off() && engine.state().output.leftTrigger == flight.leftTrigger &&
          engine.state().output.rightTrigger == flight.rightTrigger,
        "a completed takeoff restores normal flight resistance");

    pc();
    send(E::ShipLaunchLandingHapticsStarted, "takeoff");
    send(E::ShipPilotInvalidated);
    pad();
    check(off(), "invalidated pilot cannot resurrect takeoff");
    send(E::MenuClosed, "LoadingMenu");
    const auto custom = sds::configureCustomWeaponProfiles(true,
        "[[CustomWeapons]]\nEditorID = \"MOD_TestRifle\"\nControllerFeedbackProfile = \"Maelstrom\"\n");
    send(E::WeaponEquipped, "MOD_TestRifle");
    live.customWeaponAdaptiveTriggersEnabled = false;
    pc();
    send(E::ShipLaunchLandingHapticsStarted, "landing");
    pad();
    check(custom.loaded == 1 && cinematic(), "muted custom weapon cannot suppress landing effects");
    send(E::MenuOpened, "MainMenu");
    pc();
    send(E::MenuClosed, "MainMenu");
    pad();
    check(off(), "returning from the main menu cannot revive the old cinematic");
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
