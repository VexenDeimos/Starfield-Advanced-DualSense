#include <StarfieldDualSense/HapticsManager.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string_view>
#include <vector>

using namespace std::chrono_literals;

namespace
{
    using Event = sds::GameEventType;
    using State = sds::HapticContinuousState;
    using Kind = sds::HapticContinuousKind;
    using Pulse = sds::HapticEffectKind;

    int failures = 0;

    void check(bool ok, std::string_view description)
    {
        std::cout << (ok ? "PASS " : "FAIL ") << description << '\n';
        if (!ok) {
            ++failures;
        }
    }

    class Backend final : public sds::IHapticsBackend
    {
    public:
        void start() override { running = true; }
        void stop() noexcept override { running = false; }
        bool active() const noexcept override { return running; }

        bool setContinuous(State next) noexcept override
        {
            state = next;
            ++writes;
            return running;
        }

        bool enqueue(sds::HapticCommand command) noexcept override
        {
            pulses.push_back(command.kind);
            return running;
        }

        bool running{};
        State state{};
        unsigned writes{};
        std::vector<Pulse> pulses;
    };
}

int main()
{
    auto config = sds::Config::defaults();
    config.advancedHaptics = true;
    config.hapticStrength = 1.0F;
    config.shipEngineHapticsMode = sds::ShipEngineHapticsMode::Continuous;
    Backend* backend = nullptr;
    // Inject a transition after the propulsion sample is composed but before
    // it reaches the backend, without sleeps or nondeterministic scheduling.
    enum class Interrupt { None, Start, Stop };
    auto interrupt = Interrupt::None;
    sds::HapticsManager manager(config, [&] {
        auto device = std::make_unique<Backend>();
        backend = device.get();
        return device;
    }, [&](std::string_view message) {
        if (interrupt != Interrupt::None &&
            (message.starts_with("Ship propulsion haptics:") ||
             message.starts_with("Ship ballistic haptics: stage=confirmed-fire"))) {
            const bool start = interrupt == Interrupt::Start;
            interrupt = Interrupt::None;
            (void)manager.setShipLaunchLandingRumble(start, start ? "takeoff" : "takeoff-end");
        }
    });
    manager.start();
    if (!manager.active()) {
        return EXIT_FAILURE;
    }

    auto now = std::chrono::steady_clock::time_point{} + 1s;
    auto send = [&](Event type, std::string_view text = {}) {
        sds::GameEvent event{};
        event.type = type;
        event.when = now += 1ms;
        std::copy(text.begin(), text.end(), event.text.begin());
        return manager.handle(event);
    };
    auto pull = [&](std::uint8_t r2) {
        return manager.handleRightTriggerInput(r2, now += 1ms);
    };
    constexpr State cinematic{ Kind::ShipBoost, 1.0F, 1.0F, 0.0F };

    // In the real landing sequence the pilot HUD has already closed and the
    // on-foot weapon has been refreshed by the time the cinematic starts.
    send(Event::ShipPilotEntered);
    send(Event::MenuOpened, "LoadingMenu");
    send(Event::ShipPilotInvalidated);
    send(Event::MenuClosed, "LoadingMenu");
    send(Event::ShipPilotExited, "LoadingMenu");
    send(Event::WeaponEquipped, "Maelstrom");
    check(manager.setShipLaunchLandingRumble(true, "landing") && backend->state == cinematic,
        "landing starts after HUD exit and equipment refresh");
    const auto writes = backend->writes;
    check(pull(24) && pull(255) && backend->state == cinematic, "R2 pull preserves landing");
    check(pull(12) && pull(0) && backend->state == cinematic && backend->writes == writes,
        "R2 release never writes a neutral frame or restarts the effect");
    send(Event::WeaponEquipped, "Eon");
    send(Event::WeaponFired, "WeaponFire");
    send(Event::MenuClosed, "FaderMenu");
    check(manager.startBoostpackThrust() && manager.tick(now + 1s) &&
          backend->state == cinematic && backend->pulses.empty(),
        "late equip, fire, fade and boostpack callbacks cannot interrupt landing");

    send(Event::MenuOpened, "DataMenu");
    check(pull(255) && backend->state == State{}, "a blocking menu still mutes landing");
    send(Event::MenuClosed, "DataMenu");
    check(backend->state == cinematic, "closing the menu restores the active transition");
    auto live = sds::gameplayHapticsLiveSettings(config);
    live.advancedHaptics = false;
    manager.applyLiveSettings(live);
    check(pull(0) && backend->state == State{}, "live mute remains authoritative");
    live.advancedHaptics = true;
    manager.applyLiveSettings(live);
    check(backend->state == cinematic, "live unmute resumes the active transition");
    check(manager.setShipLaunchLandingRumble(false, "landing-sequence-end") &&
          backend->state == State{}, "landing ends at neutral");
    send(Event::ShipTouchdown);
    check(backend->state == State{} && backend->pulses.size() == 1 &&
          backend->pulses.back() == Pulse::ShipTouchdownThump,
        "exactly one touchdown pulse survives");
    send(Event::WeaponFired, "WeaponFire");
    check(backend->pulses.size() == 2 && backend->pulses.back() == Pulse::EonSnap,
        "the refreshed weapon is available after landing");

    send(Event::ShipPilotEntered);
    sds::ShipPropulsionState flight{};
    flight.throttleTargetReadable = true;
    flight.throttleTarget = 0.6F;
    send(Event::ShipLaserWeaponFired);
    const auto count = backend->pulses.size();
    interrupt = Interrupt::Start;
    check(manager.handleShipPropulsionState(flight) && backend->state == cinematic,
        "late propulsion sample cannot overwrite takeoff");
    for (const auto type : { Event::ShipBallisticWeaponFired, Event::ShipLaserWeaponFired,
             Event::ShipParticleWeaponFired, Event::ShipMissileWeaponFired,
             Event::ShipEMWeaponFired, Event::ShipL2WeaponFired }) {
        send(type);
    }
    check(pull(255) && pull(0) && manager.tick(now + 1s) &&
          backend->pulses.size() == count && backend->state == cinematic,
        "both trigger lanes and stale weapon events leave takeoff alone");
    interrupt = Interrupt::Stop;
    check(manager.handleShipPropulsionState(flight) && backend->state.kind == Kind::ShipPropulsion &&
          backend->state.shipLaserGain == 0.0F,
        "late cinematic sample cannot restore rumble or a stale laser after takeoff");
    send(Event::ShipLaserWeaponFired);
    check(backend->pulses.size() == count + 1 && backend->pulses.back() == Pulse::ShipLaserPulseCrest,
        "live ship weapons work again after takeoff");

    interrupt = Interrupt::Start;
    check(send(Event::ShipBallisticWeaponFired) && backend->state == cinematic &&
          backend->pulses.size() == count + 1,
        "a cannon cue composed before takeoff cannot pulse after takeoff starts");
    send(Event::ShipPilotExited);
    check(backend->state == cinematic, "pilot exit alone does not end an active cinematic");
    (void)manager.setShipLaunchLandingRumble(false, "takeoff-pilot-lost");
    (void)manager.setShipLaunchLandingRumble(true, "landing");
    send(Event::ShipTouchdown);
    check(backend->state == State{} && backend->pulses.back() == Pulse::ShipTouchdownThump,
        "touchdown can end a transition directly");
    (void)manager.setShipLaunchLandingRumble(true, "landing");
    (void)manager.setShipLaunchLandingRumble(false, "landing-cancelled");
    check(backend->state == State{}, "cancellation releases landing rumble");
    (void)manager.setShipLaunchLandingRumble(true, "landing");
    send(Event::Shutdown);
    live.hapticStrength = 0.5F;
    manager.applyLiveSettings(live);
    check(backend->state == State{}, "shutdown cannot resurrect the transition on a settings change");

    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
