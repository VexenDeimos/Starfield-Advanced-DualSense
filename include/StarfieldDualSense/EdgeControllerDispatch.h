#pragma once
#include <StarfieldDualSense/EdgeMappingEngine.h>
#include <StarfieldDualSense/NativeInputInjection.h>
#include <array>
#include <optional>

namespace sds {
// Phase 4 B1 temporary test profile. False restores the exact Phase 3 bindings.
inline constexpr bool kEdgePhase4ControllerTest = true;
enum class EdgeControllerButton : std::uint32_t {
    Triangle=0x1000, DpadDown=0x0040, L3=0x0002, Square=0x8000, Cross=0x4000, Circle=0x2000, DpadUp=0x0010, DpadLeft=0x0080, DpadRight=0x0020, L1=0x0400, R1=0x0800, R3=0x0004, Options=0x0008
};
inline constexpr std::array kEdgeControllerButtons{
    EdgeControllerButton::Triangle,
    EdgeControllerButton::DpadDown,
    EdgeControllerButton::L3,
    EdgeControllerButton::Square,
    EdgeControllerButton::Cross,
    EdgeControllerButton::Circle,
    EdgeControllerButton::DpadUp,
    EdgeControllerButton::DpadLeft,
    EdgeControllerButton::DpadRight,
    EdgeControllerButton::L1,
    EdgeControllerButton::R1,
    EdgeControllerButton::R3,
    EdgeControllerButton::Options};
inline constexpr auto kEdgeControllerCount=kEdgeControllerButtons.size();
using EdgeControllerPhysical=std::array<bool,kEdgeControllerCount>;
inline constexpr std::array<std::uint32_t,kEdgeControllerCount> kEdgeControllerXInput{0x8000,0x0002,0x0040,0x4000,0x1000,0x2000,0x0001,0x0004,0x0008,0x0100,0x0200,0x0080,0x0010};
constexpr bool edgeControllerDpad(std::size_t i) noexcept {return (static_cast<std::uint32_t>(kEdgeControllerButtons[i])&0xF0u)!=0;}
constexpr std::optional<std::size_t> edgeControllerIndex(std::uint32_t id) noexcept {
    for(std::size_t i=0;i<kEdgeControllerButtons.size();++i)
        if(static_cast<std::uint32_t>(kEdgeControllerButtons[i])==id) return i;
    return std::nullopt;
}
constexpr const char* edgeControllerName(std::uint32_t id) noexcept {
    switch(static_cast<EdgeControllerButton>(id)) {
    case EdgeControllerButton::Triangle:return "Triangle";
    case EdgeControllerButton::DpadDown:return "DpadDown";
    case EdgeControllerButton::L3:return "L3";
    case EdgeControllerButton::Square:return "Square";
    case EdgeControllerButton::Cross:return "Cross";
    case EdgeControllerButton::Circle:return "Circle";
    case EdgeControllerButton::DpadUp:return "DpadUp";
    case EdgeControllerButton::DpadLeft:return "DpadLeft";
    case EdgeControllerButton::DpadRight:return "DpadRight";
    case EdgeControllerButton::L1:return "L1";
    case EdgeControllerButton::R1:return "R1";
    case EdgeControllerButton::R3:return "R3";
    case EdgeControllerButton::Options:return "Options";
    default:return "Unknown";
    }
}
constexpr EdgeBindings edgePhase4Bindings() noexcept {
    EdgeBindings b{};
    for(std::size_t i=0;i<b.size();++i) {
        b[i].count=1;
        b[i].targets[0]={EdgeTargetKind::Controller,static_cast<std::uint32_t>(kEdgeControllerButtons[i])};
    }
    return b;
}
struct EdgeControllerSample {
    EdgeControllerPhysical held{};
    std::array<std::uint64_t,kEdgeControllerCount> serial{};
};
constexpr bool edgeDpadDown(std::uint8_t hat) noexcept {return hat==3 || hat==4 || hat==5;}
// A single synthetic cardinal direction, first in stable catalog order.
// A physical hat always wins. All transports use the same arbitration.
constexpr std::optional<std::size_t> edgeMappedDpad(const EdgeControllerSample& mapped) noexcept {
    for(std::size_t i=0;i<kEdgeControllerCount;++i)
        if(edgeControllerDpad(i) && mapped.held[i]) return i;
    return std::nullopt;
}
constexpr std::uint8_t edgeControllerHat(std::size_t i) noexcept {
    switch(kEdgeControllerButtons[i]) {
    case EdgeControllerButton::DpadDown:return 4;
    case EdgeControllerButton::DpadUp:return 0;
    case EdgeControllerButton::DpadLeft:return 6;
    case EdgeControllerButton::DpadRight:return 2;
    default:return 8;
    }
}
constexpr bool edgePhysicalDpad(const EdgeControllerPhysical& physical) noexcept {
    for(std::size_t i=0;i<kEdgeControllerCount;++i) if(edgeControllerDpad(i)&&physical[i]) return true;
    return false;
}
constexpr TouchState edgeMergeBluetoothButtons(TouchState physical, const EdgeControllerSample& mapped) noexcept {
    physical.triangle |= mapped.held[0];
    physical.l3 |= mapped.held[2];
    physical.square |= mapped.held[3];
    physical.cross |= mapped.held[4];
    physical.circle |= mapped.held[5];
    physical.l1 |= mapped.held[9];
    physical.r1 |= mapped.held[10];
    physical.r3 |= mapped.held[11];
    physical.options |= mapped.held[12];
    if(physical.dpad>=8) if(const auto i=edgeMappedDpad(mapped)) physical.dpad=edgeControllerHat(*i);
    return physical;
}
constexpr EdgeControllerPhysical edgePhysicalConflicts(const TouchState& physical) noexcept {
    const auto h=physical.dpad;
    return {physical.triangle,edgeDpadDown(h),physical.l3,physical.square,
        physical.cross,physical.circle,h==0||h==1||h==7,h==5||h==6||h==7,
        h==1||h==2||h==3,physical.l1,physical.r1,physical.r3,physical.options};
}
// USB only: raw gamepad events with no semantic name. Native Starfield resolves
// the current control map. A different physical direction takes priority.
// The actual USB device ID is learned from a real gamepad event, not guessed.
class EdgeUsbControllerDispatch {
public:
    using Clock=std::chrono::steady_clock;
    template<class Emit> void tick(const EdgeControllerSample& sample,bool eligible,
            const EdgeControllerPhysical& physical,bool dpadConflict,std::optional<std::uint32_t> device,
            Clock::time_point now,Emit&& emit) {
        for(std::size_t i=0;i<_lanes.size();++i) {
            auto& l=_lanes[i];
            const bool conflict=physical[i] || (edgeControllerDpad(i) && (dpadConflict || edgePhysicalDpad(physical) || edgeMappedDpad(sample)!=i));
            if(!eligible || !device || conflict) l.blocked=sample.serial[i];
            const bool want=eligible && device && !conflict && sample.held[i] &&
                sample.serial[i] && sample.serial[i]!=l.blocked;
            // Real USB input is independently owned by Starfield. Do not send
            // a synthetic release while the corresponding physical control is down.
            if(l.active && (!want || l.serial!=sample.serial[i] || l.device!=device.value_or(l.device))) {
                if(physical[i]) continue;
                if(emit(frame(i,l.device,false,l.previous,l.previous),true)) l.active=false;
                continue;
            }
            if(!want) continue;
            if(!l.active) {
                if(edgeControllerDpad(i)) {
                    bool other=false;
                    for(std::size_t j=0;j<_lanes.size();++j) if(j!=i && edgeControllerDpad(j) && _lanes[j].active) other=true;
                    if(other) continue;
                }
                if(emit(frame(i,*device,true,0,0),true)) {
                    l.active=true;l.device=*device;l.serial=sample.serial[i];l.start=l.last=now;l.previous=0;
                } else l.blocked=sample.serial[i];
            } else if(now>l.last) {
                const float held=std::chrono::duration<float>(now-l.start).count();
                if(emit(frame(i,l.device,true,held,l.previous),false)) {l.last=now;l.previous=held;}
                else l.blocked=sample.serial[i];
            }
        }
    }
    bool neutral() const noexcept { for(const auto& l:_lanes) if(l.active) return false; return true; }
    template<class Emit> void stop(const EdgeControllerPhysical& physical,Emit&& emit) {
        for(std::size_t i=0;i<_lanes.size();++i) {
            auto& l=_lanes[i];
            if(l.active) {
                l.blocked=l.serial;
                if(!physical[i] && emit(frame(i,l.device,false,l.previous,l.previous),true)) l.active=false;
            }
        }
    }
private:
    struct Lane {bool active{};std::uint32_t device{};std::uint64_t serial{},blocked{};
        Clock::time_point start{},last{};float previous{};};
    static NativeInputEmission frame(std::size_t i,std::uint32_t device,bool down,float held,float previous) noexcept {
        NativeInputEmission e{};
        e.edge=down?NativeInputEdge::Press:NativeInputEdge::Release;
        e.deviceId=device;e.idCode=static_cast<std::int32_t>(kEdgeControllerButtons[i]);
        e.userEvent="";e.status=0;e.value=down?1.0F:0.0F;
        e.heldDownSecs=held;e.previousHeldDownSecs=previous;
        return e;
    }
    std::array<Lane,kEdgeControllerCount> _lanes{};
};
} // namespace sds
