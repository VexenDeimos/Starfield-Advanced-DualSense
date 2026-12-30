#pragma once

#include <StarfieldDualSense/Types.h>
#include <atomic>
#include <chrono>
#include <cstdint>

namespace sds
{
    // A companion publishes state on its game thread. Only SAD's existing
    // controller worker submits HID output. Expire a missing publisher.
    class CompanionLedLease
    {
    public:
        using Clock = std::chrono::steady_clock;
        using Time = Clock::time_point;

        void publish(unsigned mode, Time now) noexcept
        {
            if (mode > 2U) return;
            // Keep mode and expiration in a single atomic snapshot.
            const auto expiry = millis(now) + 2000U;
            _state.store(mode ? (expiry << 2U) | mode : 0U, std::memory_order_relaxed);
        }

        [[nodiscard]] MuteLed request(Time now) const noexcept
        {
            const auto state = _state.load(std::memory_order_relaxed);
            return (state >> 2U) > millis(now) ?
                static_cast<MuteLed>(state & 3U) : MuteLed::Unmanaged;
        }

    private:
        static std::uint64_t millis(Time now) noexcept
        {
            return static_cast<std::uint64_t>(std::chrono::duration_cast<
                std::chrono::milliseconds>(now.time_since_epoch()).count());
        }
        std::atomic<std::uint64_t> _state{0};
    };

    inline CompanionLedLease companionLedLease;

    // ABI v1. 0 = release, 1 = off, 2 = steady on.
    inline void companionMuteLed(unsigned mode) noexcept
    {
        companionLedLease.publish(mode, CompanionLedLease::Clock::now());
    }

    // Reassert once after a physical Mute transition, even when a menu
    // refused the action or the platform also toggled its own indicator.
    class CompanionLedInput
    {
    public:
        using Time = CompanionLedLease::Time;
        void observe(bool down, Time now) noexcept
        {
            if (down == _down) return;
            _down = down;
            _settle = now + std::chrono::milliseconds(100);
        }

        bool reassert(MuteLed request, Time now) noexcept
        {
            if (request == MuteLed::Unmanaged) _settle = {};
            if (_settle == Time{} || now < _settle) return false;
            _settle = {};
            return true;
        }

    private:
        bool _down{};
        Time _settle{};
    };

    // A device can latch the on state. Clear it once before giving up
    // ownership, including during an orderly controller shutdown.
    constexpr MuteLed nextMuteLed(MuteLed previous, MuteLed request) noexcept
    {
        return previous == MuteLed::On && request == MuteLed::Unmanaged ?
            MuteLed::Off : request;
    }

    inline void resetControllerOutput(OutputState& state) noexcept
    {
        const auto led = nextMuteLed(state.muteLed, MuteLed::Unmanaged);
        state = {};
        state.muteLed = led;
    }
}
