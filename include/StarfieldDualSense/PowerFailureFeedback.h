#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>

namespace sds::powerFeedback {
    // The release claim remains the source of truth for menu/transport/
    // focus cancellation. This separate single-use ticket only correlates
    // a native HUD spell-failed notification with the selected spell.
    template <class Claim>
    struct Ticket {
        using Clock = std::chrono::steady_clock;
        Claim claim;
        std::uintptr_t player, selected, equipped;
        std::uint32_t form;
        Clock::time_point issued;
    };

    template <class Claim>
    class Authorization {
    public:
        using Clock = std::chrono::steady_clock;
        using Record = Ticket<Claim>;
        static constexpr auto lifetime = std::chrono::milliseconds(250);

        void clear() {
            std::scoped_lock lock(_mutex);
            _pending.reset();
        }

        void arm(Record value) {
            std::scoped_lock lock(_mutex);
            _pending.reset();
            if (value.claim.allowed && value.player && value.selected &&
                value.equipped && value.selected != value.equipped && value.form)
                _pending = value;
        }

        // Only the exact native failure lookup for a mapped, different
        // spell may consume this. Never redirect ordinary equipped input.
        // External live context and mailbox claim checks are still required.
        std::optional<Record> consume(std::uintptr_t player,
                std::uintptr_t resolved, std::uintptr_t equipped,
                std::uint32_t form, Clock::time_point now) {
            std::scoped_lock lock(_mutex);
            if (!_pending) return std::nullopt;
            const auto& p = *_pending;
            if (now < p.issued || now - p.issued >= lifetime) {
                _pending.reset();
                return std::nullopt;
            }
            if (!player || !resolved || !equipped || resolved == equipped ||
                player != p.player || resolved != p.selected ||
                equipped != p.equipped || form != p.form) return std::nullopt;
            auto result = p;
            _pending.reset();
            return result;
        }
    private:
        std::mutex _mutex;
        std::optional<Record> _pending;
    };

    // 1.16.244.0: native HUD event code resolves the failed spell, then
    // compares it with player+0x338. After the comparison, it only sends
    // Hud_OnPlayerSpellCastFailed; it does not calculate cost or cast.
    inline constexpr std::uintptr_t kHudContext = 0x1EC80E8;
    inline constexpr std::uintptr_t kLookupSite = 0x1EC80ED;
    inline constexpr std::uintptr_t kLookup = 0x5DE3B0;
    inline constexpr std::array<std::uint8_t, 114> kHudCode{
        0x48, 0x89, 0x5C, 0x24, 0x20, 0xE8, 0xBE, 0x62, 0x71, 0xFE, 0x48, 0x8B,
        0xD8, 0x48, 0x85, 0xC0, 0x74, 0x54, 0x48, 0x8B, 0x10, 0x48, 0x8B, 0xC8,
        0xFF, 0x92, 0xF8, 0x01, 0x00, 0x00, 0x84, 0xC0, 0x74, 0x44, 0x48, 0x8B,
        0x0D, 0x1F, 0xB1, 0x07, 0x04, 0x48, 0x3B, 0x99, 0x38, 0x03, 0x00, 0x00,
        0x75, 0x34, 0x48, 0x8B, 0x05, 0x2F, 0xEE, 0x08, 0x04, 0x48, 0x85, 0xC0,
        0x74, 0x19, 0x8B, 0x48, 0x14, 0xD1, 0xE9, 0xF6, 0xC1, 0x01, 0x74, 0x0B,
        0x48, 0x8B, 0x48, 0x08, 0xE8, 0x47, 0x2D, 0xA0, 0x00, 0xEB, 0x04, 0x48,
        0x83, 0xC0, 0x18, 0x48, 0x8B, 0x0D, 0xDA, 0x69, 0x32, 0x04, 0x48, 0x8B,
        0xD0, 0xE8, 0x22, 0x84, 0x59, 0xFF, 0x48, 0x8B, 0x5C, 0x24, 0x20, 0x33,
        0xC0, 0x48, 0x83, 0xC4, 0x28, 0xC3,
    };
}
