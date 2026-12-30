#pragma once
#include <StarfieldDualSense/BluetoothScopedR2.h>
#include <StarfieldDualSense/EdgeMappingConfig.h>
#include <StarfieldDualSense/SpeakerInputActivity.h>
#include <StarfieldDualSense/GyroAimMailbox.h>
#include <StarfieldDualSense/EdgePcPresentationFrame.h>
#include <Windows.h>
#include <cstdio>
#include <string_view>

namespace sds {
// Phase 3: same validated ownership session, discrete native menu requests
// cross to the game thread. Aim/Fire held state crosses through the same mailbox.
class EdgeMappingDiagnostic {
public:
    EdgeMappingDiagnostic() noexcept {
        // First report installs the active mailbox snapshot.
    }
    template<class Log>
    void poll(ControllerType type, ConnectionType transport, Log&& log) noexcept {
        if (type!=ControllerType::DualSenseEdge) return;
        edgePhase3TransportMask.fetch_or(edgePhase3TransportBit(transport),std::memory_order_relaxed);
        const bool focused=foreground();
        if (!_knownFocus || focused!=_focused) {
            _knownFocus=true; _focused=focused;
            if (!focused) {
                _speakerInput.reset();
                gyroAimMailbox().suspend(transport);
                cancel(transport);
            }
            line(log,transport,focused?"FOCUS_GAINED":"FOCUS_LOST",nullptr);
        }
        auto batch=_session.tick(focused,EdgeMappingSession::Clock::now());
        if (batch.count) cancel(transport);
        emit(batch,log,transport,focused?"STALE_REPORT":"FOCUS_LOST");
    }
    template<class Log>
    void report(ControllerType type, ConnectionType transport,
                std::span<const std::uint8_t> data, const TouchState& input, Log&& log) noexcept {
        // Observe every parsed report before smoothing, mapping or coalescing.
        if (transport==ConnectionType::Bluetooth || transport==ConnectionType::Usb)
            _physicalR2Trace.observe(scopedR2Counter(),transport==ConnectionType::Bluetooth,input.r2);
        // Existing HID-owner callback, both standard and Edge controllers.
        // Passive diagnostics only; never modify the parsed input or dispatch.
        if (type!=ControllerType::DualSenseEdge) {
            const bool focused = foreground();
            if (type==ControllerType::DualSense) speakerInputActivity().dualSense(_speakerInput.observe(input,0,focused),focused);
            if (focused)
                gyroAimMailbox().report(type,transport,data,input);
            else
                gyroAimMailbox().suspend(transport);
            return;
        }
        std::size_t off;
        if (transport==ConnectionType::Usb && data.size()==64 && data[0]==1) off=1;
        else if (transport==ConnectionType::Bluetooth && data.size()==78 && data[0]==0x31) off=2;
        else return;
        poll(type,transport,log);
        const auto now=EdgeMappingSession::Clock::now();
        speakerInputActivity().dualSense(_speakerInput.observe(input,data[off+9]&kEdgeButtonMask,_focused),_focused);
        // Reuse Edge's existing foreground check; no extra HID or focus polling.
        if (_focused)
            gyroAimMailbox().report(type,transport,data,input);
        else
            gyroAimMailbox().suspend(transport);
        const auto mapping=edgeNativeActionMailbox().mappingSnapshot();
        const auto gate=mapping.gate;
        if(kEdgePhase6MixedTest && gate.generation!=_mixedGeneration) {
            emit(_session.disconnect(),log,transport,"MIXED_GATE_RESET");
            EdgeTransitionBatch ignored;
            (void)_session.configure(mapping.bindings,ignored);
            _mixedGeneration=gate.generation;
        }
        const auto presentationEpoch=edgePcPresentationFrame.epoch();
        auto batch=_session.report(data[off+9]&kEdgeButtonMask,_focused &&
            (!kEdgePhase6MixedTest || !gate.blocked),now);
        if (_focused && edgePhase3RuntimeEnabled.load(std::memory_order_relaxed)) {
            try {
                if(kEdgePhase6MixedTest) {
                    if(!edgeNativeActionMailbox().publishMixedReport(transport,input,batch,now,gate,presentationEpoch)) {
                        (void)_session.disconnect();
                        return;
                    }
                } else edgeNativeActionMailbox().publishReport(transport,input,batch,now);
            }
            catch (...) {}
        }
        {
            const auto ignored=edgePowerArbitrationIgnored.load(std::memory_order_relaxed);
            if(ignored!=_lastPowerArbitrationIgnored) {
                _lastPowerArbitrationIgnored=ignored;
                char message[160]{};
                const int count=std::snprintf(message,sizeof(message),
                    "EDGE PHASE9 B15 POWER ARBITRATION: transport=%s suppressedDownsTotal=%u; no queued cast",transport==ConnectionType::Usb?"USB":"BT",ignored);
                if(count>0 && static_cast<std::size_t>(count)<sizeof(message)) {
                    try { log(std::string_view(message,static_cast<std::size_t>(count))); } catch (...) {}
                }
            }
        }
        emit(batch,log,transport,"REPORT");
    }
    template<class Log>
    void disconnect(ConnectionType transport, Log&& log) noexcept {
        gyroAimMailbox().suspend(transport);
        _physicalR2Trace={};
        _speakerInput.reset();
        if (_knownFocus) {
            cancel(transport);
            if(transport==ConnectionType::Usb) edgeUsbObservedDeviceId.store(0,std::memory_order_relaxed);
            edgePhase3TransportMask.fetch_and(~edgePhase3TransportBit(transport),std::memory_order_relaxed);
        }
        emit(_session.disconnect(),log,transport,"DISCONNECT");
        if (_knownFocus) line(log,transport,"RESET",nullptr);
        _knownFocus=false;
        _focused=false;
    }
private:
    PhysicalR2Trace _physicalR2Trace{};
    unsigned _lastPowerArbitrationIgnored{};
    static void cancel(ConnectionType transport) noexcept {
        try { edgeNativeActionMailbox().cancel(transport); } catch (...) {}
    }
    static bool foreground() noexcept {
        DWORD pid=0;
        const auto hwnd=GetForegroundWindow();
        if (hwnd) GetWindowThreadProcessId(hwnd,&pid);
        return pid!=0 && pid==GetCurrentProcessId();
    }
    template<class Log>
    static void line(Log& log, ConnectionType transport, const char* reason,
                     const EdgeTransition* event) noexcept {
        char buf[240]{};
        const char* path=transport==ConnectionType::Usb?"USB":"BT";
        if(event) if(const auto i=edgePcIndex(event->target)) {
            const int count=std::snprintf(buf,sizeof(buf),
                "EDGE PHASE5 B4: transport=%s reason=%s edge=%s target=%s",
                path,reason,event->down?"DOWN":"UP",kEdgePcNames[*i]);
            if(count>0 && static_cast<std::size_t>(count)<sizeof(buf)) {
                try { log(std::string_view(buf,static_cast<std::size_t>(count))); } catch (...) {}
            }
            return;
        }
        if(event && event->target.kind==EdgeTargetKind::Controller) {
            const int count=std::snprintf(buf,sizeof(buf),
                "EDGE PHASE4 B1: transport=%s reason=%s edge=%s button=%s id=0x%04X",
                path,reason,event->down?"DOWN":"UP",edgeControllerName(event->target.code),
                static_cast<unsigned>(event->target.code));
            if(count>0 && static_cast<std::size_t>(count)<sizeof(buf)) {
                try { log(std::string_view(buf,static_cast<std::size_t>(count))); } catch (...) {}
            }
            return;
        }
        if(event && event->target.kind==EdgeTargetKind::NativeAction &&
           EdgeCompanionActions::isCode(event->target.code)) {
            const auto row=edgeCompanionActions().row(event->target.code);
            const int count=std::snprintf(buf,sizeof(buf),"Edge companion %s %s %s %s %s",
                path,reason,event->down?"DOWN":"UP",row.id?row.id:"unknown",row.mod?"registered":"unavailable");
            if(count>0 && static_cast<std::size_t>(count)<sizeof(buf)) {
                try { log(std::string_view(buf,static_cast<std::size_t>(count))); } catch (...) {}
            }
            return;
        }
        int n=event?std::snprintf(buf,sizeof(buf),
            "EDGE PHASE3: transport=%s reason=%s edge=%s action=%s mode=%s",
            path,reason,event->down?"DOWN":"UP",
            edgeNativeActionName(static_cast<EdgeNativeAction>(event->target.code)),
            edgePhase3MenuAction(static_cast<EdgeNativeAction>(event->target.code))?"menu-request":"combat-held"):
            std::snprintf(buf,sizeof(buf),"EDGE PHASE3: transport=%s event=%s",path,reason);
        if(n>0 && static_cast<std::size_t>(n)<sizeof(buf)) {
            try { log(std::string_view(buf,static_cast<std::size_t>(n))); } catch (...) {}
        }
    }
    template<class Log>
    static void emit(const EdgeTransitionBatch& batch, Log& log, ConnectionType transport, const char* reason) noexcept {
        for(const auto& event:batch) {
            line(log,transport,reason,&event);
            // The report path publishes atomically before logging; cleanup only logs.
        }
    }
    SpeakerPhysicalInput _speakerInput{};
    EdgeMappingSession _session{};
    std::uint64_t _mixedGeneration{};
    bool _knownFocus{};
    bool _focused{};
};
}
