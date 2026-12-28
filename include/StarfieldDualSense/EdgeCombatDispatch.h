#pragma once
#include <StarfieldDualSense/NativeInputInjection.h>
#include <array>

namespace sds {
// Experimental pre-dispatch parity: resolved semantic names are retained,
// but fresh input starts with neutral status and a gamepad debounce identity.
[[nodiscard]] constexpr bool isEdgeCombatSemantic(const NativeInputEmission& e) noexcept {
    return e.deviceType==2 &&
        ((e.idCode==9 && e.userEvent=="SecondaryAttack") ||
         (e.idCode==10 && e.userEvent=="PrimaryAttack"));
}
[[nodiscard]] constexpr std::uint64_t edgeCombatDebounceIdentity(
    std::uint64_t packed, const NativeInputEmission& e) noexcept {
    return isEdgeCombatSemantic(e) ?
        (packed | (static_cast<std::uint64_t>(e.deviceType & 0xFFFFu)<<48u)) : packed;
}
// Game-thread-only held semantic dispatcher. Physical triggers take priority.
// Never resume a cancelled press merely because the context becomes eligible.
struct EdgeCombatSample {
    std::array<bool,2> held{};
    std::array<std::uint64_t,2> serial{};
};
class EdgeCombatDispatch {
public:
    using Clock=std::chrono::steady_clock;
    template<class Emit>
    void tick(const EdgeCombatSample& sample, ConnectionType transport, bool eligible,
              std::array<bool,2> physical, Clock::time_point now, Emit&& emit) {
        for (std::size_t i=0;i<2;++i) {
            auto& lane=_lanes[i];
            const bool changed=lane.active && (lane.transport!=transport || lane.serial!=sample.serial[i]);
            if (!eligible || physical[i]) lane.blocked=sample.serial[i];
            const bool want=eligible && !physical[i] && sample.held[i] && sample.serial[i]!=0 && sample.serial[i]!=lane.blocked;
            if (lane.active && (!want || changed)) {
                // A real trigger that has taken ownership must not receive our
                // synthetic up while physically held. Finish cleanup once neutral.
                if (physical[i] && eligible && lane.transport==transport) continue;
                auto e=frame(i,lane.transport,false,lane.previous,lane.previous);
                if (emit(e)) lane.active=false;
                continue; // never send up/down for the same lane in one tick
            }
            if (!want) continue;
            if (!lane.active) {
                auto e=frame(i,transport,true,0,0);
                if (emit(e)) {
                    lane.active=true; lane.transport=transport; lane.serial=sample.serial[i];
                    lane.start=now; lane.last=now; lane.previous=0;
                } else lane.blocked=sample.serial[i];
            } else if ((i==0 && now>lane.last) ||
                       now-lane.last>=std::chrono::milliseconds(15)) {
                // B7: Aim follows every advancing runtime tick on USB and BT.
                // B6 USB hardware testing validated this cadence; BT parity
                // is under test. Fire retains its 15 ms minimum.
                const auto held=std::chrono::duration<float>(now-lane.start).count();
                auto e=frame(i,transport,true,held,lane.previous);
                if (emit(e)) {lane.previous=held; lane.last=now;}
                else lane.blocked=sample.serial[i];
            }
        }
    }
    bool neutral() const noexcept { for(const auto& l:_lanes) if(l.active) return false; return true; }
    template<class Emit> void stop(Emit&& emit) {
        for (std::size_t i=0;i<2;++i) {
            auto& lane=_lanes[i];
            if (lane.active) {
                lane.blocked=lane.serial;
                if (emit(frame(i,lane.transport,false,lane.previous,lane.previous))) lane.active=false;
            }
        }
    }
private:
    struct Lane {
        bool active{}; ConnectionType transport{}; std::uint64_t serial{},blocked{};
        Clock::time_point start{},last{}; float previous{};
    };
    static NativeInputEmission frame(std::size_t i,ConnectionType transport,bool down,float held,float previous) {
        NativeInputEmission e{};
        e.edge=down?NativeInputEdge::Press:NativeInputEdge::Release;
        e.userEvent=i==0?"SecondaryAttack":"PrimaryAttack";
        e.idCode=i==0?9:10;
        // Captured resolved native events: USB device 1281, BT device 0.
        e.deviceId=transport==ConnectionType::Usb?1281u:0u;
        // The observed PrimaryAttack status=2 is downstream evidence, not
        // proof that a newly produced event should start with status=2.
        e.status=0u;
        e.value=down?1.0F:0.0F; e.heldDownSecs=held; e.previousHeldDownSecs=previous;
        return e;
    }
    std::array<Lane,2> _lanes{};
};
}
