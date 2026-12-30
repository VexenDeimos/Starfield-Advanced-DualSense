#pragma once

#include <StarfieldDualSense/CompanionLed.h>
#include <cstddef>
#include <cstdint>
#include <span>

namespace sds
{
    struct HidOutputOwnershipResult
    {
        bool recognized{ false };
        bool changed{ false };
        std::uint8_t beforeFlags0{ 0 };
        std::uint8_t beforeFlags1{ 0 };
        std::uint8_t afterFlags0{ 0 };
        std::uint8_t afterFlags1{ 0 };
        MuteLed indicatorRequest{ MuteLed::Unmanaged };
        std::uint8_t originalIndicator{ 0 };
        std::uint8_t sentIndicator{ 0 };
        std::uint8_t audioMuteControl{ 0 };
    };

    inline constexpr std::uintptr_t kStarfieldNativeDualSenseWriterRva = 0x3741394u;

    inline HidOutputOwnershipResult stripNativeDualSenseOwnedFields(
        std::span<std::uint8_t> report) noexcept
    {
        constexpr std::size_t kUsbOutputReportSize = 48;
        constexpr std::uint8_t kUsbOutputReportId = 0x02;
        constexpr std::uint8_t kAdaptiveTriggerOwnershipMask = 0x0C;
        constexpr std::uint8_t kMuteIndicatorMask = 0x01;
        constexpr std::uint8_t kLightbarOwnershipMask = 0x04;
        constexpr std::uint8_t kPlayerIndicatorOwnershipMask = 0x10;
        constexpr std::uint8_t kVisualOwnershipMask =
            static_cast<std::uint8_t>(
                kLightbarOwnershipMask |
                kPlayerIndicatorOwnershipMask);

        HidOutputOwnershipResult result{};
        if (report.size() != kUsbOutputReportSize || report[0] != kUsbOutputReportId) {
            return result;
        }

        result.recognized = true;
        result.beforeFlags0 = report[1];
        result.beforeFlags1 = report[2];
        result.afterFlags0 = static_cast<std::uint8_t>(
            result.beforeFlags0 & static_cast<std::uint8_t>(~kAdaptiveTriggerOwnershipMask));
        result.afterFlags1 = static_cast<std::uint8_t>(
            result.beforeFlags1 & static_cast<std::uint8_t>(~kVisualOwnershipMask));
        // Native USB reports can update the light and mic together. Supply the
        // active companion's light value on this path too. Never enable a
        // field the writer omitted or alter its mic/power settings (byte 10).
        result.originalIndicator = report[9];
        result.audioMuteControl = report[10];
        if (result.beforeFlags1 & kMuteIndicatorMask) {
            result.indicatorRequest = companionLedLease.request(CompanionLedLease::Clock::now());
            if (result.indicatorRequest != MuteLed::Unmanaged) {
                report[9] = result.indicatorRequest == MuteLed::On ? 1U : 0U;
            }
        }
        result.sentIndicator = report[9];
        result.changed =
            result.afterFlags0 != result.beforeFlags0 || result.afterFlags1 != result.beforeFlags1 ||
            result.originalIndicator != result.sentIndicator;

        if (result.changed) {
            report[1] = result.afterFlags0;
            report[2] = result.afterFlags1;
        }
        return result;
    }

    inline HidOutputOwnershipResult filterCompetingNativeDualSenseWriteInPlace(
        std::span<std::uint8_t> report,
        bool isTargetDualSenseHandle,
        bool isPluginOwnedHandle,
        std::uintptr_t callerRva) noexcept
    {
        if (!isTargetDualSenseHandle || isPluginOwnedHandle ||
            callerRva != kStarfieldNativeDualSenseWriterRva) {
            return {};
        }
        return stripNativeDualSenseOwnedFields(report);
    }
}
