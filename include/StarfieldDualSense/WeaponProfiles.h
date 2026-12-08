#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace sds
{
    enum class WeaponIntensity : std::uint8_t
    {
        Light,
        Normal,
        Heavy,
        VeryHeavy
    };

    enum class WeaponTriggerFamily : std::uint8_t
    {
        BallisticHandgun,
        BallisticRapid,
        BallisticRifle,
        PrecisionBallistic,
        Shotgun,
        HeavyBallistic,
        Launcher,
        Magnetic,
        Laser,
        Particle,
        SustainedEnergy,
        EM,
        Melee
    };

    enum class WeaponCadenceClass : std::uint8_t
    {
        Single,
        Rapid,
        ReceiverAware,
        Precision,
        Shotgun,
        Launcher,
        Charge,
        Sustained,
        Melee
    };

    // L2 is independent of the existing R2/haptics weapon tuning.
    enum class L2TriggerProfile : std::uint8_t
    {
        None, Light, Medium, Heavy, Extreme, Melee, ContinuousHeavy
    };

    struct WeaponProfile
    {
        std::string_view name{};
        std::string_view source{};
        std::string_view familyLabel{};
        WeaponTriggerFamily triggerFamily{ WeaponTriggerFamily::BallisticRifle };
        WeaponIntensity intensity{ WeaponIntensity::Normal };
        WeaponCadenceClass cadenceClass{ WeaponCadenceClass::Single };
        std::string_view cadenceLabel{};
        std::uint8_t r2Rating{ 4 };
        std::uint8_t hapticRating{ 4 };
    };

    struct CustomWeaponProfileConfigResult
    {
        std::size_t loaded{ 0 };
        std::size_t ignored{ 0 };
        // Keep legacy feedback counts independent of explicit L2 overrides.
        std::size_t l2Loaded{ 0 };
        std::size_t l2Ignored{ 0 };
    };

    [[nodiscard]] std::span<const WeaponProfile> weaponProfiles() noexcept;

    // Parse TOML [[CustomWeapons]] blocks. ControllerFeedbackProfile maps
    // an exact modded EditorID to one existing SAD weapon feedback profile.
    [[nodiscard]]
    CustomWeaponProfileConfigResult configureCustomWeaponProfiles(
        bool enabled,
        std::string_view tomlText) noexcept;

    [[nodiscard]] bool customWeaponsEnabled() noexcept;
    [[nodiscard]] std::size_t customWeaponProfileCount() noexcept;

    // True only when the current identity matched an enabled TOML alias.
    [[nodiscard]]
    bool isCustomWeaponProfileMatch(
        std::string_view identity) noexcept;

    [[nodiscard]]
    const WeaponProfile* findWeaponProfile(
        std::string_view identity) noexcept;
    [[nodiscard]] L2TriggerProfile defaultL2TriggerProfile(const WeaponProfile& profile) noexcept;
    [[nodiscard]] std::optional<L2TriggerProfile> parseL2TriggerProfile(std::string_view name) noexcept;
    [[nodiscard]] std::optional<L2TriggerProfile> findCustomL2TriggerProfile(std::string_view identity) noexcept;
    // nullopt = unidentified weapon, not unarmed; explicit None = disabled.
    [[nodiscard]] std::optional<L2TriggerProfile> resolveL2TriggerProfile(
        std::string_view identity, bool customAdaptiveTriggersEnabled = true) noexcept;
    [[nodiscard]] std::string_view weaponIntensityName(WeaponIntensity intensity) noexcept;
    [[nodiscard]] std::string_view weaponTriggerFamilyName(WeaponTriggerFamily family) noexcept;
}
