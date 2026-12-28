#pragma once
#include <StarfieldDualSense/EdgeMappingConfig.h>
#include <atomic>
#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace sds {
// Frame-local evidence only. Neither a timer nor an owned/held mapping is
// proof that a native keyboard/mouse activity flag belongs to SAD.
struct EdgePcPresentationFrame {
    static constexpr std::uint32_t keyboard=1u, mouse=2u;
    static constexpr std::uint32_t rawSelfKeyboard=1u, rawSelfMouse=2u,
        rawExternal=4u, hookSelfKeyboard=8u, hookSelfMouse=16u, hookExternal=32u,
        unknown=64u;
    // Upper bits identify a tagged raw DOWN for a specific PC lane.
    static constexpr std::uint32_t pressBit(std::size_t i) noexcept { return i<kEdgePcPressSlotCount ? 1u<<(8u+i) : 0u; }
    static constexpr std::uint32_t pressMask=((1u<<kEdgePcPressSlotCount)-1u)<<8u;
    static constexpr std::uint32_t external=rawExternal|hookExternal|unknown;
    void note(std::uint32_t bits) noexcept {
        pending.fetch_or(bits,std::memory_order_acq_rel);
        if(bits&external) externalEpoch.fetch_add(1,std::memory_order_acq_rel);
    }
    std::uint64_t epoch() const noexcept { return externalEpoch.load(std::memory_order_acquire); }
    std::uint32_t take() noexcept { return pending.exchange(0,std::memory_order_acq_rel); }
    using RawLanes=std::array<bool,kEdgePcTargetCount>;
    struct RawFrame { std::uint32_t evidence{}; RawLanes presses{}; };
    void noteRaw(std::uint32_t bits,const RawLanes& lanes) noexcept {
        std::scoped_lock lock(rawMutex);
        for(std::size_t i=0;i<lanes.size();++i) rawPresses[i]=rawPresses[i] || lanes[i];
        note(bits);
    }
    RawFrame takeRaw() noexcept {
        std::scoped_lock lock(rawMutex);
        RawFrame out{take(),rawPresses}; rawPresses={}; return out;
    }
    bool clear() const noexcept { return pending.load(std::memory_order_acquire)==0; }
    // Raw packets are observed at the game's actual read site. LL hook
    // evidence can arrive in an earlier selector interval, so self-hook
    // bits are diagnostic only; external hook bits remain a veto.
    static constexpr bool preserve(std::uint32_t evidence,std::uint8_t activePc,
                                   bool nativeSafe) noexcept {
        if(!nativeSafe || !activePc || (activePc&~3u) || (evidence&external)) return false;
        const auto raw=evidence&3u;
        return (raw&activePc)==activePc;
    }
    static constexpr bool restore(std::uint32_t evidence,std::uint8_t activePc,
                                  bool nativeSafe,bool freshPress) noexcept {
        return freshPress && preserve(evidence,activePc,nativeSafe);
    }
    // Native semantic actions produce no tagged PC packets and no physical
    // pad state change. A fresh one-shot HID request is sufficient only
    // when no native PC activity or external/unknown evidence is present.
    static constexpr bool restoreNative(std::uint32_t evidence,std::uint8_t activePc,
                                         bool nativeSafe,bool nativePress) noexcept {
        return nativeSafe && nativePress && activePc==0 && !(evidence&external);
    }
private:
    std::mutex rawMutex; RawLanes rawPresses{};
    std::atomic_uint32_t pending{0};
    std::atomic_uint64_t externalEpoch{0};
};
// Attribute continuous native activity to the raw packet that established
// it. No timer, held-button heuristic or synthetic controller event. Each
// lane loses attribution when native activity ends, context changes, or
// any external/unknown input arrives. Caller serializes shared observations.
struct EdgePcPresentationActivity {
    std::uint32_t observe(std::uint32_t evidence,std::uint8_t active,
                          bool eligible,std::uint64_t generation,
                          std::uint64_t epoch,std::uintptr_t manager,
                          unsigned transport=0,std::uintptr_t delegate=0,
                          std::uint64_t shadowEpoch=0) noexcept {
        using F=EdgePcPresentationFrame;
        if(generation!=_generation || epoch!=_epoch || manager!=_manager ||
            transport!=_transport || delegate!=_delegate || shadowEpoch!=_shadowEpoch) _owned=0;
        _transport=transport; _delegate=delegate; _shadowEpoch=shadowEpoch;
        _generation=generation; _epoch=epoch; _manager=manager;
        if(!eligible || (active&~3u) || (evidence&F::external)) {
            _owned=0; return evidence;
        }
        _owned=(_owned | (evidence&3u)) & active;
        return evidence|_owned;
    }
    void reset() noexcept { _owned=0; }
private:
    std::uint32_t _owned{};
    std::uint64_t _generation{},_epoch{};
    std::uintptr_t _manager{},_delegate{};
    unsigned _transport{};
    std::uint64_t _shadowEpoch{};
};
// Consume a mapping's serial even when no switch is needed or physical
// evidence vetoes it. A held key's auto-repeat cannot acquire presentation.
struct EdgePcPresentationPresses {
    template<std::size_t N>
    bool take(std::uint32_t evidence,const std::array<std::uint64_t,N>& serial,bool fresh,
              const std::array<std::uint8_t,N>& slots) noexcept {
        bool any=false;
        if(!fresh) return false;
        for(std::size_t i=0;i<serial.size();++i) {
            const auto slot=slots[i];
            if((evidence&EdgePcPresentationFrame::pressBit(slot)) ) {
                auto prior=seen[slot].load(std::memory_order_relaxed);
                while(serial[i]>prior) {
                    if(seen[slot].compare_exchange_weak(prior,serial[i],std::memory_order_acq_rel)) {any=true;break;}
                }
            }
        }
        return any;
    }
    bool takeLanes(const EdgePcPresentationFrame::RawLanes& lanes,
                   const std::array<std::uint64_t,kEdgePcTargetCount>& serial,bool fresh) noexcept {
        if(!fresh) return false;
        bool any=false;
        for(std::size_t i=0;i<lanes.size();++i) if(lanes[i]) {
            auto prior=seenLane[i].load(std::memory_order_relaxed);
            while(serial[i]>prior) {
                if(seenLane[i].compare_exchange_weak(prior,serial[i],std::memory_order_acq_rel)) {any=true;break;}
            }
        }
        return any;
    }
private:
    std::array<std::atomic_uint64_t,kEdgePcTargetCount> seenLane{};
    std::array<std::atomic_uint64_t,kEdgePcPressSlotCount> seen{};
};
inline EdgePcPresentationFrame edgePcPresentationFrame{};
}
