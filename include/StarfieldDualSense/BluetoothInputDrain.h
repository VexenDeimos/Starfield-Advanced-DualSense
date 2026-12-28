#pragma once

#include <chrono>
#include <cstddef>

namespace sds
{
    // Keep each worker pass bounded even if HID has an unlimited backlog.
    // Consume all observed reports in order; never flush the HID input queue.
    inline constexpr std::size_t kBluetoothInputDrainLimit = 16;
    inline constexpr auto kBluetoothInputDrainBudget = std::chrono::milliseconds(2);

    struct BluetoothInputDrainResult
    {
        std::size_t reports{};
        bool budgetReached{};
    };

    template<class Poll, class Consume, class Clock, class Continue>
    BluetoothInputDrainResult drainBluetoothInput(
        Poll&& poll, Consume&& consume, Clock&& clock, Continue&& keepGoing)
    {
        BluetoothInputDrainResult result{};
        const auto start = clock();
        while (keepGoing()) {
            if (result.reports >= kBluetoothInputDrainLimit ||
                (result.reports != 0 && clock() - start >= kBluetoothInputDrainBudget)) {
                result.budgetReached = true;
                break;
            }
            // Empty means no completed, usable report yet. The backend retains
            // ownership of its pending overlapped read and cancellation.
            const auto input = poll();
            if (!input) break;
            consume(*input);
            ++result.reports;
        }
        return result;
    }
}
