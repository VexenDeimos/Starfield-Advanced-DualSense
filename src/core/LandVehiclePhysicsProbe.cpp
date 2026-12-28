#include <StarfieldDualSense/LandVehiclePhysicsProbe.h>

#include <algorithm>
#include <cmath>

sds::LandVehiclePhysicsResult sds::LandVehiclePhysicsProbe::observe(
    const LandVehiclePhysicsObservation& observation) noexcept
{
    LandVehiclePhysicsResult result{};
    result.authorityActive = observation.authorityActive;
    result.authorityEpoch = observation.authorityEpoch;

    if (!observation.authorityActive) {
        reset();
        return result;
    }

    if (!_authorityActive || observation.authorityEpoch != _authorityEpoch) {
        reset();
        _authorityActive = true;
        _authorityEpoch = observation.authorityEpoch;
    }

    result.authorityActive = true;
    result.authorityEpoch = _authorityEpoch;
    if (!observation.velocityReadable || !std::isfinite(observation.speed) ||
        !std::isfinite(observation.verticalSpeed)) {
        _reboostRestSamples = 0;
        _previousVerticalSpeedValid = false;
        _touchdownRecoveryReferenceSpeed = 0.0F;
        _touchdownRecoveryPending = false;
        result.airborne = _airborne;
        result.descending = _descending;
        return result;
    }

    result.speed = observation.speed;
    result.verticalSpeed = observation.verticalSpeed;

    const bool settled = std::fabs(observation.verticalSpeed) <= kGroundedVerticalThreshold;
    const bool sharpRecovery = _previousVerticalSpeedValid &&
        observation.verticalSpeed - _previousVerticalSpeed >=
            (std::max)(kImpactRecoveryMinDelta, _peakDownwardSpeed * kImpactRecoveryPeakFraction);

    // A late burst can slow a fall without reversing it. Wait for two fresh
    // downward samples, then distinguish abrupt impact from gradual braking
    // even if thrust took several samples to start changing the velocity.
    const bool continuingFall = _previousVerticalSpeedValid &&
        _previousVerticalSpeed <= kDescendingThreshold &&
        observation.verticalSpeed <= _previousVerticalSpeed;
    if (_checkingDescentBoost) {
        if (_descending && sharpRecovery && (settled || _peakDownwardSpeed >= kImpactRecoveryMinPeak)) {
            _checkingDescentBoost = false;  // Use ordinary impact confirmation below.
        } else if (observation.verticalSpeed > kDescendingThreshold) {
            _descending = false;
            _peakDownwardSpeed = 0.0F;
            if (observation.verticalSpeed >= kAirborneUpwardThreshold) {
                _checkingDescentBoost = false;
                result.transition = LandVehiclePhysicsTransition::Airborne;
            }
        }
        if (!_checkingDescentBoost || !settled) {
            _reboostRestSamples = 0;
        } else if (++_reboostRestSamples >= kReboostRestSamples) {
            // Insufficient evidence for a thump. Restore normal chassis feedback.
            _checkingDescentBoost = false;
            _airborne = false;
            _reboostRestSamples = 0;
        }
    }

    if (_boostArmed && !_airborne && observation.verticalSpeed >= kAirborneUpwardThreshold) {
        _boostArmed = false;
        _airborne = true;
        _descending = false;
        _peakDownwardSpeed = 0.0F;
        _touchdownRecoveryReferenceSpeed = 0.0F;
        _touchdownRecoveryPending = false;
        result.transition = LandVehiclePhysicsTransition::Airborne;
    }

    if (_airborne && !_descending && (!_checkingDescentBoost || continuingFall) &&
        observation.verticalSpeed <= kDescendingThreshold) {
        _descending = true;
        _peakDownwardSpeed = -observation.verticalSpeed;
        _touchdownRecoveryReferenceSpeed = 0.0F;
        _touchdownRecoveryPending = false;
        result.transition = LandVehiclePhysicsTransition::Descending;
    } else if (_airborne && _descending && observation.verticalSpeed < 0.0F) {
        _peakDownwardSpeed = std::max(_peakDownwardSpeed, -observation.verticalSpeed);
    }

    if (_airborne && _descending) {
        const bool recoveryPersisted = _touchdownRecoveryPending &&
            observation.verticalSpeed >= _touchdownRecoveryReferenceSpeed - kImpactRecoveryPersistSlack;

        if (settled || recoveryPersisted) {
            result.transition = LandVehiclePhysicsTransition::Touchdown;
            result.touchdown = true;
            result.impactVerticalSpeed = _peakDownwardSpeed;
            _airborne = false;
            _descending = false;
            _peakDownwardSpeed = 0.0F;
            _touchdownRecoveryReferenceSpeed = 0.0F;
            _touchdownRecoveryPending = false;
        } else {
            if (_touchdownRecoveryPending) {
                _touchdownRecoveryPending = false;
                _touchdownRecoveryReferenceSpeed = 0.0F;
            }

            if (sharpRecovery && _peakDownwardSpeed >= kImpactRecoveryMinPeak) {
                _touchdownRecoveryPending = true;
                _touchdownRecoveryReferenceSpeed = observation.verticalSpeed;
            }
        }
    }

    _previousVerticalSpeed = observation.verticalSpeed;
    _previousVerticalSpeedValid = true;
    result.airborne = _airborne;
    result.descending = _descending;
    return result;
}

bool sds::LandVehiclePhysicsProbe::armVerticalBoost(std::uint64_t authorityEpoch) noexcept
{
    if (!_authorityActive || authorityEpoch == 0 || authorityEpoch != _authorityEpoch) {
        return false;
    }

    // A short boost near the apex may never reach the takeoff threshold
    // again. Keep this confirmed flight, but still allow the thrust kick.
    if (_airborne && !_descending && !_checkingDescentBoost) {
        return true;
    }

    // Only a grounded launch needs to prove takeoff. In flight, discard
    // pre-boost impact evidence and determine which way the rover moves.
    _boostArmed = !_airborne;
    _checkingDescentBoost = _airborne;
    _reboostRestSamples = 0;
    _descending = false;
    _peakDownwardSpeed = 0.0F;
    _previousVerticalSpeed = 0.0F;
    _touchdownRecoveryReferenceSpeed = 0.0F;
    _previousVerticalSpeedValid = false;
    _touchdownRecoveryPending = false;
    return true;
}

void sds::LandVehiclePhysicsProbe::reset() noexcept
{
    _checkingDescentBoost = false;
    _reboostRestSamples = 0;
    _authorityEpoch = 0;
    _authorityActive = false;
    _boostArmed = false;
    _airborne = false;
    _descending = false;
    _peakDownwardSpeed = 0.0F;
    _previousVerticalSpeed = 0.0F;
    _touchdownRecoveryReferenceSpeed = 0.0F;
    _previousVerticalSpeedValid = false;
    _touchdownRecoveryPending = false;
}
