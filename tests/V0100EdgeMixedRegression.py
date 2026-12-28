from pathlib import Path
root=Path(__file__).resolve().parents[1]
m=(root/'include/StarfieldDualSense/EdgeNativeActionMailbox.h').read_text()
d=(root/'src/windows/EdgeMappingDiagnostic.h').read_text()
w=(root/'src/windows/EdgePcOutputWorker.h').read_text()
p=(root/'src/starfield/Plugin.cpp').read_text()
assert '_session.configure(mapping.bindings,ignored)' in d
assert 'gate.generation!=_mixedGeneration' in d and 'emit(_session.disconnect(),log,transport,"MIXED_GATE_RESET")' in d
assert 'publishMixedReport(transport,input,batch,now,gate,presentationEpoch)' in d
assert 'gate.generation!=_mixedGate.generation' in m and 'gate.blocked?EdgeTransitionBatch{}:batch' in m
assert 'state.pc={}; state.controller={}; state.combat={}; state.activity.reset();' in m
assert w.index('setMixedBlocked(blocked || !focused')<w.index('const auto state=edgeNativeActionMailbox().pcInput(transport)')<w.index('_output.tick(state.sample,eligible')
assert 'setMixedBlocked(true)' in w and 'EDGE PHASE6 B1 GATE' in w
assert p.count('mixedSnapshotCurrent(')==5
assert 'EDGE PHASE8 B2: profile=TOML expanded catalog' in p
assert 'EDGE PHASE4 B8: USB native state merge ACTIVE' in p
assert 'sds-v0100-edge-mixed-tests' in (root/'xmake.lua').read_text()
print('PASS: mixed profile, shared gate before PC dispatch, HID generation rebaseline and rejection, native snapshot gate, preserved native merge and API')
