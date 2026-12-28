from pathlib import Path

root = Path(__file__).resolve().parents[1]
s = (root / "src/windows/NativeBluetoothBackend.cpp").read_text()
mark = s[s.index("void markDisconnected()"):s.index("bool enableEnhancedMode()")]
connect = s[s.index("bool sds::NativeBluetoothBackend::connect()"):s.index("bool sds::NativeBluetoothBackend::powerOffBluetooth()")]
observe = s[s.index("void observeLightbarStartupState()"):s.index("sds::NativeBluetoothBackend::NativeBluetoothBackend(")]
handoff = s[s.index("void sds::NativeBluetoothBackend::prepareTransportHandoff("):s.index("void sds::NativeBluetoothBackend::resetOutputs()")]
assert "bool hadFullEdgeBluetoothConnection{ false }" in s
assert "bool edgeReconnectLedSettle{ false }" in s
assert "edgeReconnectLedSettle = false;" in mark
assert "hadFullEdgeBluetoothConnection" not in mark
assert connect.index("if (!_impl->enableEnhancedMode())") < connect.index("_impl->hadFullEdgeBluetoothConnection = true;")
assert "if (!_impl->presenceOnly &&\n            _impl->device.type == ControllerType::DualSenseEdge)" in connect
assert "_impl->edgeReconnectLedSettle =\n                _impl->hadFullEdgeBluetoothConnection;" in connect
assert "edgeReconnectLedSettle ?\n            std::chrono::milliseconds(3000) :\n            std::chrono::milliseconds(2000)" in observe
assert "13500000U" in observe and "timestamp < kLedStartupCompleteTimestamp" in observe
assert observe.index("now - connectionEstablishedAt <") < observe.index("lightbarStartupReady = true;")
assert "requiredHostMs=" in observe
assert handoff.index("previous != ConnectionType::Usb") < handoff.index("_impl->edgeReconnectLedSettle = false;")
assert "postTakeoverReassertCount >= 3U" in s
assert "std::chrono::milliseconds(600)" in s and "std::chrono::milliseconds(1600)" in s and "std::chrono::milliseconds(3100)" in s
print("PASS: Edge repeat Bluetooth host settle policy, existing timestamp gate, first attach and USB handoff preserved (source contract)")
