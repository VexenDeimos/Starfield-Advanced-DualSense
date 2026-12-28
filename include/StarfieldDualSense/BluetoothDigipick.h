#pragma once

#include <StarfieldDualSense/Types.h>
#include <chrono>
#include <cstdint>
#include <cstdlib>

namespace sds
{
    // SecurityMenu only. The runtime thread produces gamepad button edges
    // through the existing Bluetooth bridge. The native poll only masks the
    // corresponding analog input in its copy, never generating a second edge.
    class BluetoothDigipick
    {
        using Clock = std::chrono::steady_clock;
        using Time = Clock::time_point;
        static constexpr auto firstRepeat = std::chrono::milliseconds(500);
        static constexpr auto repeat = std::chrono::milliseconds(100);
        static constexpr auto tap = std::chrono::milliseconds(25);
        static constexpr auto stale = std::chrono::milliseconds(150);

        struct Axis
        {
            bool armed{};
            int direction{};
            Time until{};
            Time next{};
            bool down{};

            int read(std::uint8_t rawX, std::uint8_t rawY, bool busy, bool repeats, Time now) noexcept
            {
                const int x = static_cast<int>(rawX) - 128;
                const int y = static_cast<int>(rawY) - 128;
                const int distance = std::abs(x);
                if (busy) {
                    *this = {};
                    return 0;
                }
                // Require a fresh movement after entry, interruption or a
                // competing button. Separate engage/release thresholds keep
                // small fluctuations from turning a hold into repeated taps.
                if (distance <= 40) {
                    *this = {};
                    armed = true;
                    return 0;
                }
                if (!armed) return 0;
                if (distance < std::abs(y)) {
                    // Crossing the diagonal during a hold is not a second
                    // nudge. Cancel repeats and wait for horizontal neutral.
                    if (direction) *this = {};
                    return 0;
                }

                const int sign = x < 0 ? -1 : 1;
                if (direction != sign) {
                    if (distance < 64) {
                        down = false;
                        direction = 0;
                        return 0;
                    }
                    direction = sign;
                    next = now + firstRepeat;
                    until = now + tap;
                    down = true;
                } else if (down && now >= until) {
                    // Even on a slow frame, publish a release between taps.
                    down = false;
                } else if (repeats && !down && now >= next) {
                    // Keep fractional frame time, never replay missed ticks.
                    next += repeat;
                    if (next <= now) next = now + repeat;
                    until = now + tap;
                    down = true;
                }
                return down ? direction : 0;
            }
        };

        Axis rotation_{};
        Axis selection_{};
        std::uint64_t generation_{};
        Time lastSample_{};
        bool tracking_{};

    public:
        void reset() noexcept { *this = {}; }

        static void maskHorizontal(TouchState& state) noexcept
        {
            // Suppress both copies of a horizontal gesture, including its
            // incidental Y component. Keep deliberate vertical movement.
            auto mask = [](std::uint8_t& x, std::uint8_t& y) {
                if (std::abs(int(x) - 128) >= std::abs(int(y) - 128)) y = 128;
                x = 128;
            };
            mask(state.leftX, state.leftY);
            mask(state.rightX, state.rightY);
        }

        [[nodiscard]] TouchState update(TouchState state, bool securityOpen, bool interactive,
                                        std::uint64_t generation, Time now) noexcept
        {
            if (!securityOpen) {
                reset();
                return state;
            }
            if (!interactive) {
                reset();
                maskHorizontal(state);
                return state;
            }
            if (tracking_ && (now < lastSample_ || now - lastSample_ >= stale)) {
                rotation_ = {};
                selection_ = {};
                if (generation == generation_) {
                    maskHorizontal(state);
                    return state;
                }
            }
            if (!tracking_ || generation != generation_) {
                generation_ = generation;
                lastSample_ = now;
                tracking_ = true;
            }

            const int turn = rotation_.read(state.leftX, state.leftY, state.dpad < 8, true, now);
            const int key = selection_.read(state.rightX, state.rightY, state.l1 || state.r1, false, now);
            maskHorizontal(state);
            if (turn) state.dpad = turn < 0 ? 6 : 2;
            if (key < 0) state.l1 = true;
            if (key > 0) state.r1 = true;
            return state;
        }
    };
}
