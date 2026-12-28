#include <StarfieldDualSense/BluetoothDualSenseReports.h>
#include <StarfieldDualSense/DualSenseReports.h>
#include <StarfieldDualSense/EffectsEngine.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string_view>

using namespace std::chrono_literals;
using E = sds::GameEventType;
using Mode = sds::TriggerEffectMode;
using Time = std::chrono::steady_clock::time_point;

int main()
{
    unsigned failures = 0;
    auto check = [&](bool ok, std::string_view label) {
        std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
        if (!ok) ++failures;
    };
    sds::EffectsEngine engine;
    const auto t = Time{100s};
    auto send = [&](E type, Time when, float value = 0.0F, std::string_view name = {}) {
        sds::GameEvent event{};
        event.type = type;
        event.value = value;
        event.when = when;
        std::copy(name.begin(), name.end(), event.text.begin());
        return engine.handle(event).output;
    };
    auto projected = [&](Time when, Time connected = {}) {
        auto output = engine.state().output;
        engine.applyShipLaserPulse(output, when, connected);
        return output;
    };
    const auto flight = send(E::ShipPilotEntered, t, 1.0F);
    (void)engine.handleRightTriggerInput(255, t);
    check(projected(t).rightTrigger == flight.rightTrigger, "a raw pull alone cannot produce a pulse");
    const auto wall = send(E::ShipLaserWeaponFired, t);
    auto shot = projected(t);
    check(shot.rightTrigger.mode == Mode::EffectEx && shot.leftTrigger == flight.leftTrigger,
        "laser shot pulses only R2");
    check(engine.state().output.rightTrigger == wall.rightTrigger &&
          sds::buildUsbOutputReport(wall)[11] == 0x01, "base output keeps steady resistance");
    auto usb = sds::buildUsbOutputReport(shot);
    check(usb[11] == 0x26 && usb[20] == 30 && usb[22] == 0x01 &&
          sds::buildUsbOutputReport(projected(t + 55ms))[11] == 0x01,
          "USB sends the short laser effect then restores the wall");
    auto both = sds::buildBluetoothOutputReport(shot, 2);
    check(std::equal(usb.begin() + 11, usb.begin() + 33, both.begin() + 13),
        "laser and idle trigger blocks match across transports");
    auto report = sds::buildBluetoothOutputReport(shot, 1);
    sds::applyBluetoothCompatibleVibration(report, 142, 203);
    check(report[13] == 0x26 && report[22] == 30 && report[24] == 0x01,
        "BT packet carries the right pulse and left wall alongside rumble");
    check(projected(t - 1ms).rightTrigger == wall.rightTrigger &&
          projected(t + 10ms, t + 1ms).rightTrigger == wall.rightTrigger,
        "a future event or earlier connection cannot generate a pulse");
    check(projected(t + 54ms).rightTrigger == shot.rightTrigger &&
          projected(t + 55ms).rightTrigger == wall.rightTrigger, "pulse returns to the laser wall at 55 ms");
    auto muted = wall;
    muted.rightTrigger = {};
    engine.applyShipLaserPulse(muted, t + 5ms, {});
    check(muted.rightTrigger == sds::TriggerEffect{}, "never replace a muted output");
    (void)engine.tick(t + 164ms);
    check(projected(t + 164ms).rightTrigger == wall.rightTrigger, "hold without a shot does not repeat");
    send(E::ShipLaserWeaponFired, t + 165ms);
    const auto ballistic = send(E::ShipL2WeaponFired, t + 166ms, 1.0F);
    check(projected(t + 166ms).rightTrigger == shot.rightTrigger &&
          projected(t + 166ms).leftTrigger == ballistic.leftTrigger && ballistic.leftTrigger.frequency == 46,
        "next shot pulses R2 while ballistic L2 remains independent");
    (void)engine.handleRightTriggerInput(0, t + 170ms);
    check(projected(t + 170ms).rightTrigger == flight.rightTrigger &&
          projected(t + 170ms).leftTrigger == ballistic.leftTrigger, "R2 release cancels only the laser");
    (void)engine.tick(t + 220ms);
    (void)engine.handleShipLeftTriggerInput(255, t + 221ms);
    send(E::ShipL2WeaponFired, t + 222ms, 2.0F);
    check(sds::buildBluetoothOutputReport(projected(t + 222ms), 2)[24] == 0x26 &&
          projected(t + 222ms).rightTrigger == flight.rightTrigger, "swapped lasers pulse L2 only");
    (void)engine.handleShipLeftTriggerInput(0, t + 223ms);
    check(projected(t + 223ms).leftTrigger == flight.leftTrigger, "L2 release drops its laser pulse");
    send(E::ShipLaserWeaponFired, t + 300ms);
    (void)engine.tick(t + 549ms);
    check(projected(t + 549ms).rightTrigger == wall.rightTrigger, "hold wall through original lease");
    (void)engine.tick(t + 550ms);
    check(projected(t + 550ms).rightTrigger == flight.rightTrigger, "unchanged 250 ms safety timeout");
    auto settings = sds::ControllerLiveSettings{};
    settings.triggerStrength = 0.5F;
    (void)engine.applyLiveSettings(settings);
    send(E::ShipLaserWeaponFired, t + 600ms);
    check(projected(t + 600ms).rightTrigger.middleForce == 99, "live strength scales the pulse");
    settings.adaptiveTriggers = false;
    (void)engine.applyLiveSettings(settings);
    check(projected(t + 601ms).rightTrigger == sds::TriggerEffect{}, "triggers off cancels a pulse");
    settings.adaptiveTriggers = true;
    settings.triggerStrength = 1.0F;
    (void)engine.applyLiveSettings(settings);
    check(projected(t + 602ms).rightTrigger == flight.rightTrigger, "reenabling cannot revive the shot");
    send(E::ShipLaserWeaponFired, t + 610ms);
    send(E::MenuOpened, t + 611ms, 0.0F, "DataMenu");
    check(projected(t + 612ms).rightTrigger == sds::TriggerEffect{}, "menu blocks the laser");
    send(E::MenuClosed, t + 613ms, 0.0F, "DataMenu");
    check(projected(t + 614ms).rightTrigger == flight.rightTrigger, "no menu exit replay");
    for (const auto phase : {"landing", "takeoff"}) {
        const auto start = t + (std::string_view(phase) == "landing" ? 1s : 2s);
        send(E::ShipPilotEntered, start, 1.0F);
        send(E::ShipLaserWeaponFired, start);
        const auto cinematic = send(E::ShipLaunchLandingHapticsStarted, start + 1ms, 0.0F, phase);
        (void)engine.handleShipLeftTriggerInput(255, start + 2ms);
        (void)engine.handleRightTriggerInput(255, start + 2ms);
        send(E::ShipL2WeaponFired, start + 3ms, 2.0F);
        send(E::ShipLaserWeaponFired, start + 3ms);
        (void)engine.handleShipLeftTriggerInput(0, start + 4ms);
        (void)engine.handleRightTriggerInput(0, start + 4ms);
        const auto during = projected(start + 5ms);
        check(cinematic.leftTrigger.mode == Mode::EffectEx && cinematic.rightTrigger == cinematic.leftTrigger &&
              during.leftTrigger == cinematic.leftTrigger && during.rightTrigger == cinematic.rightTrigger, phase);
        const bool landed = std::string_view(phase) == "landing";
        send(E::ShipLaunchLandingHapticsStopped, start + 10ms, landed ? 1.0F : 0.0F);
        const auto after = projected(start + 11ms);
        const auto expected = landed ? sds::OutputState{} : flight;
        check(after.leftTrigger == expected.leftTrigger && after.rightTrigger == expected.rightTrigger,
            "no stale firing effects at the end of the cinematic");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
