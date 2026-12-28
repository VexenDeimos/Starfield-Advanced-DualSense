from pathlib import Path
root = Path(__file__).resolve().parents[1]
s = (root/'src/windows/NativeUsbBackend.cpp').read_text()
connect = s[s.index('bool sds::NativeUsbBackend::connect()'):s.index('void sds::NativeUsbBackend::disconnect()')]
mark = s[s.index('void markDisconnected()'):s.index('bool writeReport(')]
arm = s[s.index('void armHidOwnershipRefresh('):s.index('void serviceHidOwnershipRefresh()')]
service = s[s.index('void serviceHidOwnershipRefresh()'):s.index('bool writeCurrentOutput()')]
assert 'bool hadFullUsbConnection{ false }' in s
assert 'hadFullUsbConnection' not in mark
assert 'if (!_impl->presenceOnly)' in connect
assert connect.index('HidWriteTrace::start(') < connect.index('if (_impl->hadFullUsbConnection)') < connect.index('_impl->armHidOwnershipRefresh(false)') < connect.index('_impl->hadFullUsbConnection = true')
assert 'std::chrono::milliseconds(500)' in arm and 'std::chrono::milliseconds(1500)' in arm
assert 'hidOwnershipRefreshFirstPending = true' in arm and 'hidOwnershipRefreshSecondPending = true' in arm
assert service.count('HidWriteTrace::refresh(handle)') == 3
assert 'initialOwnershipRefresh.arm(std::chrono::steady_clock::now())' in connect
assert 'initialOwnershipRefresh.cancel();' in mark and 'initialOwnershipRefresh.cancel();' in arm
assert 'initialOwnershipRefresh.takeDue(now, awaiting)' in service
assert 'HidWriteTrace::awaitingNativeWriter()' in service
assert 'presenceOnly || handle == INVALID_HANDLE_VALUE' in service
hid = (root/'src/windows/HidWriteTrace.cpp').read_text()
awaiting = hid[hid.index('bool sds::HidWriteTrace::awaitingNativeWriter()'):hid.index('void sds::HidWriteTrace::refresh(')]
assert 'state.active.load' in awaiting and 'state.arbitrationCount.load' in awaiting
assert '== 0' in awaiting
for n in ['First','Second']:
    assert f'hidOwnershipRefresh{n}Pending = false' in service and f'hidOwnershipRefresh{n}Pending = false' in mark
assert 'serviceHidOwnershipRefresh();' in s[s.index('bool writeCurrentOutput()'):]
assert '_impl->armHidOwnershipRefresh(true)' in s
assert 'HidWriteTrace::start' not in service
print('PASS: initial attach bounded writer discovery; existing reattach/handoff scans retained; reset cancels; presence-only excluded (source contract)')
