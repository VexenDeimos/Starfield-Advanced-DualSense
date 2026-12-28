#pragma once

#include <StarfieldDualSense/EdgeMappingConfig.h>
#include <StarfieldDualSense/GyroSettings.h>
#include <StarfieldDualSense/ShipEngineHapticsMode.h>
#include <StarfieldDualSense/SpeakerTypes.h>
#include <StarfieldDualSense/TouchpadBindings.h>
#include <StarfieldDualSense/WeaponProfiles.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace sds
{
    enum class OperatingMode
    {
        Full,
        ReconnectFixOnly,
    };

    enum class SpeakerVoiceLanguage
    {
        English,
        Auto,
        French,
        German,
        Spanish,
        Japanese,
    };

    struct Config
    {
        OperatingMode operatingMode{ OperatingMode::Full };
        bool dualSenseReconnectFix{ true };
        bool boostpackHaptics{ true };
        float boostpackHapticsStrength{ 1.0F };
        bool speakerBoostpack{ true };
        float speakerBoostpackVolume{ 1.0F };
        bool adaptiveTriggers{ true };
        bool triggersAutoDisableKeyboardMouse{ true };
        float triggerStrength{ 1.0F };
        bool advancedHaptics{ true };
        bool hapticsAutoMuteKeyboardMouse{ true };
        float hapticStrength{ 1.0F };
        float bluetoothHapticStrength{ 1.0F };
        ShipEngineHapticsMode shipEngineHapticsMode{ ShipEngineHapticsMode::Continuous };
        bool weaponHaptics{ true };

        // Independent output switches for the SAME TOML-defined
        // ControllerFeedbackProfile mapping. CustomWeaponsEnabled is the
        // existing Weapon Haptics tab switch (vibration only).
        bool customWeaponsEnabled{ true };
        bool customWeaponAdaptiveTriggersEnabled{ true };

        bool weaponHapticsBallisticHandguns{ true };
        float weaponHapticsBallisticHandgunsStrength{ 1.0F };
        bool weaponHapticsRapidBallistics{ true };
        float weaponHapticsRapidBallisticsStrength{ 1.0F };
        bool weaponHapticsBallisticRifles{ true };
        float weaponHapticsBallisticRiflesStrength{ 1.0F };
        bool weaponHapticsPrecisionBallistics{ true };
        float weaponHapticsPrecisionBallisticsStrength{ 1.0F };
        bool weaponHapticsShotguns{ true };
        float weaponHapticsShotgunsStrength{ 1.0F };
        bool weaponHapticsHeavyBallistics{ true };
        float weaponHapticsHeavyBallisticsStrength{ 1.0F };
        bool weaponHapticsLaunchers{ true };
        float weaponHapticsLaunchersStrength{ 1.0F };
        bool weaponHapticsMagnetic{ true };
        float weaponHapticsMagneticStrength{ 1.0F };
        bool weaponHapticsLaser{ true };
        float weaponHapticsLaserStrength{ 1.0F };
        bool weaponHapticsParticle{ true };
        float weaponHapticsParticleStrength{ 1.0F };
        bool weaponHapticsSustainedEnergy{ true };
        float weaponHapticsSustainedEnergyStrength{ 1.0F };
        bool weaponHapticsEM{ true };
        float weaponHapticsEMStrength{ 1.0F };
        bool weaponHapticsMelee{ true };
        float weaponHapticsMeleeStrength{ 1.0F };
        bool musicHapticsEnabled{ true };
        float musicHapticsStrength{ 1.0F };
        bool controllerSpeaker{ true };
        bool speakerAutoMuteKeyboardMouse{ true };
        float speakerVolume{ 0.8F };
        SpeakerOutputMode speakerOutputMode{ SpeakerOutputMode::Both };
        bool speakerComms{ true };  // Legacy slate enable flag.
        float speakerSlateVolume{ 1.0F };
        std::optional<VoiceOutputChoice> radioOutput{};
        float speakerRadioVolume{ 1.0F };
        SpeakerVoiceLanguage speakerVoiceLanguage{ SpeakerVoiceLanguage::Auto };
        bool speakerScannerUI{ true };
        float speakerScannerUIVolume{ 1.0F };
        bool speakerMenuSounds{ true };
        float speakerMenuSoundsVolume{ 1.0F };
        bool speakerWeapons{ true };

        // Enables controller-speaker audio mappings for TOML-defined
        // custom weapons. Independent from custom haptics/triggers.
        bool customWeaponSpeakerAudioEnabled{ true };

        float speakerWeaponsVolume{ 1.0F };
        float speakerCustomWeaponsVolume{ 1.0F };
        bool speakerDigipick{ true };
        float speakerDigipickVolume{ 1.0F };
        bool speakerCrafting{ true };
        float speakerCraftingVolume{ 1.0F };
        bool speakerShipSystems{ true };
        float speakerShipSystemsVolume{ 1.0F };
        bool speakerLandVehicle{ true };
        float speakerLandVehicleVolume{ 0.70F };
        bool lightbar{ true };
        bool touchpad{ true };
        TouchpadShortcut createButtonAction{ TouchpadShortcut::PhotoMode };
        TouchpadShortcut rightTouchpadPressAction{ TouchpadShortcut::Map };
        TouchpadShortcut swipeUpAction{ TouchpadShortcut::Inventory };
        TouchpadShortcut swipeDownAction{ TouchpadShortcut::Missions };
        TouchpadShortcut swipeLeftAction{ TouchpadShortcut::Powers };
        TouchpadShortcut swipeRightAction{ TouchpadShortcut::Skills };

        // Bluetooth-only controller power management.
        bool bluetoothPowerOffOnExit{ true };
        bool bluetoothIdleTimeoutEnabled{ true };
        float bluetoothIdleTimeoutMinutes{ 15.0F };

        EdgeMappingConfig edgeMappings{};
        GyroSettings gyro{};

        bool debugLogging{ false };
        bool keepLogHistory{ false };

        // CommonLibSF selects its file sink once per process, during SFSE::Init.
        [[nodiscard]] constexpr std::size_t logBackupCount() const noexcept
        {
            return keepLogHistory ? 10u : 0u;
        }

        friend bool operator==(const Config&, const Config&) = default;

        [[nodiscard]] static constexpr Config defaults() noexcept
        {
            return {};
        }
    };


    // Use the same key and field when reading, displaying, editing and saving.
    struct SpeakerVolumeSetting
    {
        std::string_view key;
        float Config::* field;
        std::string_view insertAfter;
    };

    inline constexpr SpeakerVolumeSetting kSpeakerVolumeSettings[]{
        { "SpeakerVolume", &Config::speakerVolume, "SpeakerAutoMuteKeyboardMouse" },
        { "SpeakerSlateVolume", &Config::speakerSlateVolume, "SpeakerOutputMode" },
        { "SpeakerRadioVolume", &Config::speakerRadioVolume, "RadioOutput" },
        { "SpeakerShipSystemsVolume", &Config::speakerShipSystemsVolume, "SpeakerShipSystems" },
        { "SpeakerScannerUIVolume", &Config::speakerScannerUIVolume, "SpeakerScannerUI" },
        { "SpeakerMenuSoundsVolume", &Config::speakerMenuSoundsVolume, "SpeakerMenuSounds" },
        { "SpeakerWeaponsVolume", &Config::speakerWeaponsVolume, "SpeakerWeapons" },
        { "SpeakerCustomWeaponsVolume", &Config::speakerCustomWeaponsVolume, "CustomWeaponSpeakerAudioEnabled" },
        { "SpeakerDigipickVolume", &Config::speakerDigipickVolume, "SpeakerDigipick" },
        { "SpeakerCraftingVolume", &Config::speakerCraftingVolume, "SpeakerCrafting" },
        { "SpeakerLandVehicleVolume", &Config::speakerLandVehicleVolume, "SpeakerLandVehicle" },
        { "SpeakerBoostpackVolume", &Config::speakerBoostpackVolume, "SpeakerBoostpack" },
    };

    [[nodiscard]] constexpr const SpeakerVolumeSetting* speakerVolumeSetting(std::string_view key) noexcept
    {
        if (key.starts_with("Speaker") && key.ends_with("Volume")) {
            for (const auto& volume : kSpeakerVolumeSettings)
                if (volume.key == key) return &volume;
        }
        return nullptr;
    }

    [[nodiscard]] constexpr VoiceOutputChoice resolvedSlateOutput(const Config& config) noexcept
    {
        if (!config.speakerComms) return VoiceOutputChoice::NormalSpeakers;
        return config.speakerOutputMode == SpeakerOutputMode::ControllerOnly
            ? VoiceOutputChoice::ControllerOnly : VoiceOutputChoice::Both;
    }

    [[nodiscard]] constexpr VoiceOutputChoice resolvedRadioOutput(const Config& config) noexcept
    {
        return config.radioOutput.value_or(resolvedSlateOutput(config));
    }

    [[nodiscard]] constexpr std::string_view voiceOutputToken(VoiceOutputChoice choice) noexcept
    {
        switch (choice) {
        case VoiceOutputChoice::NormalSpeakers: return "NormalSpeakers";
        case VoiceOutputChoice::ControllerOnly: return "ControllerOnly";
        case VoiceOutputChoice::Both: return "Both";
        }
        return "NormalSpeakers";
    }

    [[nodiscard]] constexpr std::optional<VoiceOutputChoice> parseVoiceOutputChoice(std::string_view value) noexcept
    {
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
            value.remove_prefix(1);
            value.remove_suffix(1);
        }
        for (const auto choice : {VoiceOutputChoice::NormalSpeakers, VoiceOutputChoice::ControllerOnly, VoiceOutputChoice::Both}) {
            if (value == voiceOutputToken(choice)) return choice;
        }
        return std::nullopt;
    }

    [[nodiscard]]
    inline bool weaponHapticsFamilyEnabled(
        const Config& config,
        WeaponTriggerFamily family) noexcept
    {
        if (!config.weaponHaptics) {
            return false;
        }

        switch (family) {
        case WeaponTriggerFamily::BallisticHandgun: return config.weaponHapticsBallisticHandguns;
        case WeaponTriggerFamily::BallisticRapid: return config.weaponHapticsRapidBallistics;
        case WeaponTriggerFamily::BallisticRifle: return config.weaponHapticsBallisticRifles;
        case WeaponTriggerFamily::PrecisionBallistic: return config.weaponHapticsPrecisionBallistics;
        case WeaponTriggerFamily::Shotgun: return config.weaponHapticsShotguns;
        case WeaponTriggerFamily::HeavyBallistic: return config.weaponHapticsHeavyBallistics;
        case WeaponTriggerFamily::Launcher: return config.weaponHapticsLaunchers;
        case WeaponTriggerFamily::Magnetic: return config.weaponHapticsMagnetic;
        case WeaponTriggerFamily::Laser: return config.weaponHapticsLaser;
        case WeaponTriggerFamily::Particle: return config.weaponHapticsParticle;
        case WeaponTriggerFamily::SustainedEnergy: return config.weaponHapticsSustainedEnergy;
        case WeaponTriggerFamily::EM: return config.weaponHapticsEM;
        case WeaponTriggerFamily::Melee: return config.weaponHapticsMelee;
        }

        return false;
    }

    [[nodiscard]]
    inline float weaponHapticsFamilyStrength(
        const Config& config,
        WeaponTriggerFamily family) noexcept
    {
        switch (family) {
        case WeaponTriggerFamily::BallisticHandgun: return std::clamp(config.weaponHapticsBallisticHandgunsStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::BallisticRapid: return std::clamp(config.weaponHapticsRapidBallisticsStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::BallisticRifle: return std::clamp(config.weaponHapticsBallisticRiflesStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::PrecisionBallistic: return std::clamp(config.weaponHapticsPrecisionBallisticsStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::Shotgun: return std::clamp(config.weaponHapticsShotgunsStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::HeavyBallistic: return std::clamp(config.weaponHapticsHeavyBallisticsStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::Launcher: return std::clamp(config.weaponHapticsLaunchersStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::Magnetic: return std::clamp(config.weaponHapticsMagneticStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::Laser: return std::clamp(config.weaponHapticsLaserStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::Particle: return std::clamp(config.weaponHapticsParticleStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::SustainedEnergy: return std::clamp(config.weaponHapticsSustainedEnergyStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::EM: return std::clamp(config.weaponHapticsEMStrength, 0.0F, 3.0F);
        case WeaponTriggerFamily::Melee: return std::clamp(config.weaponHapticsMeleeStrength, 0.0F, 3.0F);
        }

        return 1.0F;
    }

    [[nodiscard]]
    inline bool weaponHapticsSettingsEqual(
        const Config& left,
        const Config& right) noexcept
    {
        if (left.weaponHaptics != right.weaponHaptics ||
            left.customWeaponsEnabled != right.customWeaponsEnabled) {
            return false;
        }

        constexpr std::array<WeaponTriggerFamily, 13> families{
            WeaponTriggerFamily::BallisticHandgun,
            WeaponTriggerFamily::BallisticRapid,
            WeaponTriggerFamily::BallisticRifle,
            WeaponTriggerFamily::PrecisionBallistic,
            WeaponTriggerFamily::Shotgun,
            WeaponTriggerFamily::HeavyBallistic,
            WeaponTriggerFamily::Launcher,
            WeaponTriggerFamily::Magnetic,
            WeaponTriggerFamily::Laser,
            WeaponTriggerFamily::Particle,
            WeaponTriggerFamily::SustainedEnergy,
            WeaponTriggerFamily::EM,
            WeaponTriggerFamily::Melee
        };

        for (const auto family : families) {
            if (weaponHapticsFamilyEnabled(left, family) !=
                    weaponHapticsFamilyEnabled(right, family) ||
                weaponHapticsFamilyStrength(left, family) !=
                    weaponHapticsFamilyStrength(right, family)) {
                return false;
            }
        }

        return true;
    }

    [[nodiscard]] Config loadConfig(std::string_view text);
    [[nodiscard]] bool speakerCategoryEnabled(const Config& config, SpeakerCategory category) noexcept;
}
