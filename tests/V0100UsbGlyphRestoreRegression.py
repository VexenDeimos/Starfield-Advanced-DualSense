# Build 8 supersedes the Build 7 manager-byte experiment.
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=(root/'src/starfield/Plugin.cpp').read_text()
fn=p[p.index('    // B8: the verified native poll'):p.index('    bool installBluetoothShadowDelegate() noexcept')]
thunk=fn[fn.index('    std::int32_t edgeUsbReadStateThunk'):fn.index('    bool installEdgeUsbNativeMerge')]
install=fn[fn.index('    bool installEdgeUsbNativeMerge'):]
assert 'tryRestoreEdgeUsbGlyph' not in p
assert 'EdgeUsbGlyphRestore.h' not in p
assert '_InterlockedCompareExchange8' not in fn
assert thunk.index('original(device,state)')<thunk.index('edgeMergeUsbNativeButtons')
assert thunk.count('std::memcpy(state,&merged,sizeof(merged))')==1
for k in ['result!=0 || !state','!input.fresh','!=1u','g_ngPlusTransitionActive','edgeUsbNativeIdentity(device,state)','currentPid!=GetCurrentProcessId()','!sds::edgePhase3RuntimeEnabled']:
    assert k in thunk,k
assert 'kEdgeUsbManagerRva = 0x5FD9CD8u' in p
for k in ['0x22FFE64u','0x373C800u','base+kEdgeUsbManagerRva','0x158u','0x4Cu','delegate==object','nativeId==device','connected!=0']:
    assert k in fn,k
for k in ['context!=expectedContext','reader!=expectedReader','free_size()<16u','edgeUsbRelativeCall(site,island)','REL::WriteSafe(site,patch->data(),patch->size())','verify!=*patch']:
    assert k in install,k
assert install.index('g_edgeUsbOriginalRead.store')<install.index('REL::WriteSafe(site')<install.index('g_edgeUsbNativeMergeInstalled.store(true')
for k in ['dispatchEdgeControllerFrame','applyBluetoothInputPresentationDevice','WriteProcessMemory','_InterlockedCompareExchange8','VirtualProtect','g_controller->']:
    assert k not in fn,k
# Raw dispatch and release path cannot operate simultaneously with the native merge.
block=p[p.index('                if (!g_edgeUsbNativeMergeInstalled.load'):p.index('                } // B5 raw-event fallback only')]
assert 'g_edgeUsbControllerDispatch.tick(' in block
stop=p[p.index('    void stopEdgeUsbController() noexcept'):p.index('    void shutdownRuntime() noexcept')]
assert 'g_edgeUsbNativeMergeInstalled.load' in stop
assert p.index('if (!g_gameState->registerSinks())')<p.index('const bool edgeUsbNativeMerge=installEdgeUsbNativeMerge()')
assert p.index('if (config.operatingMode == sds::OperatingMode::ReconnectFixOnly)')<p.index('const bool edgeUsbNativeMerge=installEdgeUsbNativeMerge()')
assert 'g_edgeUsbNativeMergeInstalled.store(true,std::memory_order_release)' in install
print('PASS: B8 scoped original-first state merge, signatures, identity and runtime gates, fallback isolation, B7 manager write removed')
