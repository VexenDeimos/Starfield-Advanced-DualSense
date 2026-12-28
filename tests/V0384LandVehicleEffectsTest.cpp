#include <StarfieldDualSense/EffectsEngine.h>
#include <StarfieldDualSense/L2TriggerEffects.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <string_view>

namespace
{
    using namespace std::chrono_literals;
    using Clock = std::chrono::steady_clock;

    int failures = 0;

    void expect(bool condition, std::string_view name)
    {
        if (condition) {
            std::cout << "PASS " << name << '\n';
        } else {
            std::cerr << "FAIL " << name << '\n';
            ++failures;
        }
    }

    sds::GameEvent event(sds::GameEventType type, Clock::time_point when)
    {
        sds::GameEvent out{};
        out.type = type;
        out.when = when;
        if (type == sds::GameEventType::ShipPilotEntered || type == sds::GameEventType::ShipPilotResumed) out.value = 1.0F;
        return out;
    }

    sds::GameEvent menuEvent(sds::GameEventType type, std::string_view menu, Clock::time_point when)
    {
        auto out = event(type, when);
        const auto n = (std::min)(menu.size(), out.text.size() - 1);
        std::memcpy(out.text.data(), menu.data(), n);
        out.text[n] = '\0';
        return out;
    }

    bool off(const sds::TriggerEffect& effect)
    {
        return effect.mode == sds::TriggerEffectMode::Off;
    }

    bool rev8Wall(const sds::TriggerEffect& effect)
    {
        return effect.mode == sds::TriggerEffectMode::ContinuousResistance &&
               effect.startPosition == 88 && effect.force == 150;
    }

    bool rev8Gun(const sds::TriggerEffect& effect)
    {
        return effect.mode == sds::TriggerEffectMode::EffectEx &&
               effect.startPosition == 68 && !effect.keepEffect &&
               effect.beginForce == 180 && effect.middleForce == 228 &&
               effect.endForce == 166 && effect.frequency == 46;
    }

    bool rev8Aim(const sds::TriggerEffect& effect)
    {
        return effect.mode == sds::TriggerEffectMode::WeaponBreak &&
               effect.startPosition == 2 && effect.endPosition == 5 &&
               effect.force == 4;
    }
}

int main()
{
    const auto t0 = Clock::now();
    sds::EffectsEngine engine;

    auto state = engine.handle(event(sds::GameEventType::LandVehicleAuthorityAcquired, t0));
    expect(off(state.output.rightTrigger) && off(state.output.leftTrigger),
        "Tier-A acquire without vehicle context cannot claim triggers");

    state = engine.handle(event(sds::GameEventType::LandVehicleContextEntered, t0 + 1ms));
    expect(off(state.output.rightTrigger) && off(state.output.leftTrigger),
        "suppression-only vehicle context does not create REV-8 trigger output");

    state = engine.handleRightTriggerInput(255, t0 + 2ms);
    expect(off(state.output.rightTrigger),
        "raw R2 cannot fabricate REV-8 gun authority before Tier-A acquire");

    state = engine.handle(event(sds::GameEventType::LandVehicleAuthorityAcquired, t0 + 3ms));
    expect(rev8Wall(state.output.rightTrigger),
        "trusted REV-8 authority establishes mounted-gun R2 baseline wall");
    expect(rev8Aim(state.output.leftTrigger),
        "trusted vehicle authority pre-arms Test E before VehicleAim starts");
    expect(!state.transientTriggerActive,
        "REV-8 baseline wall is persistent rather than transient");

    state = engine.handleRightTriggerInput(255, t0 + 4ms);
    expect(rev8Wall(state.output.rightTrigger),
        "raw R2 cannot alter or authorize REV-8 gun presentation");

    state = engine.handle(event(sds::GameEventType::LandVehicleAimStarted, t0 + 5ms));
    expect(rev8Aim(state.output.leftTrigger),
        "VehicleAim start preserves the pre-armed Test E");
    expect(rev8Wall(state.output.rightTrigger),
        "L2 slow-time coexists with mounted-gun R2 baseline wall");

    state = engine.handle(event(sds::GameEventType::LandVehicleGunFired, t0 + 10ms));
    expect(rev8Gun(state.output.rightTrigger),
        "trusted REV-8 gun semantic produces exact finite R2 recoil snap");
    expect(rev8Aim(state.output.leftTrigger),
        "gun recoil preserves active L2 slow-time detent");
    expect(state.transientTriggerActive && state.transientUntil == t0 + 80ms,
        "REV-8 gun recoil lifetime is exactly 70 ms");

    state = engine.tick(t0 + 79ms);
    expect(rev8Gun(state.output.rightTrigger),
        "REV-8 gun recoil remains active before authored deadline");
    state = engine.tick(t0 + 81ms);
    expect(rev8Wall(state.output.rightTrigger),
        "REV-8 gun recoil expiry restores mounted-gun baseline wall");
    expect(rev8Aim(state.output.leftTrigger),
        "REV-8 gun recoil expiry preserves active L2 slow-time detent");
    expect(!state.transientTriggerActive,
        "REV-8 gun recoil retires after authored deadline");

    state = engine.handle(event(sds::GameEventType::LandVehicleAimStopped, t0 + 90ms));
    expect(rev8Aim(state.output.leftTrigger) && rev8Wall(state.output.rightTrigger),
        "VehicleAim stop retains Test E and the unchanged R2 wall");

    state = engine.handle(event(sds::GameEventType::LandVehicleGunFired, t0 + 100ms));
    expect(rev8Gun(state.output.rightTrigger),
        "fresh trusted gun semantic can retrigger finite R2 recoil");
    state = engine.handle(menuEvent(sds::GameEventType::MenuOpened, "DataMenu", t0 + 101ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger) && !state.transientTriggerActive,
        "DataMenu hard-mutes REV-8 triggers and retires gun recoil");

    state = engine.handle(event(sds::GameEventType::LandVehicleAimStarted, t0 + 102ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger),
        "blocked DataMenu ignores fresh REV-8 aim presentation");
    state = engine.handle(event(sds::GameEventType::LandVehicleGunFired, t0 + 103ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger),
        "blocked DataMenu ignores trusted gun recoil presentation");

    state = engine.handle(menuEvent(sds::GameEventType::MenuClosed, "DataMenu", t0 + 104ms));
    expect(rev8Wall(state.output.rightTrigger) && rev8Aim(state.output.leftTrigger),
        "DataMenu close restores persistent Test E and R2 baseline, not stale recoil");
    expect(!state.transientTriggerActive,
        "DataMenu close cannot resurrect stale REV-8 recoil transient");

    state = engine.handle(event(sds::GameEventType::LandVehicleAimStarted, t0 + 105ms));
    expect(rev8Aim(state.output.leftTrigger),
        "VehicleAim after menu close leaves Test E unchanged");
    state = engine.handle(menuEvent(sds::GameEventType::MenuOpened, "PauseMenu", t0 + 106ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger),
        "PauseMenu hard-mutes both REV-8 triggers");
    state = engine.handle(menuEvent(sds::GameEventType::MenuClosed, "PauseMenu", t0 + 107ms));
    expect(rev8Wall(state.output.rightTrigger) && rev8Aim(state.output.leftTrigger),
        "PauseMenu close restores Test E and baseline R2");

    state = engine.handle(event(sds::GameEventType::LandVehicleAimStarted, t0 + 108ms));
    expect(rev8Aim(state.output.leftTrigger),
        "fresh aim can reacquire before loading boundary");
    state = engine.handle(menuEvent(sds::GameEventType::MenuOpened, "LoadingMenu", t0 + 109ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger),
        "LoadingMenu hard-clears all REV-8 trigger ownership");
    state = engine.handle(menuEvent(sds::GameEventType::MenuClosed, "LoadingMenu", t0 + 110ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger),
        "LoadingMenu close cannot restore stale REV-8 production authority");

    state = engine.handle(event(sds::GameEventType::LandVehicleAuthorityAcquired, t0 + 111ms));
    expect(rev8Wall(state.output.rightTrigger) && rev8Aim(state.output.leftTrigger),
        "fresh post-load authority restores Test E and baseline R2");

    state = engine.handle(event(sds::GameEventType::LandVehicleAuthorityReleased, t0 + 112ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger),
        "Tier-A authority release hard-clears REV-8 triggers");
    state = engine.handle(event(sds::GameEventType::LandVehicleGunFired, t0 + 113ms));
    expect(off(state.output.rightTrigger),
        "stale post-release gun semantic cannot reacquire R2 recoil");

    state = engine.handle(event(sds::GameEventType::LandVehicleAuthorityAcquired, t0 + 114ms));
    expect(rev8Wall(state.output.rightTrigger),
        "fresh same-context Tier-A acquire can reacquire REV-8 baseline");
    state = engine.handle(event(sds::GameEventType::ShipPilotEntered, t0 + 115ms));
    expect(state.output.leftTrigger == state.output.rightTrigger &&
       state.output.leftTrigger.mode == sds::TriggerEffectMode::ContinuousResistance &&
       state.output.leftTrigger.startPosition == 72 &&
       state.output.leftTrigger.force == 184,
    "ship takeover replaces REV-8 effects with both cockpit baseline walls");

    state = engine.handle(event(sds::GameEventType::ShipPilotExited, t0 + 116ms));
    state = engine.handle(event(sds::GameEventType::LandVehicleContextEntered, t0 + 117ms));
    state = engine.handle(event(sds::GameEventType::LandVehicleAuthorityAcquired, t0 + 118ms));
    expect(rev8Wall(state.output.rightTrigger),
        "new vehicle session can reacquire REV-8 R2 baseline");
    state = engine.handle(event(sds::GameEventType::LandVehicleContextExited, t0 + 119ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger),
        "vehicle context exit hard-clears REV-8 triggers");

    state = engine.handle(event(sds::GameEventType::LandVehicleContextEntered, t0 + 120ms));
    state = engine.handle(event(sds::GameEventType::LandVehicleAuthorityAcquired, t0 + 121ms));
    state = engine.handle(event(sds::GameEventType::LandVehicleAimStarted, t0 + 122ms));
    state = engine.handle(event(sds::GameEventType::Shutdown, t0 + 123ms));
    expect(off(state.output.leftTrigger) && off(state.output.rightTrigger) && !state.transientTriggerActive,
        "shutdown leaves all REV-8 trigger state neutral");

    // Separate scenario: L2-only menu and pause gating, with no R2 change.
    sds::EffectsEngine extra;
    using E = sds::GameEventType;
    (void)extra.handle(event(E::LandVehicleContextEntered, t0));
    (void)extra.handle(event(E::LandVehicleAuthorityAcquired, t0));
    const auto r2Before = extra.state().output.rightTrigger;
    expect(rev8Aim(extra.state().output.leftTrigger), "vehicle first pull pre-armed");
    expect(off(extra.handle(menuEvent(E::MenuOpened, "InventoryMenu", t0)).output.leftTrigger),
        "inventory mutes vehicle L2");
    expect(extra.state().output.rightTrigger == r2Before, "L2-only inventory gate leaves R2 unchanged");
    (void)extra.handle(event(E::GamePaused, t0));
    expect(off(extra.handle(menuEvent(E::MenuClosed, "InventoryMenu", t0)).output.leftTrigger),
        "pause keeps L2 neutral after menu closes");
    expect(rev8Aim(extra.handle(event(E::GameUnpaused, t0)).output.leftTrigger),
        "unpause pre-arms vehicle L2 again");
    expect(extra.state().output.rightTrigger == r2Before, "L2-only pause leaves R2 unchanged");
    auto settings = sds::ControllerLiveSettings{};
    settings.triggerStrength = 0.5F;
    (void)extra.applyLiveSettings(settings);
    expect(extra.state().output.leftTrigger == sds::makeL2TriggerEffect(sds::L2TriggerProfile::Medium, 0.5F),
        "vehicle L2 respects live trigger strength");
    settings.adaptiveTriggers = false;
    (void)extra.applyLiveSettings(settings);
    expect(off(extra.tick(t0).output.leftTrigger), "disabled adaptive triggers stay neutral");
    settings.adaptiveTriggers = true;
    settings.triggerStrength = 1.0F;
    (void)extra.applyLiveSettings(settings);
    expect(rev8Aim(extra.state().output.leftTrigger), "reenable pre-arms without an aim event");
    expect(off(extra.handle(event(E::LandVehicleAuthorityReleased, t0)).output.leftTrigger),
        "authority release clears pre-armed L2");
    expect(off(extra.handle(event(E::LandVehicleAimStarted, t0)).output.leftTrigger),
        "stale aim cannot re-arm vehicle L2");

    return failures == 0 ? 0 : 1;
}
