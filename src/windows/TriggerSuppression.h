#pragma once
#include <StarfieldDualSense/TriggerSuppressionAPI.h>
#include <StarfieldDualSense/Types.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>

namespace sds::trigger_api
{
    // Process-lifetime slots. Tokens are never recycled, even after the request
    // expires. No callback, plugin-owned state or controller handle crosses the ABI.
    class Registry
    {
    public:
        [[nodiscard]] Token acquire() noexcept
        {
            auto n = count_.load(std::memory_order_relaxed);
            while (n < maxClients) {
                if (count_.compare_exchange_weak(n, n + 1, std::memory_order_relaxed)) {
                    return n + 1;
                }
            }
            return 0;
        }

        [[nodiscard]] bool set(Token id, std::uint32_t mask, std::uint32_t ttlMs,
                               std::uint64_t nowMs) noexcept
        {
            if (id == 0 || id > count_.load(std::memory_order_relaxed) ||
                (mask & ~both) || ((mask == 0) != (ttlMs == 0)) ||
                ttlMs > maxLifetimeMs || nowMs > (UINT64_MAX >> 2) - ttlMs) {
                return false;
            }
            // Publish deadline and mask together so the worker cannot combine
            // the mask from an old request with the deadline from its replacement.
            const auto word = mask ? (((nowMs + ttlMs) << 2) | mask) : 0;
            slots_[id - 1].store(word, std::memory_order_release);
            return true;
        }

        [[nodiscard]] std::uint32_t active(std::uint64_t nowMs) const noexcept
        {
            const auto count = count_.load(std::memory_order_relaxed);
            std::uint32_t mask = 0;
            for (Token i = 0; i < count && mask != both; ++i) {
                const auto word = slots_[i].load(std::memory_order_acquire);
                if ((word >> 2) > nowMs) {
                    mask |= static_cast<std::uint32_t>(word & both);
                }
            }
            // Read-only expiry. Never clear a concurrent renewal.
            return mask;
        }

    private:
        static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
        std::atomic<Token> count_{0};
        std::array<std::atomic<std::uint64_t>, maxClients> slots_{};
    };

    inline std::uint64_t ticks(std::chrono::steady_clock::time_point t) noexcept
    {
        return static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count());
    }

    inline void suppress(OutputState& output, std::uint32_t mask) noexcept
    {
        if (mask & left) output.leftTrigger = {};
        if (mask & right) output.rightTrigger = {};
    }
}
