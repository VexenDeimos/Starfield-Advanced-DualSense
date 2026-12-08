#include <StarfieldDualSense/LandVehicleActionGate.h>

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
int failures = 0;
void expect(bool condition, std::string_view name)
{
    if (condition) std::cout << "PASS " << name << '\n';
    else { std::cerr << "FAIL " << name << '\n'; ++failures; }
}
}

int main()
{
    using namespace std::chrono_literals;
    using sds::LandVehicleAction;
    using sds::LandVehicleActionGate;

    const auto t0 = std::chrono::steady_clock::time_point{} + 10s;
    LandVehicleActionGate gate;

    expect(gate.observeFireSemantic(true, t0) == LandVehicleAction::None,
        "no Tier-A authority rejects first-shot semantic");
    expect(gate.observeWwise(sds::kLandVehicleGunFireEventId, t0 + 10ms) == LandVehicleAction::None,
        "no Tier-A authority rejects gun Wwise");

    gate.setAuthority(true, 1);
    expect(gate.observeWwise(sds::kLandVehicleGunFireEventId, t0 + 20ms) == LandVehicleAction::None,
        "gun Wwise without fire semantic is rejected");

    expect(gate.observeFireSemantic(true, t0 + 30ms) == LandVehicleAction::GunFired,
        "r2 first trusted VehicleFireWeapon edge emits an immediate gun action");
    expect(gate.observeFireSemantic(true, t0 + 45ms) == LandVehicleAction::None,
        "held VehicleFireWeapon does not duplicate the immediate first shot");
    expect(gate.observeWwise(0x12345678u, t0 + 50ms) == LandVehicleAction::None,
        "non-gun Wwise remains rejected during first-shot suppression");
    expect(gate.observeWwise(sds::kLandVehicleGunFireEventId, t0 + 120ms) == LandVehicleAction::None,
        "first matching Wwise heartbeat inside 180ms is suppressed to avoid a double kick");

    expect(gate.observeFireSemantic(true, t0 + 220ms) == LandVehicleAction::None,
        "held semantic refreshes native-heartbeat authority without inventing cadence");
    expect(gate.observeWwise(sds::kLandVehicleGunFireEventId, t0 + 230ms) == LandVehicleAction::GunFired,
        "post-suppression exact Wwise heartbeat emits one held-fire gun action");
    expect(gate.observeWwise(sds::kLandVehicleGunFireEventId, t0 + 231ms) == LandVehicleAction::None,
        "same native heartbeat cannot be synthetically repeated");

    expect(gate.observeFireSemantic(false, t0 + 260ms) == LandVehicleAction::None,
        "VehicleFireWeapon release ends the held-fire session");
    expect(gate.observeWwise(sds::kLandVehicleGunFireEventId, t0 + 270ms) == LandVehicleAction::None,
        "gun Wwise after semantic release is rejected");
    expect(gate.observeFireSemantic(true, t0 + 300ms) == LandVehicleAction::GunFired,
        "a fresh single-shot press emits immediate feedback again");

    gate.setAuthority(true, 2);
    expect(gate.observeWwise(sds::kLandVehicleGunFireEventId, t0 + 310ms) == LandVehicleAction::None,
        "authority epoch change clears held-fire correlation");

    expect(gate.observeAimSemantic(true) == LandVehicleAction::AimStarted,
        "VehicleAim active edge emits AimStarted once");
    expect(gate.observeAimSemantic(true) == LandVehicleAction::None,
        "held VehicleAim does not duplicate AimStarted");
    expect(gate.observeAimSemantic(false) == LandVehicleAction::AimStopped,
        "VehicleAim release emits AimStopped once");
    expect(gate.observeAimSemantic(false) == LandVehicleAction::None,
        "repeated aim release is idempotent");

    gate.setAuthority(false, 2);
    expect(gate.observeAimSemantic(true) == LandVehicleAction::None,
        "aim edges without authority are rejected");

    gate.setAuthority(true, 3);
    (void)gate.observeFireSemantic(true, t0 + 400ms);
    (void)gate.observeAimSemantic(true);
    gate.reset();
    expect(gate.observeWwise(sds::kLandVehicleGunFireEventId, t0 + 410ms) == LandVehicleAction::None,
        "reset clears fire state");
    expect(gate.observeAimSemantic(false) == LandVehicleAction::None,
        "reset clears aim state and authority");

    // Aimed firing uses native shot audio even if VehicleFireWeapon vanishes.
    LandVehicleActionGate aimed;
    const auto t1 = t0 + 1s;
    constexpr auto rocket = sds::kLandVehicleDeimogGunFireEventId;
    constexpr auto laser = sds::kLandVehicleGunFireEventId;
    expect(aimed.observeAimedGunWwise(rocket, t1) == LandVehicleAction::None,
        "aimed recoil requires vehicle authority");
    aimed.setAuthority(true, 10);
    expect(aimed.observeAimedGunWwise(rocket, t1) == LandVehicleAction::None,
        "no aimed fallback without aim");
    (void)aimed.observeAimSemantic(true);
    expect(aimed.observeAimedGunWwise(0x12345678u, t1) == LandVehicleAction::None,
        "unrelated Wwise cannot trigger aimed recoil");
    expect(aimed.observeAimedGunWwise(rocket, t1) == LandVehicleAction::GunFired,
        "Deimog exact rocket event restores recoil without VehicleFireWeapon");
    expect(aimed.observeFireSemantic(true, t1 + 1ms) == LandVehicleAction::None,
        "aimed fire semantic cannot duplicate Wwise kick");
    expect(aimed.observeAimedGunWwise(rocket, t1 + 2ms) == LandVehicleAction::None,
        "duplicate native shot inside pulse is suppressed");
    expect(aimed.observeWwise(laser, t1 + 80ms) == LandVehicleAction::None,
        "legacy correlation cannot duplicate aimed recoil");
    expect(aimed.observeAimedGunWwise(rocket, t1 + 800ms) == LandVehicleAction::GunFired,
        "next Deimog shot works without fire semantic");
    expect(aimed.observeAimedGunWwise(laser, t1 + 1600ms) == LandVehicleAction::GunFired,
        "REV-8 exact gun event is accepted while aiming");
    (void)aimed.observeAimSemantic(false);
    expect(aimed.observeAimedGunWwise(rocket, t1 + 2s) == LandVehicleAction::None,
        "aim release disables fallback");
    expect(aimed.observeFireSemantic(true, t1 + 2s) == LandVehicleAction::GunFired,
        "normal first-shot behavior restored immediately");
    (void)aimed.observeAimSemantic(true);
    aimed.setAuthority(true, 11);
    expect(aimed.observeAimedGunWwise(rocket, t1 + 3s) == LandVehicleAction::None,
        "authority epoch change clears aim fallback");
    (void)aimed.observeAimSemantic(true);
    aimed.setAuthority(false, 0);
    expect(aimed.observeAimedGunWwise(laser, t1 + 4s) == LandVehicleAction::None,
        "authority release prevents stale aimed recoil");

    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
