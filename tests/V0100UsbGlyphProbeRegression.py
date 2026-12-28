from pathlib import Path
root = Path(__file__).resolve().parents[1]
p = (root/'src/starfield/Plugin.cpp').read_text()
a = (root/'src/starfield/GameStateAdapter.cpp').read_text()
h = (root/'include/StarfieldDualSense/EdgeUsbGlyphProbe.h').read_text()
probe = p[p.index('    void logEdgeUsbGlyphSample('):p.index('    // Phase 3 Build 5: isolate')]
for token in ['ReadProcessMemory(', 'isInputManagerVtable(vt,known)', 'vt==known.gamepadHandler', 'vt==known.dualSense', 'handler!=oldHandler', 'delegate!=oldDelegate', 'state=READ_FAILED_OR_CHANGED']:
    assert token in probe, token
for token in ['WriteProcessMemory', 'VirtualProtect', 'InterlockedExchange', '*reinterpret_cast<', 'dispatchEdgeControllerFrame', 'setInputPresentationObserver']:
    assert token not in probe, token
assert 'presentation USB skipped (isolation retained)' in p
assert 'usbEligible,glyphPhysical,glyphMapped' in p
assert p.index('logEdgeUsbGlyphSample(*sample);') < p.index('g_edgeUsbControllerDispatch.tick(input.sample,usbEligible')
assert 'if (presentationKeyboardMouseInput)' in a and 'edgeUsbGlyphPcEpoch.fetch_add(1,std::memory_order_relaxed)' in a
assert 'edgePhase3TransportMask.load(std::memory_order_relaxed)==1u' in a
assert 'maxGroups=160' in h and 'causeLimits{16,16,64,64}' in h
print('PASS: validated bounded USB-only diagnostic reads; no native writes or replacement dispatch')
