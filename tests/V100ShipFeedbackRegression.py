"""Check the Windows adapter and output ordering that the portable tests cannot run."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
manager = (root / "src/windows/ControllerManager.cpp").read_text()
adapter = (root / "src/starfield/GameStateAdapter.cpp").read_text()
assert "ShipDualTriggerRouter::nativeDown(" in adapter
for side, axis in [("Left", "l2"), ("Right", "r2")]:
    assert f"physical(ShipTriggerSide::{side}, input->{axis}, sampleNow, caps.bluetoothTransport)" in manager
order = [
    "connectedSince = std::chrono::steady_clock::now();",
    "if (caps.bluetoothTransport) effects.applyShipLaserPulse(currentOutput, now, connectedSince);",
    "const bool btInputBeforeOutput =",
    "if (btInputBeforeOutput) pollControllerInput();",
    "auto desired = effects.state().output;\n                effects.applyShipLaserPulse(desired, now, connectedSince);",
    "if (!live.adaptiveTriggers || mainMenuActive || speakerInputActivity().triggersSuppressed())",
    "desired.rightTrigger = {};",
    "!sameOutput(desired, lastApplied)",
    "outputOk = backend->setOutputState(desired);",
]
position = -1
for marker in order:
    position = manager.index(marker, position + 1)
print("PASS shared projection before output comparison, final trigger mute and both raw release paths")
