#include <StarfieldDualSense/EdgePcPresentationFrame.h>
#include <StarfieldDualSense/SpeakerInputActivity.h>
#pragma once
#include <StarfieldDualSense/EdgeMappingConfig.h>
#include <StarfieldDualSense/EdgePcGlyphProbe.h>
#include <Windows.h>
#include <thread>
#include <cstdio>
#include <string_view>

namespace sds {
// The worker owns the low-level hook message queue and every SendInput call.
// It observes configured targets and Alt for focus safety, never blocks physical input, and
// ignores our tagged events. No key history or other keyboard data is logged.
class EdgePcOutputWorker {
public:
    using Log=void(*)(std::string_view) noexcept;
    EdgePcOutputWorker()=default;
    EdgePcOutputWorker(const EdgePcOutputWorker&)=delete;
    void start(Log log,const std::atomic_bool& worldTransition) {
        if(_thread.joinable()) return;
        _log=log;
        _worldTransition=&worldTransition;
        configureLanes(edgeNativeActionMailbox().mappingSnapshot().bindings);
        _thread=std::jthread([this](std::stop_token stop){run(stop);});
    }
    void stop() noexcept {
        if(_thread.joinable()) { _thread.request_stop(); _thread.join(); }
    }
private:
    void configureLanes(const EdgeBindings& bindings) noexcept {
        _configured.fill(false);
        for(const auto& binding:bindings)
            for(std::size_t j=0;j<binding.count;++j)
                if(const auto i=edgePcIndex(binding.targets[j])) _configured[*i]=true;
    }
    static constexpr ULONG_PTR tag=kEdgePcInputTag;
    inline static thread_local EdgePcOutputWorker* current=nullptr;
    static bool foreground() noexcept {
        DWORD pid=0;
        if(const auto hwnd=GetForegroundWindow()) GetWindowThreadProcessId(hwnd,&pid);
        return pid!=0 && pid==GetCurrentProcessId();
    }
    static bool altHeld() noexcept { return (GetAsyncKeyState(VK_MENU)&0x8000)!=0; }
    static LRESULT CALLBACK keyboardHook(int code,WPARAM w,LPARAM l) noexcept {
        if(code==HC_ACTION && current && l) {
            const auto& k=*reinterpret_cast<const KBDLLHOOKSTRUCT*>(l);
            // Aggregate only; no physical key codes, text or positions logged.
            if((w==WM_KEYDOWN || w==WM_SYSKEYDOWN || w==WM_KEYUP || w==WM_SYSKEYUP) && foreground()) {
                const auto origin=edgePcOrigin(k.dwExtraInfo,(k.flags&LLKHF_INJECTED)!=0);
                edgePcGlyphProbe.note(EdgePcGlyphProbe::Device::Keyboard,origin);
                speakerInputActivity().pc(origin==EdgePcOrigin::Physical, w==WM_KEYDOWN || w==WM_SYSKEYDOWN, true);
                edgePcPresentationFrame.note(origin==EdgePcOrigin::Self && (k.flags&LLKHF_INJECTED)!=0 ?
                    EdgePcPresentationFrame::hookSelfKeyboard : EdgePcPresentationFrame::hookExternal);
            }
            // Alt is a conservative pre-switch guard, not a mapped target.
            // No input is emitted from the hook and Alt/Tab remain pass-through.
            if((k.vkCode==VK_MENU || k.vkCode==VK_LMENU || k.vkCode==VK_RMENU) &&
                (w==WM_KEYDOWN || w==WM_SYSKEYDOWN) &&
                edgePcOrigin(k.dwExtraInfo,(k.flags&LLKHF_INJECTED)!=0)==EdgePcOrigin::Physical && foreground())
                current->_focusGuard.noteAltDown();
            if(const auto i=edgePcIndex({EdgeTargetKind::Keyboard,k.vkCode}); i && current->_configured[*i]) {
                if(w==WM_KEYDOWN || w==WM_SYSKEYDOWN || w==WM_KEYUP || w==WM_SYSKEYUP)
                    current->observe(*i,w==WM_KEYDOWN || w==WM_SYSKEYDOWN,k.dwExtraInfo,(k.flags&LLKHF_INJECTED)!=0);
            }
        }
        return CallNextHookEx(nullptr,code,w,l);
    }
    static LRESULT CALLBACK mouseHook(int code,WPARAM w,LPARAM l) noexcept {
        if(code==HC_ACTION && current && l) {
            const auto& m=*reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
            if(foreground()) {
                const auto origin=edgePcOrigin(m.dwExtraInfo,(m.flags&LLMHF_INJECTED)!=0);
                edgePcGlyphProbe.note(EdgePcGlyphProbe::Device::Mouse,origin);
                const bool meaningful = w==WM_MOUSEMOVE || w==WM_LBUTTONDOWN || w==WM_RBUTTONDOWN ||
                    w==WM_MBUTTONDOWN || w==WM_XBUTTONDOWN || w==WM_MOUSEWHEEL || w==WM_MOUSEHWHEEL;
                speakerInputActivity().pc(origin==EdgePcOrigin::Physical, meaningful, true);
                edgePcPresentationFrame.note(origin==EdgePcOrigin::Self && (m.flags&LLMHF_INJECTED)!=0 ?
                    EdgePcPresentationFrame::hookSelfMouse : EdgePcPresentationFrame::hookExternal);
            }
            unsigned vk=0;bool down=false;
            switch(w) {
            case WM_LBUTTONDOWN: down=true; [[fallthrough]];
            case WM_LBUTTONUP: vk=VK_LBUTTON;break;
            case WM_RBUTTONDOWN: down=true; [[fallthrough]];
            case WM_RBUTTONUP: vk=VK_RBUTTON;break;
            case WM_MBUTTONDOWN: down=true; [[fallthrough]];
            case WM_MBUTTONUP: vk=VK_MBUTTON;break;
            case WM_XBUTTONDOWN: down=true; [[fallthrough]];
            case WM_XBUTTONUP:
                if(HIWORD(m.mouseData)==XBUTTON1) vk=VK_XBUTTON1;
                else if(HIWORD(m.mouseData)==XBUTTON2) vk=VK_XBUTTON2;
                break;
            }
            if(const auto i=edgePcIndex({EdgeTargetKind::Mouse,vk}); i && current->_configured[*i])
                current->observe(*i,down,m.dwExtraInfo,(m.flags&LLMHF_INJECTED)!=0);
        }
        return CallNextHookEx(nullptr,code,w,l);
    }
    void observe(std::size_t i,bool down,ULONG_PTR extra,bool injected) noexcept {
        const bool owned=_output.owns(i);
        const auto origin=_output.observe(i,down,extra,injected);
        auto& c=_observed[i];
        if(origin==EdgePcOrigin::Self) ++c.self;
        else if(origin==EdgePcOrigin::OtherInjected) ++c.otherInjected;
        else {
            if(down) ++c.physicalDown; else ++c.physicalUp;
            if(owned && down) ++c.transfers;
        }
    }
    void logObserved() noexcept {
        if(const auto recovered=_output.takeRecovered(); recovered && _log) {
            char text[112]{};
            const int n=std::snprintf(text,sizeof(text),"SAD Edge: recovered stale physical holds=%u",recovered);
            if(n>0 && static_cast<std::size_t>(n)<sizeof(text)) _log(std::string_view(text,static_cast<std::size_t>(n)));
        }
        for(std::size_t i=0;i<kEdgePcTargetCount;++i) {
            auto& c=_observed[i];
            if(!(c.self || c.otherInjected || c.physicalDown || c.physicalUp)) continue;
            char text[240]{};
            const int n=std::snprintf(text,sizeof(text),"EDGE PHASE5 B4 PC OBS: target=%s self=%u otherInjected=%u physicalDown=%u physicalUp=%u transfers=%u owned=%s",
                kEdgePcNames[i],c.self,c.otherInjected,c.physicalDown,c.physicalUp,c.transfers,_output.owns(i)?"yes":"no");
            if(_log && n>0 && static_cast<std::size_t>(n)<sizeof(text)) _log(std::string_view(text,static_cast<std::size_t>(n)));
            c={};
        }
    }
    static bool alreadyDown(std::size_t i) noexcept {
        return (GetAsyncKeyState(static_cast<int>(kEdgePcTargets[i].code))&0x8000)!=0;
    }
    static void pump() noexcept {
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    bool send(std::size_t i,bool down) noexcept {
        // Release owned inputs even when focus has changed; never send a new
        // down into another application. OS foreground changes are not atomic.
        if(down && (!foreground() || _focusGuard.blocksDown(altHeld()) || !edgePhase3RuntimeEnabled.load(std::memory_order_acquire) ||
                _worldTransition->load(std::memory_order_acquire))) return false;
        INPUT in{};
        if(kEdgePcTargets[i].kind==EdgeTargetKind::Keyboard) {
            in.type=INPUT_KEYBOARD;
            const auto scan=MapVirtualKeyW(kEdgePcTargets[i].code,MAPVK_VK_TO_VSC_EX);
            if(!scan || ((scan&0xFF00u)!=0 && (scan&0xFF00u)!=0xE000u)) return false;
            in.ki.wScan=static_cast<WORD>(scan&0xFFu);
            in.ki.dwFlags=KEYEVENTF_SCANCODE|(down?0:KEYEVENTF_KEYUP)|
                ((scan&0xFF00u)==0xE000u?KEYEVENTF_EXTENDEDKEY:0);
            in.ki.dwExtraInfo=tag;
        } else {
            in.type=INPUT_MOUSE;
            switch(kEdgePcTargets[i].code) {
            case VK_LBUTTON: in.mi.dwFlags=down?MOUSEEVENTF_LEFTDOWN:MOUSEEVENTF_LEFTUP;break;
            case VK_RBUTTON: in.mi.dwFlags=down?MOUSEEVENTF_RIGHTDOWN:MOUSEEVENTF_RIGHTUP;break;
            case VK_MBUTTON: in.mi.dwFlags=down?MOUSEEVENTF_MIDDLEDOWN:MOUSEEVENTF_MIDDLEUP;break;
            case VK_XBUTTON1: case VK_XBUTTON2:
                in.mi.dwFlags=down?MOUSEEVENTF_XDOWN:MOUSEEVENTF_XUP;
                in.mi.mouseData=kEdgePcTargets[i].code==VK_XBUTTON1?XBUTTON1:XBUTTON2;break;
            default:return false;
            }
            in.mi.dwExtraInfo=tag;
        }
        SetLastError(0);
        const bool ok=SendInput(1,&in,sizeof(in))==1;
        const auto error=GetLastError();
        // Bound repeated-failure logging. Failed releases stay owned and retry.
        if(ok || !_failure[i]) {
            char text[160]{};
            const int n=std::snprintf(text,sizeof(text),"EDGE PHASE5 B4 PC OUTPUT: target=%s edge=%s result=%s error=%lu",
                kEdgePcNames[i],down?"DOWN":"UP",ok?"OK":"FAILED",static_cast<unsigned long>(error));
            if(_log && n>0 && static_cast<std::size_t>(n)<sizeof(text)) _log(std::string_view(text,static_cast<std::size_t>(n)));
        }
        _failure[i]=!ok;
        return ok;
    }
    void run(std::stop_token stop) noexcept {
        HMODULE module=nullptr;
        current=this;
        pump(); // create this thread's message queue before installing hooks
        const bool moduleOk=GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&keyboardHook),&module)!=FALSE;
        const auto kh=moduleOk?SetWindowsHookExW(WH_KEYBOARD_LL,keyboardHook,module,0):nullptr;
        const auto mh=moduleOk?SetWindowsHookExW(WH_MOUSE_LL,mouseHook,module,0):nullptr;
        if(kh && mh) {
            edgeLiveWorkerReady.store(true,std::memory_order_release);
            if(_log) _log("SAD Edge: physical release recovery active");
            if(_log) _log("SPEAKER PHASE12 B2 PC INPUT: foreground physical keyboard/mouse hooks active; injected input ignored");
            for(std::size_t i=0;i<kEdgePcTargetCount;++i) if(_configured[i]) _output.external(i,alreadyDown(i));
            if(_log) _log("EDGE PHASE5 B4 PC OUTPUT: ACTIVE 32-bit-tag; injected-origin isolation; modifier-first chords; release-first sticky ledger; Alt pre-switch guard; glyph policy deferred");
            if(kEdgePhase6MixedTest && _log) _log("EDGE PHASE6 B1: mixed controller/PC gate ACTIVE; shared cancellation; independent output cadence");
            if(_log) _log("EDGE PHASE7 B6: foreground hook origin evidence ACTIVE; self hook diagnostic only; external veto retained");
            const auto emit=[this](std::size_t i,bool down){return send(i,down);};
            auto nextDiagnostics=std::chrono::steady_clock::now()+std::chrono::seconds(2);
            bool lastBlocked=false, lastFocused=foreground();
            std::uint64_t lastMixedGeneration=0;
            unsigned lastMask=0;
            while(!stop.stop_requested()) {
                pump();
                const auto mask=edgePhase3TransportMask.load(std::memory_order_acquire);
                const auto transport=mask==2u?ConnectionType::Bluetooth:ConnectionType::Usb;
                const bool focused=foreground();
                const bool blocked=_focusGuard.takeBlocked(altHeld());
                if(kEdgePhase6MixedTest) {
                    // A quick Alt tap is latched by the existing hook; even
                    // if foreground never changes, both mapping paths reset.
                    edgeNativeActionMailbox().setMixedBlocked(blocked || !focused ||
                        (mask!=1u && mask!=2u) ||
                        !edgePhase3RuntimeEnabled.load(std::memory_order_acquire) ||
                        _worldTransition->load(std::memory_order_acquire));
                }
                const auto mapping=edgeNativeActionMailbox().mappingSnapshot();
                const auto state=edgeNativeActionMailbox().pcInput(transport);
                const bool focusChanged=blocked!=lastBlocked || focused!=lastFocused;
                if(focusChanged || mask!=lastMask) edgePcPresentationFrame.note(EdgePcPresentationFrame::unknown);
                lastMask=mask;
                const bool ownedBefore=_output.ownsAny();
                lastBlocked=blocked; lastFocused=focused;
                const bool eligible=(mask==1u || mask==2u) && state.fresh && focused && !blocked && !mapping.gate.blocked &&
                    edgePhase3RuntimeEnabled.load(std::memory_order_acquire) &&
                    !_worldTransition->load(std::memory_order_acquire) &&
                    edgePhase3TransportMask.load(std::memory_order_acquire)==mask;
                _output.tick(state.sample,eligible,mask,[&](std::size_t i,bool down){
                    if(down) {
                        // Reject a stale down if a release/handoff won the race
                        // between the worker snapshot and the OS submission.
                        const auto latest=edgeNativeActionMailbox().pcInput(transport);
                        if(edgePhase3TransportMask.load(std::memory_order_acquire)!=mask ||
                            !edgeNativeActionMailbox().mixedSnapshotCurrent(mapping.gate.generation) ||
                            !latest.fresh || !latest.sample.held[i] ||
                            latest.sample.serial[i]!=state.sample.serial[i] ||
                            latest.sample.held!=state.sample.held || latest.sample.serial!=state.sample.serial) return false;
                    }
                    return emit(i,down);
                },alreadyDown);
                if(mapping.pending && !_output.ownsAny()) {
                    if(const auto next=edgeNativeActionMailbox().completeRemap(mapping.pending)) {
                        logObserved();
                        configureLanes(*next);
                        for(std::size_t i=0;i<kEdgePcTargetCount;++i)
                            _output.external(i,_configured[i] && alreadyDown(i));
                        edgePcPresentationFrame.note(EdgePcPresentationFrame::unknown);
                        if(_log) _log("EDGE PHASE9 B1: live mapping committed; old PC and game ownership neutral");
                    }
                }
                // Log after cleanup rather than adding I/O latency before UP.
                if(focusChanged && _log) {
                    char line[192]{};
                    const int n=std::snprintf(line,sizeof(line),"EDGE PHASE5 B4 FOCUS: foreground=%s altGuard=%s ownedBefore=%s ownedAfter=%s",
                        focused?"yes":"no",blocked?"blocked":"clear",ownedBefore?"yes":"no",_output.ownsAny()?"yes":"no");
                    if(n>0 && static_cast<std::size_t>(n)<sizeof(line)) _log(std::string_view(line,static_cast<std::size_t>(n)));
                }
                if(kEdgePhase6MixedTest && _log) {
                    const auto gate=edgeNativeActionMailbox().mixedGate();
                    if(gate.generation!=lastMixedGeneration) {
                        lastMixedGeneration=gate.generation;
                        char line[160]{};
                        const int n=std::snprintf(line,sizeof(line),"EDGE PHASE6 B1 GATE: generation=%llu blocked=%s pcOwned=%s",
                            static_cast<unsigned long long>(gate.generation),gate.blocked?"yes":"no",_output.ownsAny()?"yes":"no");
                        if(n>0 && static_cast<std::size_t>(n)<sizeof(line)) _log(std::string_view(line,static_cast<std::size_t>(n)));
                    }
                }
                if(std::chrono::steady_clock::now()>=nextDiagnostics) {
                    logObserved();
                    nextDiagnostics=std::chrono::steady_clock::now()+std::chrono::seconds(2);
                }
                MsgWaitForMultipleObjects(0,nullptr,FALSE,5,QS_ALLINPUT);
            }
            edgeLiveWorkerReady.store(false,std::memory_order_release);
            if(kEdgePhase6MixedTest) edgeNativeActionMailbox().setMixedBlocked(true);
            // Bounded cleanup even if SendInput fails. Do not emit a release
            // for a physical key/button that took ownership in the meantime.
            for(int i=0;i<8;++i) {
                pump(); _output.tick({},false,0,emit,alreadyDown);
                if(!_output.ownsAny()) break;
                MsgWaitForMultipleObjects(0,nullptr,FALSE,10,QS_ALLINPUT);
            }
            pump();
            logObserved();
            if(_log) _log(_output.ownsAny()?"EDGE PHASE5 B4 PC OUTPUT: STOPPED outstanding release FAILED":
                "EDGE PHASE5 B4 PC OUTPUT: STOPPED owned inputs neutral");
        } else if(_log) _log("EDGE PHASE5 B4 PC OUTPUT: INACTIVE ownership hook installation failed; no input sent");
        if(mh) UnhookWindowsHookEx(mh);
        if(kh) UnhookWindowsHookEx(kh);
        current=nullptr;
    }
    std::jthread _thread;
    EdgePcOutput _output;
    EdgePcFocusGuard _focusGuard;
    std::array<bool,kEdgePcTargetCount> _failure{},_configured{};
    struct Observed { unsigned self{},otherInjected{},physicalDown{},physicalUp{},transfers{}; };
    std::array<Observed,kEdgePcTargetCount> _observed{};
    Log _log{};
    const std::atomic_bool* _worldTransition{};
};
} // namespace sds
