#pragma once

#include "StarfieldDualSense/SettingsService.h"

#include <array>
#include <filesystem>
#include <span>
#include <string_view>

namespace sds
{
    enum class SettingsMenuTab
    {
        General,
        Haptics,
        WeaponHaptics,
        Music,
        AdaptiveTriggers,
        ControllerSpeaker,
        ControllerFeatures,
        Gyro,
        DualSenseEdge,
        DiagnosticsStatus,
        About,
    };

    enum class SettingsControlKind
    {
        Boolean,
        Float,
        OperatingMode,
        SpeakerOutputMode,
        ShipEngineHapticsMode,
        SpeakerVoiceLanguage,
        TouchpadShortcut,
        GyroActivation,
        GyroSpace,
    };

    struct SettingsMenuControlDescriptor
    {
        std::string_view key;
        SettingsMenuTab tab;
        SettingsControlKind kind;
        float minValue;
        float maxValue;
    };

    inline constexpr std::array<std::string_view, 11> kSettingsMenuTabLabels{
        "General",
        "Haptics",
        "Weapons",
        "Music",
        "Triggers",
        "Speaker",
        "Features",
        "Gyro",
        "Edge",
        "Diagnostics",
        "About",
    };

    inline constexpr std::array<SettingsMenuControlDescriptor, 112> kSettingsMenuControls{{
        { "OperatingMode", SettingsMenuTab::General, SettingsControlKind::OperatingMode, 0.0F, 0.0F },
        { "DualSenseReconnectFix", SettingsMenuTab::General, SettingsControlKind::Boolean, 0.0F, 0.0F },

        { "AdvancedHaptics", SettingsMenuTab::Haptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "HapticsAutoMuteKeyboardMouse", SettingsMenuTab::Haptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "ShipEngineHapticsMode", SettingsMenuTab::Haptics, SettingsControlKind::ShipEngineHapticsMode, 0.0F, 0.0F },
        { "HapticStrength", SettingsMenuTab::Haptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "BluetoothHapticStrength", SettingsMenuTab::Haptics, SettingsControlKind::Float, 0.0F, 1.0F },
        { "BoostpackHaptics", SettingsMenuTab::Haptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "BoostpackHapticsStrength", SettingsMenuTab::Haptics, SettingsControlKind::Float, 0.0F, 3.0F },

        { "WeaponHaptics", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "CustomWeaponsEnabled", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsBallisticHandguns", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsBallisticHandgunsStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsRapidBallistics", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsRapidBallisticsStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsBallisticRifles", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsBallisticRiflesStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsPrecisionBallistics", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsPrecisionBallisticsStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsShotguns", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsShotgunsStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsHeavyBallistics", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsHeavyBallisticsStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsLaunchers", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsLaunchersStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsMagnetic", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsMagneticStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsLaser", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsLaserStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsParticle", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsParticleStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsSustainedEnergy", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsSustainedEnergyStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsEM", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsEMStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsMelee", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsMeleeStrength", SettingsMenuTab::WeaponHaptics, SettingsControlKind::Float, 0.0F, 3.0F },

        { "MusicHapticsEnabled", SettingsMenuTab::Music, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "MusicHapticsStrength", SettingsMenuTab::Music, SettingsControlKind::Float, 0.0F, 2.0F },

        { "AdaptiveTriggers", SettingsMenuTab::AdaptiveTriggers, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "TriggersAutoDisableKeyboardMouse", SettingsMenuTab::AdaptiveTriggers, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "CustomWeaponAdaptiveTriggersEnabled", SettingsMenuTab::AdaptiveTriggers, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "TriggerStrength", SettingsMenuTab::AdaptiveTriggers, SettingsControlKind::Float, 0.0F, 1.0F },

        { "ControllerSpeaker", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerAutoMuteKeyboardMouse", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerOutputMode", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::SpeakerOutputMode, 0.0F, 0.0F },
        { "SpeakerSlateVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "RadioOutput", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::SpeakerOutputMode, 0.0F, 0.0F },
        { "SpeakerRadioVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerVoiceLanguage", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::SpeakerVoiceLanguage, 0.0F, 0.0F },
        { "SpeakerShipSystems", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerShipSystemsVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerScannerUI", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerScannerUIVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerMenuSounds", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerMenuSoundsVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerWeapons", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerWeaponsVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "CustomWeaponSpeakerAudioEnabled", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerCustomWeaponsVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerDigipick", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerDigipickVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerCrafting", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerCraftingVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerLandVehicle", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerLandVehicleVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerBoostpack", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerBoostpackVolume", SettingsMenuTab::ControllerSpeaker, SettingsControlKind::Float, 0.0F, 1.0F },

        { "Lightbar", SettingsMenuTab::ControllerFeatures, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "Touchpad", SettingsMenuTab::ControllerFeatures, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "CreateButtonAction", SettingsMenuTab::ControllerFeatures, SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "RightTouchpadPressAction", SettingsMenuTab::ControllerFeatures, SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "SwipeUpAction", SettingsMenuTab::ControllerFeatures, SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "SwipeDownAction", SettingsMenuTab::ControllerFeatures, SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "SwipeLeftAction", SettingsMenuTab::ControllerFeatures, SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "SwipeRightAction", SettingsMenuTab::ControllerFeatures, SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },

        { "BluetoothPowerOffOnExit", SettingsMenuTab::ControllerFeatures, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "BluetoothIdleTimeoutEnabled", SettingsMenuTab::ControllerFeatures, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "BluetoothIdleTimeoutMinutes", SettingsMenuTab::ControllerFeatures, SettingsControlKind::Float, 1.0F, 60.0F },

        { "GyroEnabled", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroActivationMode", SettingsMenuTab::Gyro, SettingsControlKind::GyroActivation, 0.0F, 0.0F },
        { "GyroHorizontalSensitivity", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroVerticalSensitivity", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroMaximumSpeed", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 1.0F },
        { "GyroDeadzone", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 300.0F },
        { "GyroSmoothingMs", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 150.0F },
        { "GyroInvertHorizontal", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroInvertVertical", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroAimingSpace", SettingsMenuTab::Gyro, SettingsControlKind::GyroSpace, 0.0F, 0.0F },
        { "GyroShipEnabled", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroShipHorizontalSensitivity", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroShipVerticalSensitivity", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroShipMaximumSpeed", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 1.0F },
        { "GyroShipDeadzone", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 300.0F },
        { "GyroShipSmoothingMs", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 150.0F },
        { "GyroShipInvertHorizontal", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroShipInvertVertical", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroLandVehicleEnabled", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroLandSensitivity", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroLandMaximumSteering", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 1.0F },
        { "GyroLandDeadzoneDegrees", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 20.0F },
        { "GyroLandFullTurnDegrees", SettingsMenuTab::Gyro, SettingsControlKind::Float, 25.0F, 75.0F },
        { "GyroLandSmoothingMs", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 150.0F },
        { "GyroLandInvertSteering", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroLandTiltDrive", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroLandDriveDeadzoneDegrees", SettingsMenuTab::Gyro, SettingsControlKind::Float, 2.0F, 12.0F },
        { "GyroLandFullDriveDegrees", SettingsMenuTab::Gyro, SettingsControlKind::Float, 15.0F, 40.0F },
        { "GyroLandMaximumDrive", SettingsMenuTab::Gyro, SettingsControlKind::Float, 0.0F, 1.0F },
        { "GyroLandInvertDrive", SettingsMenuTab::Gyro, SettingsControlKind::Boolean, 0.0F, 0.0F },

        { "DebugLogging", SettingsMenuTab::DiagnosticsStatus, SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "KeepLogHistory", SettingsMenuTab::DiagnosticsStatus, SettingsControlKind::Boolean, 0.0F, 0.0F },
    }};

    [[nodiscard]] inline constexpr std::span<const std::string_view> settingsMenuTabLabels() noexcept
    {
        return kSettingsMenuTabLabels;
    }

    [[nodiscard]] inline constexpr std::span<const SettingsMenuControlDescriptor> settingsMenuControls() noexcept
    {
        return kSettingsMenuControls;
    }

    using SettingsMenuLog = void (*)(std::string_view) noexcept;
    using SettingsMenuApply = void (*)(const Config&) noexcept;

    void registerSettingsMenu(
        const std::filesystem::path& configPath,
        SettingsMenuLog log,
        SettingsMenuApply apply,
        SettingsMenuApply applyEdge) noexcept;
}