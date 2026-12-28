from pathlib import Path
r=Path(__file__).resolve().parents[1]
w=(r/'src/windows/EdgePcOutputWorker.h').read_text()
g=(r/'src/starfield/GameStateAdapter.cpp').read_text()
h=(r/'include/StarfieldDualSense/EdgePcGlyphProbe.h').read_text()
assert w.count('return CallNextHookEx(')==2
assert w.count('edgePcGlyphProbe.note(')==2
assert 'foreground())' in w and 'LLKHF_INJECTED' in w and 'LLMHF_INJECTED' in w
b=g[g.index('if (presentationKeyboardMouseInput)'):g.index('// Bluetooth bridge correction:')]
assert 'presentationButton && safeReadValue' in b
assert 'policy=unchanged' in b
assert b.count('notifyInputPresentationDevice(')==1
assert 'InputPresentationDevice::KeyboardMouse' in b
assert 'edgeUsbGlyphPcEpoch.fetch_add' in b
assert 'WriteProcessMemory' not in b and 'VirtualProtect' not in b
assert 'selfBudget=256, externalBudget=128' in h
assert 'sds-v0100-edge-pc-glyph-probe-tests' in (r/'xmake.lua').read_text()
print('PASS: passive observation, bounded budgets, unchanged presentation and input pass-through')
