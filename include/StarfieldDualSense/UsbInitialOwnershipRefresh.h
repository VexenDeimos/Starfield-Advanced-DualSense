#pragma once

#include <array>
#include <chrono>
#include <cstddef>

namespace sds
{
    // Initial attach only. The already validated reattach/handoff policy is
    // independent. All calls to this scheduler occur on the USB owner thread.
    class UsbInitialOwnershipRefresh
    {
    public:
        using Clock = std::chrono::steady_clock;
        inline static constexpr std::array<int, 8> delaysMs{
            500, 1500, 5000, 10000, 20000, 30000, 40000, 60000 };

        void arm(Clock::time_point now) noexcept
        {
            _start = now;
            _next = 0;
        }

        void cancel() noexcept { _next = delaysMs.size(); }
        [[nodiscard]] bool pending() const noexcept { return _next < delaysMs.size(); }

        // Never run a burst of missed scans after a stalled frame. Once the
        // exact writer has been filtered (or the hook is inactive), stop.
        [[nodiscard]] bool takeDue(Clock::time_point now, bool awaitingWriter) noexcept
        {
            if (!awaitingWriter) {
                cancel();
                return false;
            }
            if (!pending() || now - _start < std::chrono::milliseconds(delaysMs[_next])) {
                return false;
            }
            do {
                ++_next;
            } while (pending() && now - _start >= std::chrono::milliseconds(delaysMs[_next]));
            return true;
        }

    private:
        Clock::time_point _start{};
        std::size_t _next{ delaysMs.size() };
    };
}
