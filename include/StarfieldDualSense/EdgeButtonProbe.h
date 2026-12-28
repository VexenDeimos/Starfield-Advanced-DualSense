#pragma once

#include <StarfieldDualSense/Types.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string_view>

namespace sds
{
    // Phase 1: observe the four Edge-only bits in the existing full HID
    // reports. Never synthesize an input or modify the report. The common
    // payload starts at byte 1 on USB and byte 2 on enhanced Bluetooth.
    inline constexpr std::uint8_t kEdgeLeftFn = 0x10;
    inline constexpr std::uint8_t kEdgeRightFn = 0x20;
    inline constexpr std::uint8_t kEdgeLeftBack = 0x40;
    inline constexpr std::uint8_t kEdgeRightBack = 0x80;
    inline constexpr std::uint8_t kEdgeButtonMask = 0xF0;

    struct EdgeButtonObservation
    {
        bool baseline{};
        std::uint8_t held{};
        std::uint8_t pressed{};
        std::uint8_t released{};
        std::uint8_t buttons0{};
        std::uint8_t buttons1{};
        std::uint8_t buttons2{};
    };

    class EdgeButtonProbe
    {
    public:
        void reset() noexcept { _previous.reset(); }

        [[nodiscard]] std::optional<EdgeButtonObservation> observe(
            ControllerType type, ConnectionType transport,
            std::span<const std::uint8_t> report) noexcept
        {
            if (type != ControllerType::DualSenseEdge) {
                reset();
                return std::nullopt;
            }
            std::size_t offset{};
            if (transport == ConnectionType::Usb && report.size() == 64 && report[0] == 0x01) {
                offset = 1;
            } else if (transport == ConnectionType::Bluetooth && report.size() == 78 && report[0] == 0x31) {
                offset = 2;
            } else {
                return std::nullopt;
            }
            const auto buttons2 = report[offset + 9];
            const auto held = static_cast<std::uint8_t>(buttons2 & kEdgeButtonMask);
            if (_previous && *_previous == held) {
                return std::nullopt;
            }
            const bool baseline = !_previous.has_value();
            const auto old = _previous.value_or(held);
            _previous = held;
            return EdgeButtonObservation{
                .baseline = baseline,
                .held = held,
                .pressed = static_cast<std::uint8_t>(held & ~old),
                .released = static_cast<std::uint8_t>(old & ~held),
                .buttons0 = report[offset + 7],
                .buttons1 = report[offset + 8],
                .buttons2 = buttons2
            };
        }

        template <class Log>
        void trace(ControllerType type, ConnectionType transport,
            std::span<const std::uint8_t> report, Log&& log) noexcept
        {
            const auto sample = observe(type, transport, report);
            if (!sample) return;
            const auto& s = *sample;
            // Fixed-size formatting avoids heap allocation in the HID loop.
            // One line per change, plus a baseline on each connection.
            char line[384]{};
            const int count = std::snprintf(line, sizeof(line),
                "EDGE PHASE1: transport=%s event=%s held=0x%02X pressed=0x%02X released=0x%02X "
                "FnL=%u FnR=%u BackL=%u BackR=%u rawButtons=%02X/%02X/%02X",
                transport == ConnectionType::Usb ? "USB" : "BT",
                s.baseline ? "BASELINE" : "CHANGE",
                static_cast<unsigned>(s.held), static_cast<unsigned>(s.pressed),
                static_cast<unsigned>(s.released),
                static_cast<unsigned>((s.held & kEdgeLeftFn) != 0),
                static_cast<unsigned>((s.held & kEdgeRightFn) != 0),
                static_cast<unsigned>((s.held & kEdgeLeftBack) != 0),
                static_cast<unsigned>((s.held & kEdgeRightBack) != 0),
                static_cast<unsigned>(s.buttons0), static_cast<unsigned>(s.buttons1),
                static_cast<unsigned>(s.buttons2));
            if (count > 0 && static_cast<std::size_t>(count) < sizeof(line)) {
                try { log(std::string_view(line, static_cast<std::size_t>(count))); }
                catch (...) { /* A probe must not interrupt HID handling. */ }
            }
        }

    private:
        std::optional<std::uint8_t> _previous{};
    };
}
