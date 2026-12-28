#pragma once
// SAD v090 independent ship triggers: native action + player firing event.
#include <array>
#include <chrono>
#include <cstdint>
#include <mutex>

namespace sds {
enum class ShipTriggerSide : std::uint8_t { None, Left, Right, Other };
// Numeric values are also the payload of ShipL2WeaponFired.
enum class ShipTriggerFamily : std::uint8_t { None, Ballistic, Laser, Particle, Missile, EM };

class ShipDualTriggerRouter {
public:
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;
    using Side = ShipTriggerSide;
    using Family = ShipTriggerFamily;
    void setPilot(bool active) {
        std::scoped_lock lock(mutex_);
        pilot_ = active;
        resetInputs(); bindings_ = {};
    }
    void setMenu(bool blocked, bool invalidateBindings = false) {
        std::scoped_lock lock(mutex_);
        if (blocked != blocked_ || blocked) resetInputs();
        blocked_ = blocked;
        // A ship loadout can be edited in Data Menu. Keep only hints for
        // an overlapping pull. The next isolated press can reassign a source.
        if (invalidateBindings)
            for (auto& b : bindings_) b.provisional = true;
    }
    void setCinematic(bool active) {
        std::scoped_lock lock(mutex_);
        cinematic_ = active; resetInputs();
    }
    void disconnect() {
        std::scoped_lock lock(mutex_);
        resetInputs(); bindings_ = {};
    }
    // The BT mirror can report 3..12/255 after a trigger has already released.
    // Filter only the resolved ship trigger observer, leaving game input intact.
    static constexpr bool nativeDown(Side side, float value, bool bluetooth) noexcept {
        const bool trigger = side == Side::Left || side == Side::Right;
        return value > (bluetooth && trigger ? releaseThreshold / 255.0F : 0.0F);
    }
    void input(Side side, bool down, Time now) {
        if (side == Side::None) return;
        std::scoped_lock lock(mutex_);
        if (!pilot_ || blocked_ || cinematic_) return;
        auto& lane = lanes_[index(side)];
        if (!down) {
            if (lane.physicalDown) lane.revoked = true;
            release(lane, now);
        } else if (!lane.down) {
            lane.down = true;
            lane.pressed = now;
            if (!lane.recovered) lane.firstShot = lane.lastShot = {};
            lane.recovered = lane.revoked = false;
        }
    }
    // HID never creates a shot. Record actual overlap and revoke stale input.
    void physical(Side side, std::uint8_t value, Time now, bool bluetooth = false) {
        if (side != Side::Left && side != Side::Right) return;
        std::scoped_lock lock(mutex_);
        if (!pilot_ || blocked_ || cinematic_) return;
        auto& lane = lanes_[index(side)];
        if (now < lane.sample || now < lane.pressed) return;
        lane.sample = now;
        if (value >= 24u && !lane.physicalDown) {
            lane.physicalDown = true;
            lane.physicalStart = now;
            lane.revoked = false;
        } else if (value <= releaseThreshold && (lane.physicalDown || bluetooth)) {
            lane.physicalDown = false;
            release(lane, now);
        }
    }
    Side shot(std::uint32_t id, std::uint64_t object, Family family, Time now, bool* overlapRecovery = nullptr) {
        if (overlapRecovery) *overlapRecovery = false;
        using namespace std::chrono_literals;
        std::scoped_lock lock(mutex_);
        if (!pilot_ || blocked_ || cinematic_ || !id || !object || family == Family::None)
            return Side::None;

        Binding* known = nullptr;
        Binding* free = nullptr;
        for (auto& b : bindings_) {
            if (b.id == id && b.object == object) { known = &b; break; }
            if (!b.id && !free) free = &b;
        }
        const auto eligible = [&](Side side) {
            const auto& l = lanes_[index(side)];
            return l.down && now >= l.pressed;
        };
        const auto held = [&](Side side) {
            const auto& l = lanes_[index(side)];
            // The HID thread may have advanced while a sound callback waited.
            return l.physicalDown && now >= l.physicalStart && now - l.sample <= 80ms;
        };
        const auto recentRelease = [&](Side side) {
            const auto released = lanes_[index(side)].released;
            return released != Time{} && (now < released || now - released < 180ms);
        };
        const bool dual = held(Side::Left) && held(Side::Right);
        const bool third = eligible(Side::Other) || recentRelease(Side::Other);
        Side side = Side::None;
        bool recovered = false;

        if (known && known->side != Side::Other) {
            auto& own = lanes_[index(known->side)];
            const auto other = opposite(known->side);
            // The semantic observer can miss the second press. Only an exact
            // previously identified firing cue may follow a missing input,
            // with an established opposite pull and two fresh physical holds.
            // Once matched, it may continue until its own physical release.
            if (!eligible(known->side) && !third && !own.revoked && held(known->side) &&
                (own.recovered || (dual && established(other, own.physicalStart)))) {
                side = known->side;
                recovered = true;
            }
        }
        if (side == Side::None && known && !known->provisional) {
            if (!eligible(known->side)) return Side::None;
            side = known->side;
        }
        if (side == Side::None) {
            if (!known && !free) return Side::None;
            const bool left = eligible(Side::Left);
            const bool right = eligible(Side::Right);
            if (eligible(Side::Other)) {
                if (left || right || dual) return Side::None;
                side = Side::Other;
            } else if (left != right && !dual) {
                side = left ? Side::Left : Side::Right;
                // Never learn the first shot of a second gun on a long-held
                // first trigger while its native down is still in flight.
                if (held(opposite(side)) || lanes_[index(side)].lastShot != Time{}) return Side::None;
            } else if (left && right && dual && !third) {
                // With both native actions down, only the newly pressed
                // trigger can gain a new source. A simultaneous start, two
                // established guns, or a third group is ambiguous.
                for (auto candidate : {Side::Left,Side::Right}) {
                    const auto& lane = lanes_[index(candidate)];
                    if (lane.lastShot == Time{} && now - lane.pressed <= 180ms &&
                        established(opposite(candidate), lane.pressed)) side = candidate;
                }
                if (side == Side::None) return Side::None;
            } else return Side::None;
            for (auto candidate : {Side::Left,Side::Right,Side::Other})
                if (candidate != side && recentRelease(candidate)) return Side::None;
        }
        if (side == Side::Other) {
            *(known ? known : free) = {id, object, side};
            return Side::None;
        }
        auto& lane = lanes_[index(side)];
        if (lane.lastShot != Time{} && (now < lane.lastShot || now - lane.lastShot < 20ms))
            return Side::None;
        *(known ? known : free) = {id, object, side};
        lane.recovered = recovered;
        if (overlapRecovery) *overlapRecovery = recovered;
        if (lane.firstShot == Time{}) lane.firstShot = now;
        lane.lastShot = now;
        return side;
    }
private:
    static constexpr std::uint8_t releaseThreshold = 12u;
    struct Lane {
        bool down{}, physicalDown{}, recovered{}, revoked{};
        Time pressed{}, released{}, firstShot{}, lastShot{}, physicalStart{}, sample{};
    };
    static void release(Lane& lane, Time now) {
        if ((!lane.down && !lane.recovered) || now < lane.pressed) return;
        lane.down = lane.recovered = false;
        lane.released = now;
        lane.firstShot = lane.lastShot = {};
    }
    static constexpr Side opposite(Side side) {
        return side == Side::Left ? Side::Right : Side::Left;
    }
    bool established(Side side, Time before) const {
        const auto& first = lanes_[index(side)];
        return first.down && first.firstShot != Time{} && first.firstShot < before;
    }
    struct Binding { std::uint32_t id{}; std::uint64_t object{}; Side side{Side::None}; bool provisional{}; };
    static constexpr unsigned index(Side side) { return static_cast<unsigned>(side)-1; }
    void resetInputs() { lanes_ = {}; }
    std::mutex mutex_;
    bool pilot_{}, blocked_{}, cinematic_{};
    std::array<Lane,3> lanes_{};
    std::array<Binding,128> bindings_{};
};
// One instance shared by native semantic observer, plugin and HID worker.
inline ShipDualTriggerRouter& shipDualTriggerRouter() {
    static ShipDualTriggerRouter router;
    return router;
}
}
