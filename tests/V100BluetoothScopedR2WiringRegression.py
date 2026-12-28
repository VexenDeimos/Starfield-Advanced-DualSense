"""Check Phase 14 integration points outside the portable test binary."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
def read(name):
    return (root / name).read_text(encoding='utf-8')

game = read('src/starfield/GameStateAdapter.cpp')
plugin = read('src/starfield/Plugin.cpp')
hid = read('src/windows/EdgeMappingDiagnostic.h')
report = hid[hid.index('void report('):]
assert report.index('_physicalR2Trace.observe(') < report.index('if (type!=ControllerType::DualSenseEdge)')
assert '_physicalR2Trace={};' in hid
for backend in ('NativeBluetoothBackend', 'NativeUsbBackend'):
    assert 'edgeMappingDiagnostic.report(' in read(f'src/windows/{backend}.cpp')
assert 'std::strcmp(name,"ScopeMenu")==0' in game
assert game.count('scopedR2Counter().setScope(') == 1
assert 'btPulls=%u usbPulls=%u btPollStarts=%u btRuntimeStarts=%u weaponFire=%u' in game
runtime = game[game.index('void sds::GameStateAdapter::dispatchBluetoothPhysicalInput('):]
runtime = runtime[:runtime.index('using NativeThumbstickProducer')]
assert runtime.index('emitButton(14, 9, leftTrigger)') < runtime.index('_btR2Route.select(false,')
assert runtime.index('lane==ScopedR2Lane::Runtime') < runtime.index('emitButton(15, 10, rightTrigger)')
assert runtime.count('emitButton(15, 10, rightTrigger)') == 1
assert 'scopedR2Counter().submitted(false)' in runtime
poll = game[game.index('void sds::GameStateAdapter::dispatchBluetoothScannerSticksAtNativePoll('):]
poll = poll[:poll.index('void sds::GameStateAdapter::resetBluetoothPhysicalInput(')]
assert poll.index('_btR2Route.select(true,') < poll.index('if (r2ContextActive)') < poll.index('scopedR2Counter().submitted(true)')
assert '_btR2Route.reset()' in game
assert 'SAD scoped R2: Bluetooth native poll' in plugin
emit = plugin[plugin.index('auto runtimeEmit = '):]
assert emit.index('GameEventType::WeaponFired') < emit.index('=="WeaponFire"') < emit.index('scopedR2Counter().shot()') < emit.index('g_eventRouter->dispatch(')
print('PASS scope lifecycle, HID observers, runtime and poll selection, fire markers')
