#pragma once
#include <StarfieldDualSense/EdgeMappingEngine.h>
#include <StarfieldDualSense/EdgeCompanionActions.h>
#include <StarfieldDualSense/EdgeCompanionPad.h>
#include <StarfieldDualSense/EdgePowerCatalog.h>
#include <StarfieldDualSense/GyroAimMailbox.h>
#include <StarfieldDualSense/EdgeCombatDispatch.h>
#include <StarfieldDualSense/EdgeControllerDispatch.h>
#include <StarfieldDualSense/EdgePcOutput.h>
#include <mutex>
#include <atomic>
#include <optional>

namespace sds {
// Only the supported game runtime may consume requests or trace combat semantics.
inline std::atomic_bool edgePhase3RuntimeEnabled{false};
inline std::atomic_bool edgeLiveWorkerReady{false};
inline std::atomic_uint edgePhase3TransportMask{0};
// Nonzero device identity observed in the real USB physical event pipeline.
inline std::atomic_uint edgeUsbObservedDeviceId{0};
constexpr unsigned edgePhase3TransportBit(ConnectionType t) noexcept {
    return t==ConnectionType::Usb ? 1u : t==ConnectionType::Bluetooth ? 2u : 0u;
}
inline std::atomic_bool edgeSpecificPowerReady{false};
// Diagnostic only; incremented under the mailbox lock for suppressed power downs.
inline std::atomic_uint edgePowerArbitrationIgnored{0};
inline constexpr std::array kEdgeNativeActions{EdgeNativeAction::Inventory,EdgeNativeAction::Map,
    EdgeNativeAction::Aim,EdgeNativeAction::Fire,EdgeNativeAction::Missions,EdgeNativeAction::Skills,
    EdgeNativeAction::Powers,EdgeNativeAction::DataMenu,EdgeNativeAction::TogglePOV,EdgeNativeAction::PhotoMode,EdgeNativeAction::UsePower};
inline constexpr std::array kEdgeGyroActions{EdgeNativeAction::GyroToggle,EdgeNativeAction::GyroHold};
constexpr bool edgeGyroAction(EdgeNativeAction action) noexcept {
    return action==EdgeNativeAction::GyroToggle || action==EdgeNativeAction::GyroHold;
}
constexpr EdgeBindings edgePhase3Bindings() noexcept {
    EdgeBindings out{};
    for (std::size_t i=0;i<out.size();++i) {
        out[i].count=1;
        out[i].targets[0]={EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(i+1)};
    }
    return out;
}
constexpr const char* edgeNativeActionName(EdgeNativeAction a) noexcept {
    switch(a) {
    case EdgeNativeAction::Inventory: return "Inventory";
    case EdgeNativeAction::Map: return "Map";
    case EdgeNativeAction::Aim: return "Aim";
    case EdgeNativeAction::Fire: return "Fire";
    case EdgeNativeAction::Missions: return "Missions";
    case EdgeNativeAction::Skills: return "Skills";
    case EdgeNativeAction::Powers: return "Powers";
    case EdgeNativeAction::DataMenu: return "DataMenu";
    case EdgeNativeAction::TogglePOV: return "TogglePOV";
    case EdgeNativeAction::PhotoMode: return "PhotoMode";
    case EdgeNativeAction::UsePower: return "UsePower";
    case EdgeNativeAction::GyroToggle: return "Toggle";
    case EdgeNativeAction::GyroHold: return "Hold";
    default:
        if(const auto* power=edgeSpecificPower(a)) return power->token;
        return "Unknown";
    }
}
constexpr std::optional<InputAction> edgePhase3MenuAction(EdgeNativeAction a) noexcept {
    switch(a) {
    case EdgeNativeAction::Inventory: return InputAction::OpenInventory;
    case EdgeNativeAction::Map: return InputAction::OpenMap;
    case EdgeNativeAction::Missions: return InputAction::OpenMissions;
    case EdgeNativeAction::Skills: return InputAction::OpenSkills;
    case EdgeNativeAction::Powers: return InputAction::OpenPowers;
    case EdgeNativeAction::DataMenu: return InputAction::OpenDataMenu;
    case EdgeNativeAction::TogglePOV: return InputAction::TogglePOV;
    case EdgeNativeAction::PhotoMode: return InputAction::OpenPhotoMode;
    // UsePower is context-gated controller ownership, not a discrete semantic pulse.
    default: return std::nullopt;
    }
}
// Phase 6 B1: both existing output paths share a transport-local report.
// This profile is internal; glyph arbitration and user configuration are later work.
inline constexpr bool kEdgePhase6MixedTest = true;
constexpr EdgeBindings edgePhase6Bindings() noexcept {
    auto b=edgePhase4Bindings();
    b[0]={{kEdgePcTargets[kEdgePcCtrl],b[0].targets[0]},2};
    b[1]={{kEdgePcTargets[kEdgePcCtrl],kEdgePcTargets[0],b[1].targets[0]},3};
    b[2]={{kEdgePcTargets[kEdgePcShift],b[2].targets[0]},2};
    b[3]={{kEdgePcTargets[kEdgePcShift],kEdgePcTargets[2],b[3].targets[0]},3};
    return b;
}
// Phase 7 B4 trial: pure PC on left, unchanged mixed on right.
constexpr EdgeBindings edgePhase7Bindings() noexcept {
    auto b=edgePhase6Bindings();
    b[0]={{kEdgePcTargets[kEdgePcCtrl],kEdgePcTargets[1]},2};
    b[2]={{kEdgePcTargets[kEdgePcShift],kEdgePcTargets[2]},2};
    return b;
}
// HID worker -> game thread: discrete menu requests, activity and held combat state.
class EdgeNativeActionMailbox {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr auto maxAge=std::chrono::milliseconds(250);
    struct Request { EdgeNativeAction action; ConnectionType transport; Clock::time_point when; };
    // A fresh native-action press is presentation evidence, distinct from
    // controller state merging and PC raw input. Only USB needs this route.
    struct NativePresentationRequest { Clock::time_point when; std::uint64_t externalEpoch; };
    struct CombatInput {
        EdgeCombatSample sample{};
        std::array<bool,2> physical{};
        bool fresh{};
    };
    struct ControllerInput {
        EdgeControllerSample sample{};
        EdgeControllerPhysical physical{};
        bool fresh{};
        bool dpadConflict{};
        std::uint64_t mixedGeneration{};
        std::uint64_t specificSerial{};
        bool specificTicketPresent{};
    };
    ControllerInput controllerInput(ConnectionType transport, std::optional<Clock::time_point> at=std::nullopt) {
        std::scoped_lock lock(_mutex);
        if (!edgePhase3TransportBit(transport)) return {};
        const auto& state=_states[index(transport)];
        const auto now=at.value_or(Clock::now());
        const bool fresh=state.reportTime && now>=*state.reportTime &&
            now-*state.reportTime<EdgeMappingSession::staleAfter;
        auto sample=state.controller;
        if(fresh && !_mixedGate.blocked && !edgePhysicalDpad(state.controllerPhysical) && !edgeMappedDpad(sample))
            state.pad.merge(sample,now);
        // Independent ownership: releasing UsePower must not release an
        // explicitly mapped shoulder held by another Edge button.
        if(fresh && !_mixedGate.blocked && state.powerEligible && state.powerHeld) {
            for(auto button:{EdgeControllerButton::L1,EdgeControllerButton::R1}) {
                const auto i=*edgeControllerIndex(static_cast<std::uint32_t>(button));
                if(!sample.held[i]) {sample.held[i]=true;sample.serial[i]=state.powerSerial;}
            }
        }
        const bool specific=fresh && !_mixedGate.blocked &&
            state.powerEligible && state.specificAction && !state.specificConsumed &&
            !state.powerHeld && !shoulderConflict(state) && edgeSpecificPowerReady.load(std::memory_order_acquire);
        return {sample,state.controllerPhysical,fresh,state.controllerDpadConflict,_mixedGate.generation,
            specific?state.specificSerial:0u,
            (_specificTickets[index(transport)].has_value() || ordinaryReleaseBlockedLocked(now,index(transport)))};
    }
    // Published by the existing game-thread on-foot eligibility check.
    // A rejected or cancelled press never becomes active on reopening context.
    // Presentation is independent of casting: safe menus may display PS
    // glyphs on a mapped press, but never receive synthesized shoulders.
    void setPowerContext(ConnectionType transport,bool eligible,bool presentationEligible) {
        std::scoped_lock lock(_mutex);
        for(std::size_t i=0;i<_states.size();++i) {
            auto& state=_states[i];
            const bool current=edgePhase3TransportBit(transport) &&
                i==index(transport) && !_mixedGate.blocked;
            state.powerPresentationEligible=presentationEligible && current;
            state.powerEligible=eligible && state.powerPresentationEligible;
            if(!state.powerEligible) {
                rememberOrdinaryCancellationLocked(state,i);cancelSpecificTicketLocked(i);
                state.powerHeld=false;state.powerSerial=0;state.specificAction.reset();state.specificSerial=0;
            }
        }
    }
    // Native StarbornPower casts on release. A ticket owns the observed
    // synthetic chord until genuine HID release, then a bounded release lease.
    // Cancellation is distinct from normal release; never resurrect a ticket.
    bool markSpecificPowerMerged(std::uint64_t serial,std::uint64_t generation,
                                 std::uint32_t device,Clock::time_point now,ConnectionType transport=ConnectionType::Usb) {
        std::scoped_lock lock(_mutex);
        if(!validPowerDevice(transport,device)) return false;
        const auto i=index(transport);auto& st=_states[i];auto& _specificTicket=_specificTickets[i];
        if(!specificCurrentLocked(serial,generation,now,i) || st.specificConsumed) return false;
        if(_specificTicket && _specificTicket->serial==serial && _specificTicket->generation==generation) {
            auto& tk=*_specificTicket;
            if(tk.cancelled || tk.claimed || tk.released || tk.neutralSeen || tk.device!=device ||
               now<tk.when || now-tk.when>=maxAge) {tk.cancelled=true;st.specificConsumed=true;return false;}
            tk.when=now; // refresh only on actual native merge, not a HID report
            return true;
        }
        // Never replace a still-draining ticket, even if a claim has already
        // begun: its native HUD rejection may still need that authorization.
        if(specificTicketBusyLocked(now,i)) return false;
        _specificTicket=SpecificTicket{*st.specificAction,serial,generation,device,now,std::nullopt,false,false,false};
        return true;
    }
    void noteUsbOrdinaryPowerState(std::uint32_t device,std::uint32_t shoulders) {
        notePowerState(ConnectionType::Usb,device,shoulders);
    }
    void notePowerState(ConnectionType transport,std::uint32_t device,std::uint32_t shoulders) {
        std::scoped_lock lock(_mutex);
        if(!validPowerDevice(transport,device)) return;
        const auto i=index(transport);auto& _specificTicket=_specificTickets[i];auto& _ordinaryRelease=_ordinaryReleases[i];
        // The caller has verified the currently active native USB delegate.
        if(!shoulders && _ordinaryRelease) _ordinaryRelease->neutralSeen=true;
        if(!_specificTicket) return;
        if(_specificTicket->device!=device) {
            // A cancelled old transport/device ticket may drain at the new
            // verified delegate's neutral poll, but never authorize its cast.
            if(!shoulders && _specificTicket->cancelled) _specificTicket->neutralSeen=true;
            return;
        }
        auto& tk=*_specificTicket;
        if(!shoulders) {tk.neutralSeen=true;if(!tk.released) tk.cancelled=true;}
        else if(tk.neutralSeen && shoulders==0xC00u) _specificTicket.reset();
        else if(shoulders) tk.cancelled=true;
    }
    void cancelPowerTicket(ConnectionType transport) {
        if(!edgePhase3TransportBit(transport)) return;
        std::scoped_lock lock(_mutex);
        const auto i=index(transport);cancelSpecificTicketLocked(i);
        auto& st=_states[i];st.specificConsumed=true;
    }
    struct SpecificClaim { EdgeNativeAction action; std::uint64_t serial,generation; bool allowed; ConnectionType transport{ConnectionType::Usb}; };
    std::optional<SpecificClaim> claimSpecificPower(std::uint32_t device,Clock::time_point now,ConnectionType transport=ConnectionType::Usb) {
        std::scoped_lock lock(_mutex);
        if(!validPowerDevice(transport,device)) return std::nullopt;
        const auto i=index(transport);auto& _specificTicket=_specificTickets[i];
        if(!_specificTicket || _specificTicket->device!=device) return std::nullopt;
        auto& tk=*_specificTicket;auto& st=_states[i];
        const bool allowed=!tk.claimed && specificReleaseCurrentLocked(tk,now,i);
        tk.claimed=true;
        if(st.specificSerial==tk.serial) st.specificConsumed=true;
        return SpecificClaim{tk.action,tk.serial,tk.generation,allowed,transport};
    }
    bool specificClaimCurrent(const SpecificClaim& claim,Clock::time_point now) {
        std::scoped_lock lock(_mutex);
        const auto i=index(claim.transport);const auto& _specificTicket=_specificTickets[i];
        return claim.allowed && _specificTicket && _specificTicket->claimed &&
            _specificTicket->serial==claim.serial && _specificTicket->generation==claim.generation &&
            specificReleaseCurrentLocked(*_specificTicket,now,i);
    }
    struct PcInput { EdgePcSample sample{}; bool fresh{}; };
    PcInput pcInput(ConnectionType transport, std::optional<Clock::time_point> at=std::nullopt) {
        std::scoped_lock lock(_mutex);
        if (!edgePhase3TransportBit(transport)) return {};
        const auto& state=_states[index(transport)];
        const auto now=at.value_or(Clock::now());
        const bool fresh=state.reportTime && now>=*state.reportTime &&
            now-*state.reportTime<EdgeMappingSession::staleAfter;
        return {state.pc,fresh};
    }
    // Shared gate: the PC worker advances a generation on either edge of
    // cancellation. The HID session must rebaseline before republishing.
    // Preserve physical state, but immediately invalidate all mapped lanes.
    struct MixedGate { std::uint64_t generation{}; bool blocked{true}; };
    struct MappingSnapshot { EdgeBindings bindings{}; MixedGate gate{}; std::uint64_t pending{}; };
    MappingSnapshot mappingSnapshot() {
        std::scoped_lock lock(_mutex);
        return {_bindings,_mixedGate,_pendingMappingId};
    }
    // Applied bindings only. A pending draft never disables the companion's
    // ordinary shortcut until the two-owner handoff completes.
    bool companionMapped(std::uint32_t code) {
        if(!EdgeCompanionActions::isCode(code)) return false;
        std::scoped_lock lock(_mutex);
        for(const auto& binding:_bindings) {
            for(std::size_t i=0;i<binding.count && i<binding.targets.size();++i)
                if(binding.targets[i]==EdgeTarget{EdgeTargetKind::NativeAction,code}) return true;
        }
        return false;
    }
    // Only the game thread evaluates menus. The optional polling client
    // publishes its own verified transport, independent of plugin load order.
    void setPadContext(ConnectionType transport,bool eligible) {
        std::scoped_lock lock(_mutex);
        for(std::size_t i=0;i<_states.size();++i)
            _states[i].pad.context(eligible && !_mixedGate.blocked && edgePhase3TransportBit(transport)==(1u<<i));
    }
    std::uint32_t pollPad(std::uint32_t provider,unsigned active,std::optional<Clock::time_point> at=std::nullopt) {
        if(provider>=EdgeCompanionActions::capacity) return 0;
        std::scoped_lock lock(_mutex);
        const auto now=at.value_or(Clock::now());
        std::uint32_t result=0;
        for(std::size_t i=0;i<_states.size();++i) {
            auto& state=_states[i];
            if(_mixedGate.blocked || active!=(1u<<i)) {
                state.pad.stop(provider);
                continue;
            }
            const bool fresh=state.reportTime && now>=*state.reportTime &&
                now-*state.reportTime<EdgeMappingSession::staleAfter;
            result=state.pad.poll(provider,now,fresh);
        }
        return result;
    }
    // A press is a one-frame request, never persistent button state. Consume on
    // rejection too, so a menu transition cannot resurrect a previously held key.
    bool takeCompanion(std::uint32_t code,unsigned active,std::optional<Clock::time_point> at=std::nullopt) {
        if(!EdgeCompanionActions::isCode(code)) return false;
        std::scoped_lock lock(_mutex);
        const auto now=at.value_or(Clock::now());
        bool accepted=false;
        for(std::size_t i=0;i<_states.size();++i) {
            auto& state=_states[i];
            for(auto& press:state.companions) {
                if(press.code!=code) continue;
                if(!_mixedGate.blocked && active==(1u<<i) &&
                   now>=press.when && now-press.when<std::chrono::milliseconds(150) &&
                   state.reportTime && now>=*state.reportTime &&
                   now-*state.reportTime<EdgeMappingSession::staleAfter) accepted=true;
                press={};
            }
        }
        return accepted;
    }
    // Startup precedes all consumers. Live changes are a two-owner barrier:
    // cancel immediately; commit only after game and PC owners are neutral.
    void initializeBindings(const EdgeBindings& b) {
        std::scoped_lock lock(_mutex); _bindings=b;
    }
    bool requestBindings(const EdgeBindings& b) {
        if(!EdgeMappingEngine::valid(b)) return false;
        std::scoped_lock lock(_mutex);
        if(b==(_pendingMappingId?_requestedBindings:_bindings)) return false;
        _requestedBindings=b; _pendingMappingId=++_mappingSerial; _gameAck=0;
        _mixedGate.blocked=true; ++_mixedGate.generation;
        clearMappedLocked();
        return true;
    }
    void acknowledgeGameNeutral(std::uint64_t id) {
        std::scoped_lock lock(_mutex);
        if(id && id==_pendingMappingId) _gameAck=id;
    }
    // Called exclusively by PC owner after its release ledger is neutral.
    std::optional<EdgeBindings> completeRemap(std::uint64_t id) {
        std::scoped_lock lock(_mutex);
        if(!id || id!=_pendingMappingId || _gameAck!=id) return std::nullopt;
        _bindings=_requestedBindings; _pendingMappingId=0;
        ++_mixedGate.generation; clearMappedLocked();
        return _bindings; // gate remains blocked until worker installs lane filter
    }
    MixedGate mixedGate() {
        std::scoped_lock lock(_mutex);
        return _mixedGate;
    }
    bool mixedSnapshotCurrent(std::uint64_t generation) {
        std::scoped_lock lock(_mutex);
        return !_mixedGate.blocked && generation==_mixedGate.generation;
    }
    void setMixedBlocked(bool blocked) {
        std::scoped_lock lock(_mutex);
        blocked=blocked || _pendingMappingId!=0;
        if (_mixedGate.blocked==blocked) return;
        _mixedGate.blocked=blocked;
        gyroAimMailbox().cancelEdge(ConnectionType::Usb);
        gyroAimMailbox().cancelEdge(ConnectionType::Bluetooth);
        ++_mixedGate.generation;
        _pending.reset();
        for(std::size_t i=0;i<_states.size();++i) {rememberOrdinaryCancellationLocked(_states[i],i);cancelSpecificTicketLocked(i);}
        for(auto& state:_states) {
            state.pc={}; state.controller={}; state.combat={}; state.activity.reset(); state.nativePresentation.reset();
            state.companions={}; state.pad={};
            state.powerEligible=false;state.powerPresentationEligible=false;state.powerHeld=false;state.powerSerial=0;
            state.specificAction.reset();state.specificSerial=0;state.specificConsumed=false;
        }
    }
    bool publishMixedReport(ConnectionType transport,const TouchState& input,
                            const EdgeTransitionBatch& batch,Clock::time_point now,
                            MixedGate gate, std::optional<std::uint64_t> presentationEpoch=std::nullopt) {
        if (!edgePhase3TransportBit(transport)) return false;
        std::scoped_lock lock(_mutex);
        if (gate.generation!=_mixedGate.generation || gate.blocked!=_mixedGate.blocked) return false;
        publishReportLocked(transport,input,gate.blocked?EdgeTransitionBatch{}:batch,now,presentationEpoch);
        return true;
    }
    // Edge-only, transport-local snapshot. Do not reuse ControllerManager's
    // Bluetooth-only replay state. Publish physical state and mapping edges
    // under one lock so the game thread sees a coherent HID report.
    void publishReport(ConnectionType transport, const TouchState& input,
                       const EdgeTransitionBatch& batch, Clock::time_point now) {
        if (!edgePhase3TransportBit(transport)) return;
        std::scoped_lock lock(_mutex);
        publishReportLocked(transport,input,batch,now);
    }
private:
    void publishReportLocked(ConnectionType transport,const TouchState& input,
                             const EdgeTransitionBatch& batch,Clock::time_point now,
                             std::optional<std::uint64_t> presentationEpoch=std::nullopt) {
        auto& state=_states[index(transport)];
        state.physical={input.l2>12u || input.l2Button, input.r2>12u || input.r2Button};
        state.controllerPhysical=edgePhysicalConflicts(input);
        state.controllerDpadConflict=input.dpad<8 && !edgeDpadDown(input.dpad);
        if(!state.reportTime || now<*state.reportTime ||
           now-*state.reportTime>=EdgeMappingSession::staleAfter) {
            cancelSpecificTicketLocked(index(transport));
            state.pad.context(false);
        }
        if(input.dpad<8) state.pad.conflict();
        state.reportTime=now;
        // MappingEngine emits releases before presses in a single HID report.
        // Do not let that ordering hand the shared chord to another power
        // without a native neutral poll. A fresh down on a later report is required.
        const bool powerOwnedAtReportStart=state.powerHeld || state.specificAction.has_value();
        for (const auto& event:batch) {
            const bool accepted=publishLocked(transport,event,now,powerOwnedAtReportStart);
            if(accepted && transport==ConnectionType::Usb && presentationEpoch && event.down &&
                event.target.kind==EdgeTargetKind::NativeAction)
                state.nativePresentation=NativePresentationRequest{now,*presentationEpoch};
        }
        if(shoulderConflict(state) || state.powerHeld) {
            cancelSpecificTicketLocked(index(transport));
            if(state.specificAction) {state.specificAction.reset();state.specificSerial=0;state.specificConsumed=true;}
        }
    }
public:
    CombatInput combatInput(ConnectionType transport, std::optional<Clock::time_point> at=std::nullopt) {
        std::scoped_lock lock(_mutex);
        if (!edgePhase3TransportBit(transport)) return {};
        const auto& state=_states[index(transport)];
        const auto now=at.value_or(Clock::now());
        const bool fresh=state.reportTime && now>=*state.reportTime &&
            now-*state.reportTime<EdgeMappingSession::staleAfter;
        return {state.combat,state.physical,fresh};
    }
    bool publish(ConnectionType transport, const EdgeTransition& event, Clock::time_point now) {
        if (!edgePhase3TransportBit(transport)) return false;
        std::scoped_lock lock(_mutex);
        return publishLocked(transport,event,now);
    }
private:
    bool publishLocked(ConnectionType transport, const EdgeTransition& event, Clock::time_point now,
                       bool powerOwnedAtReportStart=false) {
        auto& state=_states[index(transport)];
        if (const auto i=edgePcIndex(event.target)) {
            state.pc.held[*i]=event.down;
            if(event.down) state.pc.serial[*i]=++_serial;
            // PC lanes do not request native presentation; mixed controller lanes
            // retain the existing native presentation path. Phase 7 owns PC glyph policy.
            return true;
        }
        if (event.target.kind==EdgeTargetKind::Controller) {
            const auto i=edgeControllerIndex(event.target.code);
            if (!i) return false;
            if(event.down && edgeControllerDpad(*i)) state.pad.conflict();
            state.controller.held[*i]=event.down;
            if(event.down) {state.activity=now;state.controller.serial[*i]=++_serial;}
            return true;
        }
        if (event.target.kind!=EdgeTargetKind::NativeAction) return false;
        if(EdgeCompanionActions::isCode(event.target.code)) {
            const auto action=edgeCompanionActions().row(event.target.code);
            if(_mixedGate.blocked || !action.mod) return false;
            if(action.padMask) {
                const bool accepted=state.pad.transition(action,event.down,now,event.down?++_serial:0u,
                    edgePhysicalDpad(state.controllerPhysical) || edgeMappedDpad(state.controller).has_value());
                // A safe menu can acknowledge a fresh press even though the
                // gameplay gate refused the hold. Leave the provider state
                // alone and use the existing USB and Bluetooth glyph paths.
                const bool present=event.down && (accepted || state.powerPresentationEligible);
                if(present) state.activity=now;
                return present;
            }
            if(!event.down) return false;
            // A bound action can occupy at most one lane. Multiple presses
            // before a single game poll coalesce into a single request.
            CompanionPress* freeSlot=nullptr;
            for(auto& press:state.companions) {
                if(press.code==event.target.code) { freeSlot=&press; break; }
                if(!press.code) freeSlot=&press;
            }
            if(!freeSlot) return false;
            *freeSlot={event.target.code,now};
            state.activity=now;
            return true;
        }
        const auto action=static_cast<EdgeNativeAction>(event.target.code);
        if(edgeGyroAction(action)) {
            if(_mixedGate.blocked) return false;
            // This action never enters Starfield's native menu/combat/power
            // queue. The motion mailbox owns its gameplay/freshness gate.
            gyroAimMailbox().edgeAction(transport,action==EdgeNativeAction::GyroToggle,event.down);
            if(event.down) state.activity=now;
            return true; // native presentation evidence, including safe menus
        }
        const auto i=index(transport);auto& _specificTicket=_specificTickets[i];auto& _ordinaryRelease=_ordinaryReleases[i];
        if(edgeSpecificPowerForm(action)) {
            if(!event.down) {
                if(state.specificAction==action) {
                    if(_specificTicket && _specificTicket->serial==state.specificSerial) {
                        auto& tk=*_specificTicket;
                        if(!tk.cancelled && !tk.claimed && !tk.neutralSeen && !tk.released &&
                           specificCurrentLocked(tk.serial,tk.generation,now,i) && now>=tk.when && now-tk.when<maxAge)
                            tk.released=now;
                        else tk.cancelled=true;
                    }
                    state.specificAction.reset();state.specificSerial=0;
                }
                return true;
            }
            if(_mixedGate.blocked || !state.powerPresentationEligible) return false;
            state.activity=now;
            // The actual transport-specific game-facing producer must arm the ticket.
            if(state.powerEligible && edgeSpecificPowerReady.load(std::memory_order_acquire)) {
                if(powerOwnedAtReportStart || state.powerHeld || state.specificAction ||
                   specificTicketBusyLocked(now,i) || ordinaryReleaseBlockedLocked(now,i)) {
                    ++edgePowerArbitrationIgnored;
                } else if(!shoulderConflict(state)) {
                    state.specificAction=action;state.specificConsumed=false;state.specificSerial=++_serial;
                }
            }
            return true;
        }
        if(action==EdgeNativeAction::UsePower) {
            if(!event.down) {
                if(state.powerHeld && edgeSpecificPowerReady.load(std::memory_order_acquire))
                    _ordinaryRelease=OrdinaryRelease{now,false};
                state.powerHeld=false;state.powerSerial=0;return true;
            }
            if(_mixedGate.blocked || !state.powerPresentationEligible) return false;
            if(state.powerHeld || state.specificAction ||
               (state.powerEligible &&
                (powerOwnedAtReportStart || specificTicketBusyLocked(now,i)))) {
                if(state.powerEligible) ++edgePowerArbitrationIgnored;
                return false;
            }
            // A presentation-only press uses the same one-shot native request
            // as other Edge actions. Never defer casting until a menu closes.
            state.activity=now;
            if(state.powerEligible) {state.powerHeld=true;state.powerSerial=++_serial;}
            return true;
        }
        if (event.down) state.activity=now;
        if (action==EdgeNativeAction::Aim || action==EdgeNativeAction::Fire) {
            const auto i=action==EdgeNativeAction::Aim?0u:1u;
            state.combat.held[i]=event.down;
            if(event.down) state.combat.serial[i]=++_serial;
            return true;
        }
        if (!event.down || !edgePhase3MenuAction(action)) return false;
        _pending=Request{action,transport,now};
        return true;
    }
public:
    void cancel(ConnectionType transport) {
        if (!edgePhase3TransportBit(transport)) return;
        std::scoped_lock lock(_mutex);
        gyroAimMailbox().cancelEdge(transport);
        if (_pending && _pending->transport==transport) _pending.reset();
        rememberOrdinaryCancellationLocked(_states[index(transport)],index(transport));cancelSpecificTicketLocked(index(transport));
        _states[index(transport)]={};
    }
    void clear() {
        std::scoped_lock lock(_mutex);
        gyroAimMailbox().cancelEdge(ConnectionType::Usb);
        gyroAimMailbox().cancelEdge(ConnectionType::Bluetooth);
        _pending.reset(); _states={}; _specificTickets={}; _ordinaryReleases={};
    }
    EdgeCombatSample combat(ConnectionType transport) {
        std::scoped_lock lock(_mutex);
        return edgePhase3TransportBit(transport)?_states[index(transport)].combat:EdgeCombatSample{};
    }
    // Consume once, even if vetoed. No delayed glyph takeover after a real
    // PC input, gate reset, stale report, disconnect or context change.
    bool takeNativePresentation(ConnectionType transport, bool eligible, std::uint64_t generation,
                                std::uint64_t externalEpoch, Clock::time_point now) {
        if(transport!=ConnectionType::Usb) return false;
        std::scoped_lock lock(_mutex);
        auto& state=_states[index(transport)];
        const auto request=state.nativePresentation; state.nativePresentation.reset();
        return eligible && !_mixedGate.blocked && generation==_mixedGate.generation &&
            request && request->externalEpoch==externalEpoch && now>=request->when &&
            now-request->when<maxAge && state.reportTime && now>=*state.reportTime &&
            now-*state.reportTime<EdgeMappingSession::staleAfter;
    }
    bool takeActivity(ConnectionType transport, bool eligible, Clock::time_point now) {
        std::scoped_lock lock(_mutex);
        if (!edgePhase3TransportBit(transport)) return false;
        auto& activity=_states[index(transport)].activity;
        auto t=activity; activity.reset();
        return eligible && t && now>=*t && now-*t<maxAge;
    }
    std::optional<Request> take(ConnectionType transport, bool eligible, Clock::time_point now) {
        std::scoped_lock lock(_mutex);
        auto request=_pending;
        _pending.reset();
        if (!eligible || !request || request->transport!=transport || now<request->when ||
            now-request->when>=maxAge) return std::nullopt;
        return request;
    }
private:
    struct CompanionPress { std::uint32_t code{}; Clock::time_point when{}; };
    struct State {
        // At most one semantic action per physical Edge button.
        std::array<CompanionPress,4> companions{};
        EdgeCompanionPad pad{};
        EdgeCombatSample combat{};
        EdgePcSample pc{};
        EdgeControllerSample controller{};
        bool powerEligible{},powerPresentationEligible{},powerHeld{};
        std::uint64_t powerSerial{};
        std::optional<EdgeNativeAction> specificAction;
        std::uint64_t specificSerial{};
        bool specificConsumed{};
        EdgeControllerPhysical controllerPhysical{};
        bool controllerDpadConflict{};
        std::array<bool,2> physical{};
        std::optional<Clock::time_point> reportTime;
        std::optional<Clock::time_point> activity;
        std::optional<NativePresentationRequest> nativePresentation;
    };
    struct SpecificTicket {
        EdgeNativeAction action;
        std::uint64_t serial,generation;
        std::uint32_t device;
        Clock::time_point when;
        std::optional<Clock::time_point> released;
        bool claimed,neutralSeen,cancelled;
    };
    // Native UsePower is deliberately unchanged when used alone. Only the
    // transition from ordinary mapped UsePower to a specific mapped power
    // must wait for a neutral native sample and the existing 250ms lease.
    struct OrdinaryRelease { Clock::time_point when; bool neutralSeen; };
    std::array<std::optional<OrdinaryRelease>,2> _ordinaryReleases{};
    bool ordinaryReleaseBlockedLocked(Clock::time_point now,std::size_t i) const noexcept {
        const auto& _ordinaryRelease=_ordinaryReleases[i];
        return _ordinaryRelease && (!_ordinaryRelease->neutralSeen || now<_ordinaryRelease->when ||
            now-_ordinaryRelease->when<maxAge);
    }
    void rememberOrdinaryCancellationLocked(const State& st,std::size_t i) noexcept {
        auto& _ordinaryRelease=_ordinaryReleases[i];
        if(st.powerHeld && edgeSpecificPowerReady.load(std::memory_order_acquire))
            _ordinaryRelease=OrdinaryRelease{Clock::now(),false};
    }
    bool specificTicketBusyLocked(Clock::time_point now,std::size_t i) const noexcept {
        const auto& _specificTicket=_specificTickets[i];
        if(!_specificTicket) return false;
        const auto& tk=*_specificTicket;
        return !tk.neutralSeen || (!tk.cancelled && tk.released &&
            (now<*tk.released || now-*tk.released<maxAge));
    }
    static bool shoulderConflict(const State& st) noexcept {
        constexpr auto l=*edgeControllerIndex(0x0400u),r=*edgeControllerIndex(0x0800u);
        return st.controllerPhysical[l] || st.controllerPhysical[r] || st.controller.held[l] || st.controller.held[r];
    }
    bool specificCurrentLocked(std::uint64_t serial,std::uint64_t generation,Clock::time_point now,std::size_t i) const noexcept {
        const auto& st=_states[i];
        return serial && !_mixedGate.blocked && generation==_mixedGate.generation && st.powerEligible &&
            st.specificAction && st.specificSerial==serial && !st.powerHeld && !shoulderConflict(st) &&
            st.reportTime && now>=*st.reportTime && now-*st.reportTime<EdgeMappingSession::staleAfter &&
            edgeSpecificPowerReady.load(std::memory_order_acquire);
    }
    void cancelSpecificTicketLocked(std::size_t i) noexcept {
        if(_specificTickets[i]) _specificTickets[i]->cancelled=true;
    }
    bool specificReleaseCurrentLocked(const SpecificTicket& tk,Clock::time_point now,std::size_t i) const noexcept {
        const auto& st=_states[i];
        return !tk.cancelled && tk.released && tk.neutralSeen && now>=*tk.released &&
            now-*tk.released<maxAge && !_mixedGate.blocked && tk.generation==_mixedGate.generation &&
            st.powerEligible && !st.powerHeld && !st.specificAction && !shoulderConflict(st) &&
            st.reportTime && now>=*st.reportTime && now-*st.reportTime<EdgeMappingSession::staleAfter &&
            edgeSpecificPowerReady.load(std::memory_order_acquire);
    }
    std::array<std::optional<SpecificTicket>,2> _specificTickets{};
    static constexpr bool validPowerDevice(ConnectionType t,std::uint32_t device) noexcept {
        return (t==ConnectionType::Usb && device!=0) || (t==ConnectionType::Bluetooth && device==0);
    }
    static constexpr std::size_t index(ConnectionType t) { return t==ConnectionType::Bluetooth?1:0; }
    void clearMappedLocked() {
        gyroAimMailbox().cancelEdge(ConnectionType::Usb);
        gyroAimMailbox().cancelEdge(ConnectionType::Bluetooth);
        _pending.reset();
        for(std::size_t i=0;i<_states.size();++i) {rememberOrdinaryCancellationLocked(_states[i],i);cancelSpecificTicketLocked(i);}
        for(auto& state:_states) {
            state.pc={}; state.controller={}; state.combat={}; state.activity.reset(); state.nativePresentation.reset();
            state.companions={}; state.pad={};
            state.powerEligible=false;state.powerPresentationEligible=false;state.powerHeld=false;state.powerSerial=0;
            state.specificAction.reset();state.specificSerial=0;state.specificConsumed=false;
        }
    }
    EdgeBindings _bindings{},_requestedBindings{};
    std::uint64_t _mappingSerial{},_pendingMappingId{},_gameAck{};
    std::array<State,2> _states{};
    MixedGate _mixedGate{};
    std::uint64_t _serial{};
    std::mutex _mutex;
    std::optional<Request> _pending;
};
inline EdgeNativeActionMailbox& edgeNativeActionMailbox() {
    static EdgeNativeActionMailbox instance;
    return instance;
}
} // namespace sds
