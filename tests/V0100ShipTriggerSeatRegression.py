from pathlib import Path
root = Path(__file__).resolve().parents[1]
a = (root / 'src/starfield/GameStateAdapter.cpp').read_text()
p = (root / 'src/starfield/Plugin.cpp').read_text()
e = (root / 'src/core/EffectsEngine.cpp').read_text()
seat = a[a.index('void sds::GameStateAdapter::pollShipLightbarSeatAuthority()'):a.index('std::optional<sds::ShipPropulsionState> sds::GameStateAdapter::pollShipPropulsionState()')]
assert seat.index('IsMenuOpen(RE::BSFixedString("LoadingMenu"))') < seat.index('publishShipTriggerSeatState(')
assert seat.index('ship->GetSpaceshipPilot() == player') < seat.index('publishShipTriggerSeatState(')
assert seat.index('publishShipTriggerSeatState(') < seat.index('seatActive == _shipLightbarSeatActive')
assert 'ship->IsSpaceshipLanded() || ship->IsSpaceshipDocked()' in seat
prec = a[a.index('std::optional<sds::ShipLandingReconStateObservation> sds::GameStateAdapter::pollShipLandingReconStatePrecision()'):a.index('std::optional<sds::ShipPropulsionState> sds::GameStateAdapter::pollShipLandingReconState()')]
assert 'publishShipTriggerSeatState((state.landed || state.docked)' in prec
assert prec.index('publishShipTriggerSeatState(') < prec.index('return ShipLandingReconStateObservation{')
assert 'previous == ShipLaunchLandingRumblePhase::Landing && reason == "landing-sequence-end"' in p
restore=e[e.index('void sds::EffectsEngine::restorePersistentTrigger()'):e.index('sds::EffectState sds::EffectsEngine::handle(')]
assert restore.index('if (_shipLaunchLandingHapticsActive)') < restore.index('if (shipWeaponTriggersBlocked())') < restore.index('if (_shipPilotActive)')
assert e.count('    refreshOnFootL2();\n    clearBlockedShipWeaponOutput();') == 2
assert 'return _config.adaptiveTriggers && !_shipTriggerSeatActive' in e
assert 'if (event.value == 1.0F) {\n            _shipTriggerSeatActive = true;' in e
assert 'if (emit(event, diagnostic)) _lastShipTriggerSeatState = state;' in a
assert 'resetShipTriggerSeatObservation(normalized.when);' in a
print('PASS: physical seat poll, loading guard, touchdown ordering, docked/landed blocking, cinematic priority, fresh sample replay, and final effect guards (source contract)')
