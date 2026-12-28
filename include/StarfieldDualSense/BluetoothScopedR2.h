#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>

namespace sds {
    enum class ScopedR2Lane { Runtime, Native, Release, Wait };

    // The runtime tick and the native poll can arrive in either order.
    // Bind the pull to one producer until that producer sees the release.
    // Never hold this lock while invoking Starfield, logging or reading HID.
    class BluetoothScopedR2Route {
        std::mutex mutex_;
        ScopedR2Lane owner_{ScopedR2Lane::Wait};
        bool held_{};
    public:
        ScopedR2Lane select(bool poll, bool shadow, bool legacyNative,
                            bool scoped, bool down) noexcept {
            using Lane=ScopedR2Lane;
            const std::scoped_lock lock(mutex_);
            if (held_ && owner_==Lane::Native && !shadow) {
                // A detached device must never receive another native call.
                // Retire its press once via the ordinary neutral fallback.
                held_=down;
                owner_=Lane::Wait;
                return Lane::Release;
            }
            if (held_ && owner_==Lane::Wait) {
                if (!down) held_=false;
                return Lane::Wait;
            }
            if (shadow && legacyNative) {
                // Preserve the existing Scanner and vehicle timing contract.
                held_=false;
                return Lane::Native;
            }
            const auto selected=held_ ? owner_ :
                (scoped && shadow ? Lane::Native : Lane::Runtime);
            if ((selected==Lane::Native)==poll) {
                owner_=selected;
                held_=down;
            }
            return selected;
        }
        void reset() noexcept {
            const std::scoped_lock lock(mutex_);
            held_=false;
            owner_=ScopedR2Lane::Wait;
        }
    };

    struct ScopedR2Totals {
        unsigned bt{}, usb{}, poll{}, fallback{}, markers{};
    };

    // One summary per ScopeMenu session. Count independent observations,
    // never use the counts or thresholds to initiate a shot.
    class ScopedR2Counter {
        std::atomic_bool open_{false};
        mutable std::mutex mutex_;
        ScopedR2Totals counts_{};
    public:
        bool open() const noexcept { return open_.load(std::memory_order_acquire); }
        bool setScope(bool active, ScopedR2Totals* result=nullptr) noexcept {
            const std::scoped_lock lock(mutex_);
            if (open()==active) return false;
            if (active) counts_={};
            open_.store(active,std::memory_order_release);
            if (result) *result=counts_;
            return true;
        }
        ScopedR2Totals totals() const noexcept {
            const std::scoped_lock lock(mutex_);
            return counts_;
        }
        void physical(bool bluetooth) noexcept {
            const std::scoped_lock lock(mutex_);
            if (open()) ++(bluetooth?counts_.bt:counts_.usb);
        }
        void submitted(bool native) noexcept {
            const std::scoped_lock lock(mutex_);
            if (open()) ++(native?counts_.poll:counts_.fallback);
        }
        void shot() noexcept {
            const std::scoped_lock lock(mutex_);
            if (open()) ++counts_.markers;
        }
    };
    inline ScopedR2Counter& scopedR2Counter() noexcept {
        static ScopedR2Counter counter;
        return counter;
    }

    // Per HID reader. Maintain the latch even outside the scope so a held
    // trigger is not counted twice when the menu opens or closes.
    struct PhysicalR2Trace {
        bool held{};
        void observe(ScopedR2Counter& counter,bool bluetooth,std::uint8_t raw) noexcept {
            if (raw<=8) held=false;
            else if (!held && raw>=32) {
                held=true;
                if (counter.open()) counter.physical(bluetooth);
            }
        }
    };
}
