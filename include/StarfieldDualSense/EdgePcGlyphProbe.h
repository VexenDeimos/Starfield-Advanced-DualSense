#pragma once
#include <StarfieldDualSense/EdgePcOutput.h>
#include <atomic>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>

namespace sds {
// Phase 7 B1: bounded, read-only correlation. Hook counts are evidence,
// not proof of a specific native event's origin. No input policy here.
class EdgePcGlyphProbe {
public:
    enum class Device : unsigned { Keyboard, Mouse };
    struct Counts { std::uint64_t self{}, physical{}, other{}; };
    struct Sample { Counts counts; bool selfChanged; };
    static constexpr unsigned selfBudget=256, externalBudget=128;
    void note(Device device, EdgePcOrigin origin) noexcept {
        auto& d=_devices[static_cast<unsigned>(device)];
        switch(origin) {
        case EdgePcOrigin::Self: d.self.fetch_add(1,std::memory_order_relaxed); break;
        case EdgePcOrigin::Physical: d.physical.fetch_add(1,std::memory_order_relaxed); break;
        case EdgePcOrigin::OtherInjected: d.other.fetch_add(1,std::memory_order_relaxed); break;
        }
    }
    std::optional<Sample> sample(Device device, std::int64_t nowMs) noexcept {
        auto& d=_devices[static_cast<unsigned>(device)];
        const Counts c{d.self.load(std::memory_order_relaxed),d.physical.load(std::memory_order_relaxed),d.other.load(std::memory_order_relaxed)};
        auto previous=d.lastSelf.load(std::memory_order_relaxed);
        // Monotonic CAS: native observer can run on several game threads.
        if(c.self>previous && d.lastSelf.compare_exchange_strong(previous,c.self,std::memory_order_relaxed)) {
            if(take(d.selfSamples,selfBudget)) return Sample{c,true};
        }
        if(!c.physical && !c.other) return {};
        auto last=d.lastExternalMs.load(std::memory_order_relaxed);
        if(nowMs<last || nowMs-last<200) return {};
        auto priorPhysical=d.lastPhysical.load(std::memory_order_relaxed);
        auto priorOther=d.lastOther.load(std::memory_order_relaxed);
        if(c.physical<=priorPhysical && c.other<=priorOther) return {};
        if(!d.lastExternalMs.compare_exchange_strong(last,nowMs,std::memory_order_relaxed)) return {};
        // One external sampler per 200 ms. Never suppress any actual event.
        advance(d.lastPhysical,c.physical); advance(d.lastOther,c.other);
        if(take(d.externalSamples,externalBudget)) return Sample{c,false};
        return {};
    }
    static constexpr std::int64_t millis(std::chrono::steady_clock::time_point now) noexcept {
        return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    }
    // The native event may not retain the Win32 extra-info tag. A byte
    // match is diagnostic only, not authenticated provenance.
    static constexpr int tagOffset(const std::array<std::uint8_t,0x60>& bytes) noexcept {
        for(std::size_t i=0;i+4<=bytes.size();++i) {
            std::uint32_t word=0;
            for(unsigned j=0;j<4;++j) word|=std::uint32_t(bytes[i+j])<<(8*j);
            if(word==kEdgePcInputTag) return static_cast<int>(i);
        }
        return -1;
    }
private:
    static bool take(std::atomic_uint& n,unsigned limit) noexcept {
        auto old=n.load(std::memory_order_relaxed);
        while(old<limit) if(n.compare_exchange_weak(old,old+1,std::memory_order_relaxed)) return true;
        return false;
    }
    static void advance(std::atomic_uint64_t& target,std::uint64_t value) noexcept {
        auto old=target.load(std::memory_order_relaxed);
        while(old<value && !target.compare_exchange_weak(old,value,std::memory_order_relaxed)) {}
    }
    struct Lane {
        std::atomic_uint64_t self{},physical{},other{},lastSelf{},lastPhysical{},lastOther{};
        std::atomic<std::int64_t> lastExternalMs{-200};
        std::atomic_uint selfSamples{},externalSamples{};
    };
    std::array<Lane,2> _devices{};
};
inline EdgePcGlyphProbe edgePcGlyphProbe{};
} // namespace sds
