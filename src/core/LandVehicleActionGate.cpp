#include <StarfieldDualSense/LandVehicleActionGate.h>

namespace
{
    constexpr auto kGunCorrelationWindow = std::chrono::milliseconds(150);
    constexpr auto kFirstShotWwiseSuppressionWindow = std::chrono::milliseconds(180);
}

void sds::LandVehicleActionGate::setAuthority(bool active, std::uint64_t epoch) noexcept
{
    const bool epochChanged = active && _authorityActive && epoch != _authorityEpoch;
    if (!active || epochChanged) {
        _fireSemanticFresh = false;
        _fireSemanticActive = false;
        _suppressGunWwiseUntil = {};
        _aimActive = false;
        _lastAimedGunAt = {};
    }
    _authorityActive = active;
    _authorityEpoch = active ? epoch : 0;
}

sds::LandVehicleAction sds::LandVehicleActionGate::observeFireSemantic(
    bool active,
    std::chrono::steady_clock::time_point when) noexcept
{
    if (!_authorityActive) {
        return LandVehicleAction::None;
    }

    if (!active) {
        _fireSemanticFresh = false;
        _fireSemanticActive = false;
        _suppressGunWwiseUntil = {};
        return LandVehicleAction::None;
    }

    // During slow-time aim, the game may omit VehicleFireWeapon entirely.
    // Use exact native shot Wwise events for both first and subsequent shots.
    if (_aimActive) {
        return LandVehicleAction::None;
    }

    _lastFireSemanticAt = when;
    _fireSemanticFresh = true;
    if (_fireSemanticActive) {
        return LandVehicleAction::None;
    }

    _fireSemanticActive = true;
    _suppressGunWwiseUntil = when + kFirstShotWwiseSuppressionWindow;
    return LandVehicleAction::GunFired;
}

sds::LandVehicleAction sds::LandVehicleActionGate::observeWwise(
    std::uint32_t eventId,
    std::chrono::steady_clock::time_point when) noexcept
{
    if (!_authorityActive || _aimActive || eventId != kLandVehicleGunFireEventId || !_fireSemanticFresh) {
        return LandVehicleAction::None;
    }
    if (when < _lastFireSemanticAt || when - _lastFireSemanticAt > kGunCorrelationWindow) {
        _fireSemanticFresh = false;
        return LandVehicleAction::None;
    }
    if (_suppressGunWwiseUntil != std::chrono::steady_clock::time_point{} &&
        when <= _suppressGunWwiseUntil) {
        _fireSemanticFresh = false;
        return LandVehicleAction::None;
    }
    _fireSemanticFresh = false;
    return LandVehicleAction::GunFired;
}

sds::LandVehicleAction sds::LandVehicleActionGate::observeAimedGunWwise(
    std::uint32_t eventId,
    std::chrono::steady_clock::time_point when) noexcept
{
    if (!_authorityActive || !_aimActive ||
        (eventId != kLandVehicleGunFireEventId &&
         eventId != kLandVehicleDeimogGunFireEventId)) {
        return LandVehicleAction::None;
    }
    // Ignore duplicate/out-of-order callbacks within the existing 70 ms kick.
    if (_lastAimedGunAt != std::chrono::steady_clock::time_point{} &&
        (when <= _lastAimedGunAt || when - _lastAimedGunAt < std::chrono::milliseconds(70))) {
        return LandVehicleAction::None;
    }
    _lastAimedGunAt = when;
    return LandVehicleAction::GunFired;
}

sds::LandVehicleAction sds::LandVehicleActionGate::observeAimSemantic(bool active) noexcept
{
    if (!_authorityActive) {
        _aimActive = false;
        return LandVehicleAction::None;
    }
    if (active == _aimActive) {
        return LandVehicleAction::None;
    }
    _aimActive = active;
    // Retire stale non-aimed correlation on either transition. Fresh native
    // input owns normal firing again after aim release.
    _fireSemanticFresh = false;
    _fireSemanticActive = false;
    _suppressGunWwiseUntil = {};
    _lastAimedGunAt = {};
    return active ? LandVehicleAction::AimStarted : LandVehicleAction::AimStopped;
}

void sds::LandVehicleActionGate::reset() noexcept
{
    _authorityActive = false;
    _authorityEpoch = 0;
    _lastFireSemanticAt = {};
    _suppressGunWwiseUntil = {};
    _fireSemanticFresh = false;
    _fireSemanticActive = false;
    _aimActive = false;
    _lastAimedGunAt = {};
}
