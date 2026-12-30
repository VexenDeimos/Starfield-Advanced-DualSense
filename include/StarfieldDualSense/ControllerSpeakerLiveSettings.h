#pragma once

#include <StarfieldDualSense/Config.h>
#include <StarfieldDualSense/SpeakerTypes.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace sds
{
    struct ControllerSpeakerLiveSettings
    {
        bool controllerSpeaker{ true };
        bool speakerAutoMuteKeyboardMouse{ true };
        SpeakerOutputMode outputMode{ SpeakerOutputMode::Both };
        bool speakerComms{ true };  // Legacy keys now govern slates.
        VoiceOutputChoice radioOutput{ VoiceOutputChoice::Both };
        SpeakerVoiceLanguage speakerVoiceLanguage{ SpeakerVoiceLanguage::Auto };
        bool speakerScannerUI{ true };
        bool speakerMenuSounds{ true };
        bool speakerWeapons{ true };
        float speakerWeaponsVolume{ 1.0F };
        bool speakerDigipick{ true };
        bool speakerCrafting{ true };
        bool speakerShipSystems{ true };
        bool speakerLandVehicle{ true };
        float speakerLandVehicleVolume{ 0.70F };
        bool speakerBoostpack{ true };
        float speakerBoostpackVolume{ 1.0F };

        float speakerSlateVolume{ 1.0F };
        float speakerScannerUIVolume{ 1.0F };
        float speakerDigipickVolume{ 1.0F };
        float speakerCraftingVolume{ 1.0F };
        float speakerShipSystemsVolume{ 1.0F };
        float speakerMenuSoundsVolume{ 1.0F };
        float speakerRadioVolume{ 1.0F };
        float speakerCustomWeaponsVolume{ 1.0F };
        bool customWeaponSpeakerAudioEnabled{ true };

        friend bool operator==(
            const ControllerSpeakerLiveSettings&,
            const ControllerSpeakerLiveSettings&) = default;
    };

    [[nodiscard]] inline float clampedSpeakerLevel(float value) noexcept
    {
        return std::isfinite(value) ? std::clamp(value, 0.0F, 1.0F) : 0.0F;
    }

    [[nodiscard]] inline ControllerSpeakerLiveSettings controllerSpeakerLiveSettings(
        const Config& config) noexcept
    {
        return {
            .controllerSpeaker = config.controllerSpeaker,
            .speakerAutoMuteKeyboardMouse = config.speakerAutoMuteKeyboardMouse,
            .outputMode = config.speakerOutputMode,
            .speakerComms = config.speakerComms,
            .radioOutput = resolvedRadioOutput(config),
            .speakerVoiceLanguage = config.speakerVoiceLanguage,
            .speakerScannerUI = config.speakerScannerUI,
            .speakerMenuSounds = config.speakerMenuSounds,
            .speakerWeapons = config.speakerWeapons,
            .speakerWeaponsVolume = clampedSpeakerLevel(config.speakerWeaponsVolume),
            .speakerDigipick = config.speakerDigipick,
            .speakerCrafting = config.speakerCrafting,
            .speakerShipSystems = config.speakerShipSystems,
            .speakerLandVehicle = config.speakerLandVehicle,
            .speakerLandVehicleVolume = clampedSpeakerLevel(config.speakerLandVehicleVolume),
            .speakerBoostpack = config.speakerBoostpack,
            .speakerBoostpackVolume = clampedSpeakerLevel(config.speakerBoostpackVolume),
            .speakerSlateVolume = clampedSpeakerLevel(config.speakerSlateVolume),
            .speakerScannerUIVolume = clampedSpeakerLevel(config.speakerScannerUIVolume),
            .speakerDigipickVolume = clampedSpeakerLevel(config.speakerDigipickVolume),
            .speakerCraftingVolume = clampedSpeakerLevel(config.speakerCraftingVolume),
            .speakerShipSystemsVolume = clampedSpeakerLevel(config.speakerShipSystemsVolume),
            .speakerMenuSoundsVolume = clampedSpeakerLevel(config.speakerMenuSoundsVolume),
            .speakerRadioVolume = clampedSpeakerLevel(config.speakerRadioVolume),
            .speakerCustomWeaponsVolume = clampedSpeakerLevel(config.speakerCustomWeaponsVolume),
            .customWeaponSpeakerAudioEnabled = config.customWeaponSpeakerAudioEnabled,
        };
    }

    // A transient input mode must not modify the saved master or categories.
    [[nodiscard]] inline constexpr ControllerSpeakerLiveSettings effectiveSpeakerInputSettings(
        ControllerSpeakerLiveSettings configured, bool keyboardMouse) noexcept
    {
        // Leave the configured backend, hardware route and effect categories
        // ready. The physical input gate silences them synchronously. Closing
        // the voice routes also cancels late uncommitted voice playback.
        if (configured.speakerAutoMuteKeyboardMouse && keyboardMouse) {
            configured.speakerComms = false;
            configured.radioOutput = VoiceOutputChoice::NormalSpeakers;
        }
        return configured;
    }

    inline constexpr std::array kSpeakerCategories{
        SpeakerCategory::Comms, SpeakerCategory::ScannerUI, SpeakerCategory::Menu,
        SpeakerCategory::Weapons, SpeakerCategory::Digipick, SpeakerCategory::Crafting,
        SpeakerCategory::ShipSystems, SpeakerCategory::LandVehicle, SpeakerCategory::Boostpack,
        SpeakerCategory::Radio
    };

    // Keep the configured ControllerOnly preference; whenever Comms or its
    // master closes, callers must leave the original game audio alone.
    [[nodiscard]] inline constexpr SpeakerOutputMode effectiveSpeakerOutputMode(
        const ControllerSpeakerLiveSettings& live) noexcept
    {
        return live.controllerSpeaker && live.speakerComms ? live.outputMode : SpeakerOutputMode::Both;
    }

    [[nodiscard]] inline constexpr SpeakerOutputMode effectiveRadioOutputMode(
        const ControllerSpeakerLiveSettings& live) noexcept
    {
        return live.controllerSpeaker && live.radioOutput == VoiceOutputChoice::ControllerOnly
            ? SpeakerOutputMode::ControllerOnly : SpeakerOutputMode::Both;
    }

    [[nodiscard]] inline bool speakerCategoryEnabled(
        const ControllerSpeakerLiveSettings& live,
        SpeakerCategory category) noexcept
    {
        if (!live.controllerSpeaker) {
            return false;
        }

        switch (category) {
        case SpeakerCategory::Radio:
            return live.radioOutput != VoiceOutputChoice::NormalSpeakers;
        case SpeakerCategory::Comms:
            return live.speakerComms;
        case SpeakerCategory::ScannerUI:
            return live.speakerScannerUI;
        case SpeakerCategory::Menu:
            return live.speakerMenuSounds;
        case SpeakerCategory::Weapons:
            return live.speakerWeapons;
        case SpeakerCategory::Digipick:
            return live.speakerDigipick;
        case SpeakerCategory::Crafting:
            return live.speakerCrafting;
        case SpeakerCategory::ShipSystems:
            return live.speakerShipSystems;
        case SpeakerCategory::LandVehicle:
            return live.speakerLandVehicle;
        case SpeakerCategory::Boostpack:
            return live.speakerBoostpack;
        }

        return false;
    }
}