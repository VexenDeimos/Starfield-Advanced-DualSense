from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda p:(root/p).read_text()
m=read('include/StarfieldDualSense/EdgeNativeActionMailbox.h')
w=read('src/windows/EdgePcOutputWorker.h')
d=read('src/windows/EdgeMappingDiagnostic.h')
p=read('src/starfield/Plugin.cpp')
s=read('src/core/SettingsService.cpp')
u=read('src/starfield/SettingsMenu.cpp')
h=read('include/StarfieldDualSense/SettingsMenu.h')
f=read('include/StarfieldDualSense/EdgePcPresentationFrame.h')
assert '"Edge"' in h and 'SettingsMenuTab::DualSenseEdge' in u
assert 'kEdgePcTargets' in u and 'kEdgeControllerButtons' in u and 'kEdgeNativeActions' in u
assert 'if(ImGuiMCP::Button("Apply and Save All"))' in u and 'if(candidate) {commitEdge(*candidate,"apply-all");return;}' in u
assert 'g_settings->saveEdgeMappings(next)' in u and u.index('g_settings->saveEdgeMappings(next)')<u.index('g_applyEdge(g_settings->current())')
assert 'Confirm Restore SAD Defaults' in u and 'Confirm Clear All Assignments' in u and 'Cancel Edge Reset' in u
assert 'g_edgeConfirmReset' not in u and 'result=SAVE_FAILED' in u and 'result=AWAITING_CONFIRMATION' in u
assert 'commitEdge(next,defaults?"restore-defaults":"clear-all")' in u
assert 'g_settings->reload()' in u and u.count('g_applyEdge(g_settings->current())')==2
assert 'if(mappings.invalidMask) return false' in s and 'parseEdgeMappingConfig(result)' in s
assert s.index('std::filesystem::rename(temp,configPath_,ec)')<s.index('current_.edgeMappings=verified;')
assert 'const auto tail=text.substr(rootEnd);' in s and 'const auto result=bom+root+tail;' in s
assert 'blocked=blocked || _pendingMappingId!=0;' in m
assert '_gameAck!=id' in m and 'id!=_pendingMappingId' in m
assert '++_mixedGate.generation; clearMappedLocked();' in m
assert 'if(mapping.pending && !_output.ownsAny())' in w
assert w.index('completeRemap(mapping.pending)')<w.index('configureLanes(*next)')<w.index('_output.external(i,_configured[i] && alreadyDown(i))')
assert 'mapping.gate.generation' in w and 'mixedSnapshotCurrent(mapping.gate.generation)' in w
assert 'const auto mapping=edgeNativeActionMailbox().mappingSnapshot();' in d and '_session.configure(mapping.bindings,ignored)' in d
assert 'g_gameState->nativeInputNeutral()' in p and 'g_edgeCombatDispatch.neutral() && g_edgeUsbControllerDispatch.neutral()' in p
assert 'acknowledgeGameNeutral(remap.pending)' in p
assert 'presses[*lane]=true;' in p and 'takeLanes(rawFrame.presses' in p and 'edgeStartupPcPressSlots' not in p
assert 'rawPresses={};' in f and 'seenLane[i]' in f
assert 'sds-v0100-edge-live-config-tests' in read('xmake.lua')
print('PASS: menu catalog, save-before-apply, independent reset, gated owner handoff, stable raw lanes and existing SDK calls')
