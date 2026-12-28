"""Check game integration outside the portable BluetoothDigipick test."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
plugin = (root / "src/starfield/Plugin.cpp").read_text(encoding="utf-8")
adapter = (root / "src/starfield/GameStateAdapter.cpp").read_text(encoding="utf-8")
gate = plugin[plugin.index("bool bluetoothDigipickMenu()"):plugin.index("void bluetoothShadowGamepadPollMirror(")]
mirror = plugin[plugin.index("void bluetoothShadowGamepadPollMirror("):plugin.index("void releaseEdgeBluetoothMappedNativeButtons(")]
runtime = plugin[plugin.index("void updateBluetoothGameplayInputBridge("):plugin.index("void runtimeTick()")]
assert 'security("SecurityMenu")' in gate and 'ui->IsMenuOpen(security)' in gate
assert all(f'"{name}"' in gate for name in ("PauseMenu", "MessageBoxMenu", "Console", "LoadingMenu"))
assert '_securityMenuOpen.store(!teardown && event.opening' in adapter and 'std::strcmp(name, "SecurityMenu")' in adapter
assert 'btCorrectionId == 12 && !securityMenuOpen()' in adapter
assert 'g_controller->bluetoothTransport() && g_gameState->securityMenuOpen()' in plugin
assert mirror.index('edgeBluetoothGameFacingState(') < mirror.index('BluetoothDigipick::maskHorizontal(state)') < mirror.index('bluetoothShadowRawAxis(')
assert plugin.count('digipick.update(') == 1
assert runtime.index('if (!bluetoothReady)') < runtime.index('digipick.reset()') < runtime.index('edgeBluetoothGameFacingState(')
assert runtime.index('edgeBluetoothGameFacingState(') < runtime.index('digipick.update(') < runtime.index('if (shadowTimingAvailable)') < runtime.index('dispatchBluetoothPhysicalInput(')
assert all(s in runtime for s in ('GetForegroundWindow()', 'IsAnyBlockingWindowOpened()', '!replayState.circle', '!replayState.cross'))
assert 'emitPair(2, 0x0080, 0x0020' in adapter and 'emitPair(7, 0x0400, 0x0800' in adapter
assert 'powerPath=allowSpecificPower && !picking' in adapter
assert 'transport == sds::ConnectionType::Bluetooth && g_gameState->securityMenuOpen()' in plugin
print("PASS Bluetooth SecurityMenu lifecycle, physical replay, shadow mask, gyro and shoulder isolation")
