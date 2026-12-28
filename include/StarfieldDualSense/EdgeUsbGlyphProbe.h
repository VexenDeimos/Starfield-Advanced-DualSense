#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>

namespace sds {
// Diagnostic only. The existing semantic observer publishes PC activity;
// the runtime thread owns all sampling and never writes game input state.
inline std::atomic_uint64_t edgeUsbGlyphPcEpoch{0};
class EdgeUsbGlyphProbe {
public:
    using Clock=std::chrono::steady_clock;
    enum class Cause { Baseline, KeyboardMouse, Physical, Mapped };
    struct Sample { unsigned group, phase; Cause cause; unsigned physical, mapped;
        std::uint64_t pcEpoch; long long elapsedMs; };
    static constexpr std::array<unsigned,4> causeLimits{16,16,64,64};
    static constexpr unsigned maxGroups=160;
    static constexpr const char* name(Cause c) noexcept {
        switch(c) {case Cause::Baseline:return "BASELINE";
            case Cause::KeyboardMouse:return "PC";case Cause::Physical:return "PHYSICAL";
            case Cause::Mapped:return "MAPPED";} return "UNKNOWN";
    }
    std::optional<Sample> tick(bool eligible, unsigned physical, unsigned mapped,
            bool edgeActivity, std::uint64_t pcEpoch, Clock::time_point now) noexcept {
        using namespace std::chrono_literals;
        const bool pcChanged=pcEpoch!=_pcEpoch;
        const unsigned rising=physical & ~_physical;
        _pcEpoch=pcEpoch; _physical=physical;
        if(!eligible) { _eligible=false; _phase=3; _lastPc.reset(); return {}; }
        const bool baseline=!_eligible; _eligible=true;
        std::optional<Cause> cause;
        if(edgeActivity) cause=Cause::Mapped;
        else if(!baseline && rising) cause=Cause::Physical;
        else if(pcChanged && (!_lastPc || now-*_lastPc>=500ms)) {
            cause=Cause::KeyboardMouse; _lastPc=now;
        } else if(baseline) cause=Cause::Baseline;
        if(cause && _group<maxGroups && _counts[static_cast<unsigned>(*cause)]<causeLimits[static_cast<unsigned>(*cause)]) {
            ++_counts[static_cast<unsigned>(*cause)];
            ++_group; _cause=*cause; _start=now; _phase=0;
        }
        if(!_group || _phase>=3) return {};
        constexpr std::array delays{0ms,40ms,200ms};
        if(now-_start<delays[_phase]) return {};
        const auto phase=_phase++;
        return Sample{_group,phase,_cause,physical,mapped,pcEpoch,
            std::chrono::duration_cast<std::chrono::milliseconds>(now-_start).count()};
    }
private:
    std::array<unsigned,4> _counts{};
    bool _eligible{}; unsigned _physical{},_group{},_phase{3};
    std::uint64_t _pcEpoch{}; Cause _cause{Cause::Baseline};
    Clock::time_point _start{}; std::optional<Clock::time_point> _lastPc;
};
} // namespace sds
