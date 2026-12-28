from pathlib import Path
import json,re,sys
root=Path(__file__).resolve().parents[1]
s=(root/'src/starfield/Plugin.cpp').read_text()
b=s[s.index('    // Phase 7 B6: use the exact raw input read'):s.index('    bool installBluetoothShadowDelegate() noexcept')]
h=(root/'include/StarfieldDualSense/EdgePcPresentationFrame.h').read_text()
assert 'return (raw&activePc)==activePc;' in h
assert 'evidence&external' in h
assert 'external=rawExternal|hookExternal|unknown' in h
assert 'pending.exchange(0,std::memory_order_acq_rel)' in h
assert b.count('REL::WriteSafe(')==3
assert 'WriteProcessMemory' not in b and 'VirtualProtect' not in b
assert 'rawPatch[5]=0x90' in b
assert 'if(!preserve) original(object);' in b
assert 'const bool safe=nativeSafe && before==1u;' in b
assert 'F::preserve(attributed,activePc,safe)' in b
assert 'F::restore(attributed,activePc,nativeSafe,freshPress)' in b
assert 'F::restoreNative(evidence,activePc,nativeSafe,nativePress)' in b
assert '(nativeRestore && nativeCurrent())' in b
assert 'if(!bluetooth) {\n            try {\n                nativePress=' in b
assert 'takeNativePresentation(transport,' in b
assert 'nativeSafe && nativePress && activePc==0 && !(evidence&external)' in h
assert 'NATIVE_ACTION_RESTORED' in b
assert 'sds::edgePcPresentationFrame.epoch()==epoch' in b
assert '_owned=(_owned | (evidence&3u)) & active;' in h
assert 'generation!=_generation || epoch!=_epoch || manager!=_manager' in h
assert 'contextSafe=valid && connected && !alternate && !disabled && enabled && gateOpen' in b
assert 'before==255u && getterSafe' in b and 'g_edgeRestoreHandler.store(0' in b
assert 'raw.Flags&RI_KEY_BREAK' in b and 'RI_MOUSE_RIGHT_BUTTON_DOWN' in b
assert 'g_edgePresentationPresses.takeLanes(rawFrame.presses,in.sample.serial,in.fresh)' in b
assert 'g_edgeRestoreThread.compare_exchange_strong' in b
assert 'sds::edgePcPresentationFrame.clear()' in b
assert 'raw.ExtraInformation==sds::kEdgePcInputTag' in b
assert 'raw.ulExtraInformation==sds::kEdgePcInputTag' in b
assert 'GetProcAddress(user32,"GetRawInputData")' in b
assert 'g_edgePresentationInstalled.store(true' in b
assert '(transportMask!=1u && transportMask!=2u)' in b
assert 'pcInput(transport)' in b and 'pcInput(sds::ConnectionType::Usb)' not in b
assert 'const bool usbValid=!bluetooth' in b and 'const bool shadowValid=bluetooth' in b
assert 'vt==reinterpret_cast<std::uintptr_t>(g_bluetoothShadowVtable.data())' in b
assert 'shadowGetter==base+0x2B75D0u' in b
assert 'readEdgeUsbValue(delegate+0xC0u,shadowHandler) && shadowHandler==handler' in b
assert 'handlerPresent==1u' in b and 'handlerStatus==0' in b and 'shadowStatus==0' in b
assert 'delegateGetter==base+0x2B75D0u' in b
assert 'generation,epoch,manager,transportMask,delegate,shadowEpoch' in b
assert 'transport!=_transport || delegate!=_delegate || shadowEpoch!=_shadowEpoch' in h
assert 'if(bluetooth) return shadowCurrent();' in b
assert 'sds::edgePhase3TransportMask.load(std::memory_order_acquire)!=transportMask' in b
assert 'currentDelegate==delegate' in b and 'currentVtable==vt' in b and '&& currentConnected;' in b
assert 'mixedSnapshotCurrent(generation)' in b
assert 'if (dualSenseMappingInstalled) {' in s and 'g_edgeBtPresentationShadow.store(reinterpret_cast<std::uintptr_t>(shadow)' in s
remove=s[s.index('    void removeBluetoothShadowDelegate() noexcept\n    {'):s.index('    void applyBluetoothInputPresentationDevice(')]
assert remove.index('g_edgeBtPresentationShadow.store(0')<remove.index('destroy(shadow, 1u)')
assert s.count('g_edgeBtPresentationShadow.store(0')==2
assert 'transport=%s shadow=%u valid=%u' in b
# B6: one context-keyed record across both transports and migrating jobs.
assert 'static sds::EdgePcPresentationActivity activity;' in b
assert 'static thread_local sds::EdgePcPresentationActivity' not in b
assert 'btActivity' not in b and 'usbActivity' not in b
assert b.index('activityLock.lock()') < b.index('const auto transportMask=') < b.index('edgePcPresentationFrame.takeRaw()') < b.index('activity.observe(')
assert b.index('activityLock.unlock();',b.index('if(restore) g_edgeRestoreHandler.store')) < b.index('if(!preserve) original(object);')
assert 'activity.reset();\n            activityLock.unlock();' in b

if len(sys.argv)>1:
    report=json.loads(Path(sys.argv[1]).read_text())
    def read(a,n):
        for w in report['code_windows']:
            if w['rva']<=a and a+n<=w['end_rva']:
                return bytes.fromhex(w['hex'])[a-w['rva']:a-w['rva']+n]
        raise ValueError(hex(a))
    for name,a in [('rawContext',0x22d7aaf),('selectContext',0x22d7541),('selectorPrefix',0x22d7570),('selectorDecision',0x22d75d5),('context',0x22d75b6),('getter',0x22fec60),('psGetter',0x2b75d0)]:
        match=re.search(r'array<std::uint8_t,(\d+)> '+name+r'\{([^}]+)\}',b)
        actual=bytes(int(x,16) for x in match[2].split(','))
        assert len(actual)==int(match[1]) and actual==read(a,len(actual)),name
    raw=read(0x22d7ac7,6); sel=read(0x22d7544,5)
    assert raw[:2]==b'\xff\x15' and 0x22d7ac7+6+int.from_bytes(raw[2:],'little',signed=True)==0x3a3fb68
    assert sel[0]==0xe8 and 0x22d7544+5+int.from_bytes(sel[1:],'little',signed=True)==0x22d7570
    assert report['imports'][str(0x3a3fb68)]=='USER32.dll!GetRawInputData'
    print('PASS: seven exact executable signatures, raw import target and selector call target')
print('PASS: scoped calls, fail-open installation, unchanged input buffers, native presentation fallback')
