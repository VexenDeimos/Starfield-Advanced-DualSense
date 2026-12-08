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
        if (invalidateBindings) bindings_ = {};
    }
    void setCinematic(bool active) {
        std::scoped_lock lock(mutex_);
        cinematic_ = active; resetInputs();
    }
    void disconnect() {
        std::scoped_lock lock(mutex_);
        resetInputs(); bindings_ = {};
    }
    void input(Side side, bool down, Time now) {
        if (side == Side::None) return;
        std::scoped_lock lock(mutex_);
        if (!pilot_ || blocked_ || cinematic_) return;
        auto& lane = lanes_[index(side)];
        if (lane.down == down) return;
        lane.down = down;
        if (down) { lane.pressed = now; lane.lastShot = {}; }
        else lane.released = now;
    }
    // HID can revoke a previously observed held trigger, never authorize one.
    void physical(Side side, std::uint8_t value, Time now) {
        if (side != Side::Left && side != Side::Right) return;
        std::scoped_lock lock(mutex_);
        if (!pilot_ || blocked_ || cinematic_) return;
        auto& lane = lanes_[index(side)];
        if (value >= 24u) lane.physicalDown = true;
        else if (value <= 12u && lane.physicalDown) {
            lane.physicalDown = false;
            if (lane.down && now >= lane.pressed) { lane.down = false; lane.released = now; }
        }
    }
    Side shot(std::uint32_t id, std::uint64_t object, Family family, Time now) {
        using namespace std::chrono_literals;
        std::scoped_lock lock(mutex_);
        if (!pilot_ || blocked_ || cinematic_ || !id || !object || family == Family::None)
            return Side::None;
        // Bind exact (event, object) pairs, not weapon families or fixed object IDs.
        // Never transfer a known object's shot to the other trigger after release.
        Binding* known = nullptr;
        Binding* free = nullptr;
        for (auto& b : bindings_) {
            if (b.id == id && b.object == object) { known = &b; break; }
            if (!b.id && !free) free = &b;
        }
        auto eligible = [&](Side side) {
            const auto& l = lanes_[index(side)];
            return l.down && now >= l.pressed;
        };
        Side side = Side::None;
        if (known) {
            side = known->side;
            if (!eligible(side)) return Side::None;
        } else {
            unsigned active = 0;
            for (auto candidate : {Side::Left,Side::Right,Side::Other}) {
                if (eligible(candidate)) { ++active; side = candidate; }
            }
            if (active != 1 || !free) return Side::None;
            // An unknown delayed post after another group's release must not
            // be learned by the remaining held trigger.
            for (auto candidate : {Side::Left,Side::Right,Side::Other}) {
                if (candidate == side) continue;
                const auto released = lanes_[index(candidate)].released;
                if (released != Time{} && (now < released || now - released < 180ms))
                    return Side::None;
            }
            *free = {id, object, side};
        }
        if (side == Side::Other) return Side::None;
        auto& lane = lanes_[index(side)];
        if (lane.lastShot != Time{} && (now < lane.lastShot || now-lane.lastShot < 20ms))
            return Side::None;
        lane.lastShot = now;
        return side;
    }
private:
    struct Lane { bool down{}, physicalDown{}; Time pressed{}, released{}, lastShot{}; };
    struct Binding { std::uint32_t id{}; std::uint64_t object{}; Side side{Side::None}; };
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
