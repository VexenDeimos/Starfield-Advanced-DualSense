from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=(root/'src/starfield/Plugin.cpp').read_text()
w=(root/'src/windows/EdgePcOutputWorker.h').read_text()
d=(root/'src/windows/EdgeMappingDiagnostic.h').read_text()
m=(root/'include/StarfieldDualSense/EdgeNativeActionMailbox.h').read_text()
assert '_session.configure(mapping.bindings,ignored)' in d
assert 'state.pc.held[*i]=event.down;' in m
pc=m[m.index('        if (const auto i=edgePcIndex'):m.index('        if (event.target.kind==EdgeTargetKind::Controller)')]
assert 'state.activity=' not in pc
start=p[p.index('            tasks->AddPermanentTask(runtimeTick);'):p.index('            pluginLog("CTD RESTORE: runtimeTick ACTIVE')]
assert 'worker->start(pluginLog,g_ngPlusTransitionActive)' in start
assert p.index('if (config.operatingMode == sds::OperatingMode::ReconnectFixOnly)')<p.index('worker->start(pluginLog,g_ngPlusTransitionActive)')
shutdown=p[p.index('    void shutdownRuntime() noexcept'):p.index('    void shutdownReconnectFixOnlyRuntime() noexcept')]
assert shutdown.index('edgePhase3RuntimeEnabled.store(false')<shutdown.index('g_edgePcWorker->stop()')<shutdown.index('edgeNativeActionMailbox().clear()')
for token in ('SetWindowsHookExW(WH_KEYBOARD_LL','SetWindowsHookExW(WH_MOUSE_LL','if(kh && mh)','UnhookWindowsHookEx(mh)','UnhookWindowsHookEx(kh)','LLKHF_INJECTED','LLMHF_INJECTED','tag=kEdgePcInputTag','_output.observe(i,down,extra,injected)','SendInput(1,&in,sizeof(in))','if(down && (!foreground()','latest.sample.serial[i]!=state.sample.serial[i]','(mask==1u || mask==2u) && state.fresh && focused && !blocked','_worldTransition->load','_output.ownsAny()'):
    assert token in w,token
h=(root/'include/StarfieldDualSense/EdgePcOutput.h').read_text()
assert 'kEdgePhase5PcTest = true' in h
assert 'if(extra==kEdgePcInputTag)' in h and 'return injected ? EdgePcOrigin::OtherInjected' in h
assert 'if(origin==EdgePcOrigin::Physical) external(i,down);' in h
assert h.index('if(emit(i,false))')<h.index('for(bool pending:_releasePending)')<h.index('if(emit(i,true)')
assert 'kEdgePcModifiers{4,5,6,7}' in h and 'for(auto i:kEdgePcModifiers) order[n++]=i;' in h
assert 'MAPVK_VK_TO_VSC_EX' in w and 'KEYEVENTF_EXTENDEDKEY' in w
assert 'MOUSEEVENTF_XDOWN' in w and 'MOUSEEVENTF_MIDDLEDOWN' in w
assert 'current->_configured[*i]' in w
assert 'actionDebt' in h and 's.held[mod] && (!want[mod]' in h
assert 'latest.sample.held!=state.sample.held || latest.sample.serial!=state.sample.serial' in w
assert 'kEdgePcTargets[i].kind==EdgeTargetKind::Keyboard' in w
assert '.logName = "StarfieldDualSense", .logRotate = settings.config.logBackupCount()' in p
assert 'std::array<Observed,kEdgePcTargetCount>' in w
assert '|| _ownedSerial[i]!=s.serial[i]' in h
assert 'if(down)' in h and 'else if(_owned[i])' in h
assert 'logObserved();' in w and 'physicalDown=%u physicalUp=%u transfers=%u' in w
assert '_focusGuard.noteAltDown()' in w and '_focusGuard.takeBlocked(altHeld())' in w
assert '_focusGuard.blocksDown(altHeld())' in w
assert 'VK_MENU || k.vkCode==VK_LMENU || k.vkCode==VK_RMENU' in w
assert 'GetAsyncKeyState(VK_MENU)' in w
assert 'class EdgePcFocusGuard' in h and 'const bool blocked=blocksDown(altHeld);' in h
assert w.count('return CallNextHookEx(')==2
assert 'return 1;' not in w
assert 'WriteProcessMemory' not in w and 'VirtualProtect' not in w
print('PASS: Phase 5 test routing, full-mode worker lifecycle, tagged input, external input pass-through, down gating, release cleanup, no native memory writes')
