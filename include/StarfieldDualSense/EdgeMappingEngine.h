#pragma once

#include <StarfieldDualSense/EdgeButtonProbe.h>
#include <StarfieldDualSense/EdgeCompanionActions.h>
#include <array>
#include <cstdint>
#include <chrono>
#include <span>

namespace sds {
// Transport-independent ownership planner. No OS or game input calls.
// A future game-thread dispatcher must consume the planned transitions.
enum class EdgeTargetKind : std::uint8_t { Keyboard, Mouse, Controller, NativeAction };
struct EdgeTarget {
    EdgeTargetKind kind{};
    std::uint32_t code{};
    friend constexpr bool operator==(const EdgeTarget&, const EdgeTarget&) = default;
};
struct EdgeBinding {
    std::array<EdgeTarget, 3> targets{};
    std::uint8_t count{};
    friend constexpr bool operator==(const EdgeBinding&, const EdgeBinding&) = default;
};
using EdgeBindings = std::array<EdgeBinding, 4>;
// Unlike ordinary controller and keyboard targets, companion actions are
// exclusive to one Edge button. Return all conflicting buttons, regardless
// of TOML order, including when a provider has not loaded yet.
constexpr unsigned edgeDuplicateCompanions(const EdgeBindings& bindings) noexcept {
    unsigned invalid=0;
    for(std::size_t i=0;i<bindings.size();++i) {
        const auto& lhs=bindings[i];
        for(std::size_t j=0;j<lhs.count && j<lhs.targets.size();++j) {
            const auto t=lhs.targets[j];
            if(t.kind!=EdgeTargetKind::NativeAction || !EdgeCompanionActions::isCode(t.code)) continue;
            for(std::size_t k=i+1;k<bindings.size();++k) {
                const auto& rhs=bindings[k];
                for(std::size_t q=0;q<rhs.count && q<rhs.targets.size();++q)
                    if(t==rhs.targets[q]) invalid|=(1u<<i)|(1u<<k);
            }
        }
    }
    return invalid;
}
struct EdgeTransition {
    EdgeTarget target{};
    bool down{};
};
struct EdgeTransitionBatch {
    // 12 releases plus 12 presses is the maximum possible transition set.
    std::array<EdgeTransition, 24> events{};
    std::size_t count{};
    void add(EdgeTarget target, bool down) noexcept { events[count++] = {target, down}; }
    auto begin() const noexcept { return events.begin(); }
    auto end() const noexcept { return events.begin() + count; }
};
class EdgeMappingEngine {
public:
    // Invalid bindings are rejected atomically; no partial configuration.
    static bool valid(const EdgeBindings& bindings) noexcept {
        for (const auto& b : bindings) {
            if (b.count > b.targets.size()) return false;
            for (std::size_t i=0; i<b.count; ++i) {
                if (b.targets[i].kind > EdgeTargetKind::NativeAction) return false;
                for (std::size_t j=0; j<i; ++j)
                    if (b.targets[i] == b.targets[j]) return false;
            }
        }
        return !edgeDuplicateCompanions(bindings);
    }
    bool configure(const EdgeBindings& bindings, EdgeTransitionBatch& out) noexcept {
        out = {};
        if (!valid(bindings)) return false;
        if (bindings == _bindings) return true;
        out = cancel();
        _bindings = bindings;
        return true;
    }
    // Cancellation relinquishes every owned target and invalidates the baseline.
    // Next valid sample establishes a baseline; already-held buttons stay blocked
    // individually until released and pressed again.
    EdgeTransitionBatch cancel() noexcept {
        EdgeTransitionBatch out;
        for (std::size_t i=_activeCount; i>0; --i) out.add(_active[i-1], false);
        _activeCount = 0;
        _haveBaseline = false;
        _blocked = 0;
        return out;
    }
    EdgeTransitionBatch sample(std::uint8_t held) noexcept {
        EdgeTransitionBatch out;
        held &= kEdgeButtonMask;
        if (!_haveBaseline) {
            _haveBaseline = true;
            _blocked = held;
            return out;
        }
        _blocked &= held;
        const auto eligible = static_cast<std::uint8_t>(held & ~_blocked);
        std::array<EdgeTarget, 12> desired{};
        std::size_t desiredCount = 0;
        const auto contains = [](const auto& a, std::size_t n, EdgeTarget t) noexcept {
            for (std::size_t i=0;i<n;++i) if(a[i]==t) return true;
            return false;
        };
        for (std::size_t i=0; i<_bindings.size(); ++i) {
            if (!(eligible & (kEdgeLeftFn << i))) continue;
            const auto& b = _bindings[i];
            for (std::size_t j=0; j<b.count; ++j) {
                const auto t = b.targets[j];
                if (!contains(desired, desiredCount, t)) desired[desiredCount++] = t;
            }
        }
        // Reverse activation order for release, preserve shared ownership even
        // when ownership transfers between buttons in the same report.
        for (std::size_t i=_activeCount; i>0; --i) {
            if (!contains(desired, desiredCount, _active[i-1])) out.add(_active[i-1], false);
        }
        std::size_t kept=0;
        for (std::size_t i=0;i<_activeCount;++i) {
            if (contains(desired, desiredCount, _active[i])) _active[kept++]=_active[i];
        }
        _activeCount=kept;
        for (std::size_t i=0;i<desiredCount;++i) {
            if (!contains(_active, _activeCount, desired[i])) {
                _active[_activeCount++]=desired[i];
                out.add(desired[i], true);
            }
        }
        return out;
    }
    std::size_t activeCount() const noexcept { return _activeCount; }
private:
    EdgeBindings _bindings{};
    std::array<EdgeTarget, 12> _active{};
    std::size_t _activeCount{};
    bool _haveBaseline{};
    std::uint8_t _blocked{};
};

// The session owns the transport/focus/freshness gate. Call tick even when
// a pending overlapped read does not return a report. Never use stale reports
// to restore ownership without a new baseline.
class EdgeMappingSession {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr auto staleAfter=std::chrono::milliseconds(500);
    bool configure(const EdgeBindings& b, EdgeTransitionBatch& out) noexcept {
        return _engine.configure(b,out);
    }
    EdgeTransitionBatch tick(bool focused, Clock::time_point now) noexcept {
        if (!focused || (_haveReport && now-_lastReport>=staleAfter)) {
            _haveReport=false;
            return _engine.cancel();
        }
        return {};
    }
    EdgeTransitionBatch report(std::uint8_t held, bool focused, Clock::time_point now) noexcept {
        if (!focused) return tick(false,now);
        // Caller must deliver tick before report. Handle an expired report here
        // too; the fresh sample is baseline only so it cannot add transitions.
        auto expired=tick(true,now);
        _lastReport=now;
        _haveReport=true;
        auto next=_engine.sample(held);
        if (expired.count) return expired;
        return next;
    }
    EdgeTransitionBatch disconnect() noexcept {
        _haveReport=false;
        return _engine.cancel();
    }
private:
    EdgeMappingEngine _engine{};
    Clock::time_point _lastReport{};
    bool _haveReport{};
};
} // namespace sds
