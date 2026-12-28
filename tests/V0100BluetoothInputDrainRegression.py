from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'src/windows/ControllerManager.cpp').read_text()
a=s.index('const bool btInputBeforeOutput =')
b=s.index('auto desired = effects.state().output;',a)
c=s.index('outputOk = backend->setOutputState(desired);',b)
d=s.index('if (!btInputBeforeOutput) pollControllerInput();',c)
assert a<b<c<d
assert 'haveAppliedOutput && !mainMenuActive && live.adaptiveTriggers' in s[a:b]
assert 'currentOutput.leftTrigger == lastApplied.leftTrigger' in s[a:b]
assert 'currentOutput.rightTrigger == lastApplied.rightTrigger' in s[a:b]
assert 'if (btInputBeforeOutput) pollControllerInput();' in s[a:b]
assert 'if (!live.adaptiveTriggers || mainMenuActive || speakerInputActivity().triggersSuppressed())' in s[b:c]
assert 'desired.leftTrigger = {};' in s[b:c] and 'desired.rightTrigger = {};' in s[b:c]
assert 'if (backend->connected() && (stateChanged ||' in s[b:c]
assert 'if (const auto input = backend->pollTouch()) consumeInput(*input, now);' in s[:a]
assert 'return !_stopRequested.load() && backend->connected();' in s[:a]
assert 'std::this_thread::sleep_for(std::chrono::milliseconds(btActive ? 1 : 4));' in s
assert 'const bool btActive = backend->connected() && backend->capabilities().bluetoothTransport;' in s
assert 'if (!btActive && btWindowStart != BtClock::time_point{}) resetBtDiagnostics();' in s
assert 'if (_runtimeMode == ControllerRuntimeMode::PresenceOnly)' in s
assert 'std::this_thread::sleep_for(_reconnectInterval);' in s
print('PASS: USB single-read ordering, BT bounded input-first stable path, pending trigger output priority, neutral guards, transport reset and presence-only cadence (source contract)')
