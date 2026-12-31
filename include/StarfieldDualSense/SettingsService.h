#pragma once

#include "StarfieldDualSense/Config.h"

#include <array>
#include <filesystem>
#include <span>
#include <string_view>

namespace sds
{
    enum class SettingApplyMode
    {
        Live,
        RestartRequired,
    };

    struct SettingDescriptor
    {
        std::string_view key;
        std::string_view label;
        std::string_view description;
        SettingApplyMode applyMode;
    };

    inline constexpr std::array<SettingDescriptor, 112>
        kSettingDescriptors{{
            { "GyroEnabled", "Enable Gyro", "Master switch for aiming, ship and land vehicle gyro. When off, motion controls and both Edge gyro actions are disabled.", SettingApplyMode::Live },
            { "GyroActivationMode", "Activation Mode", "While Aiming uses physical L2. Always On works throughout eligible on-foot gameplay. Weapon Drawn activates while a melee or ranged weapon is in your hands, including aiming.", SettingApplyMode::Live },
            { "GyroHorizontalSensitivity", "Horizontal Sensitivity", "Controls left/right motion speed. 1.00 matches the original gyro tuning.", SettingApplyMode::Live },
            { "GyroVerticalSensitivity", "Vertical Sensitivity", "Controls up/down motion speed. 1.00 matches the original gyro tuning.", SettingApplyMode::Live },
            { "GyroMaximumSpeed", "Maximum Speed", "Caps combined native look-stick output (1.00 = full stick speed).", SettingApplyMode::Live },
            { "GyroDeadzone", "Deadzone", "Ignores small motion sensor readings to reduce drift. Default: 65 counts.", SettingApplyMode::Live },
            { "GyroSmoothingMs", "Smoothing (ms)", "Higher values smooth motion more but add response delay. 0 = no smoothing.", SettingApplyMode::Live },
            { "GyroInvertHorizontal", "Invert Horizontal", "Reverse left/right gyro aiming.", SettingApplyMode::Live },
            { "GyroInvertVertical", "Invert Vertical", "Reverse up/down gyro aiming.", SettingApplyMode::Live },
            { "GyroShipEnabled", "Ship Gyro", "Experimental flight pitch and yaw using native right-stick input. Active while piloting in space; independent of the on-foot activation mode.", SettingApplyMode::Live },
            { "GyroShipHorizontalSensitivity", "Ship Horizontal Sensitivity", "Controls ship yaw response independently of on-foot gyro.", SettingApplyMode::Live },
            { "GyroShipVerticalSensitivity", "Ship Vertical Sensitivity", "Controls ship pitch response independently of on-foot gyro.", SettingApplyMode::Live },
            { "GyroShipMaximumSpeed", "Ship Maximum Speed", "Caps flight pitch/yaw output. 1.00 allows full native stick deflection.", SettingApplyMode::Live },
            { "GyroShipDeadzone", "Ship Deadzone", "Ignores small flight motion sensor readings.", SettingApplyMode::Live },
            { "GyroShipSmoothingMs", "Ship Smoothing (ms)", "Controls flight motion smoothing independently of on-foot gyro.", SettingApplyMode::Live },
            { "GyroShipInvertHorizontal", "Ship Invert Horizontal", "Reverses ship yaw.", SettingApplyMode::Live },
            { "GyroShipInvertVertical", "Ship Invert Vertical", "Reverses ship pitch.", SettingApplyMode::Live },
            { "GyroLandVehicleEnabled", "Land Vehicle Gyro", "Rotate like a wheel to steer. Physical left-stick input overrides motion on each axis. The right stick controls the camera.", SettingApplyMode::Live },
            { "GyroLandSensitivity", "Land Steering Sensitivity", "Controls steering-wheel response.", SettingApplyMode::Live },
            { "GyroLandMaximumSteering", "Land Maximum Steering", "Limits simulated horizontal steering deflection.", SettingApplyMode::Live },
            { "GyroLandDeadzoneDegrees", "Land Steering Deadzone (deg)", "Ignores small steering-wheel tilt around upright.", SettingApplyMode::Live },
            { "GyroLandFullTurnDegrees", "Land Full Turn Angle (deg)", "At sensitivity 1.00, this tilt reaches full steering. Lower angles turn more quickly.", SettingApplyMode::Live },
            { "GyroLandSmoothingMs", "Land Smoothing (ms)", "Smooths steering and tilt drive. Lower values respond faster.", SettingApplyMode::Live },
            { "GyroLandInvertSteering", "Land Invert Steering", "Reverses steering-wheel direction.", SettingApplyMode::Live },
            { "GyroLandTiltDrive", "Land Tilt Drive", "Start near level with the left stick centered. Hold still for half a second. Tilt away to drive forward or toward you to reverse. For a steep grip, use Recenter Land Tilt.", SettingApplyMode::Live },
            { "GyroLandDriveDeadzoneDegrees", "Land Drive Deadzone (deg)", "Pitch movement around your neutral position that produces no drive input.", SettingApplyMode::Live },
            { "GyroLandFullDriveDegrees", "Land Full Drive Angle (deg)", "Tilt from neutral to reach maximum drive. Smaller angles make the rover respond more quickly.", SettingApplyMode::Live },
            { "GyroLandMaximumDrive", "Land Maximum Drive", "Caps forward and reverse tilt input. Physical stick input retains its full range.", SettingApplyMode::Live },
            { "GyroLandInvertDrive", "Land Invert Drive", "Swaps forward and reverse tilt without changing steering.", SettingApplyMode::Live },
            { "GyroAimingSpace", "Aiming Space", "Controller-relative uses local axes; gravity-relative follows world vertical using the motion sensor.", SettingApplyMode::Live },
            { "OperatingMode", "Operating Mode", "Choose the full SAD feature set or the lightweight DualSense reconnect-fix-only mode.", SettingApplyMode::RestartRequired },
            { "DualSenseReconnectFix", "DualSense Reconnect Fix", "Restore native PlayStation controller recognition after reconnecting a DualSense.", SettingApplyMode::Live },

            { "AdaptiveTriggers", "Adaptive Triggers", "Enable DualSense adaptive-trigger effects.", SettingApplyMode::Live },
            { "TriggersAutoDisableKeyboardMouse", "Auto Disable on KB/M", "Temporarily release adaptive-trigger resistance when using a physical keyboard or mouse. Genuine DualSense input restores enabled trigger effects. Independent of speaker and haptic switching.", SettingApplyMode::Live },
            { "TriggerStrength", "Trigger Strength", "Controls the overall strength of adaptive-trigger effects.", SettingApplyMode::Live },
            { "CustomWeaponAdaptiveTriggersEnabled", "Custom Weapon Adaptive Triggers", "Enable adaptive-trigger effects for TOML [[CustomWeapons]] ControllerFeedbackProfile mappings independently of custom weapon vibration. Uses the same weapon mapping.", SettingApplyMode::Live },

            { "ShipEngineHapticsMode", "Ship Engine Haptics", "Choose Continuous (original engine vibration), Accelerating Only (speed increases under thrust), Boost Only, or Off. Other ship weapon, launch/landing, trigger and speaker feedback remain active.", SettingApplyMode::Live },
            { "AdvancedHaptics", "Haptic Feedback", "Enable gameplay haptic feedback. USB uses advanced DualSense audio haptics; Bluetooth uses SAD compatible-rumble translation.", SettingApplyMode::Live },
            { "HapticsAutoMuteKeyboardMouse", "Auto Mute on KB/M", "Temporarily mute SAD vibration and music haptics on physical keyboard or mouse input. Genuine DualSense input restores enabled haptics. Independent of speaker and trigger switching.", SettingApplyMode::Live },
            { "HapticStrength", "Haptic Strength", "Overall haptic strength. 1.0 preserves standard SAD tuning; 2.0 keeps the first overdrive level; values up to 3.0 enter the extreme overdrive range.", SettingApplyMode::Live },
            { "BluetoothHapticStrength", "Bluetooth Haptic Strength", "Additional Bluetooth-only haptic multiplier. USB haptics are unchanged.", SettingApplyMode::Live },

            { "WeaponHaptics", "Weapon Haptics", "Master switch for on-foot weapon vibration only. Damage, boostpack, ship, vehicle, Digipick, adaptive triggers, and controller-speaker audio are unaffected.", SettingApplyMode::Live },
            { "CustomWeaponsEnabled", "Custom Weapon Feedback", "Enable vibration for TOML [[CustomWeapons]] ControllerFeedbackProfile mappings. Adaptive triggers and controller-speaker audio are independent.", SettingApplyMode::Live },
            { "WeaponHapticsBallisticHandguns", "Ballistic Handguns", "Enable vibration for the ballistic handguns weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsBallisticHandgunsStrength", "Ballistic Handguns Strength", "Multiplier for ballistic handguns vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsRapidBallistics", "Rapid Ballistics", "Enable vibration for the rapid ballistics weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsRapidBallisticsStrength", "Rapid Ballistics Strength", "Multiplier for rapid ballistics vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsBallisticRifles", "Ballistic Rifles", "Enable vibration for the ballistic rifles weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsBallisticRiflesStrength", "Ballistic Rifles Strength", "Multiplier for ballistic rifles vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsPrecisionBallistics", "Precision Ballistics", "Enable vibration for the precision ballistics weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsPrecisionBallisticsStrength", "Precision Ballistics Strength", "Multiplier for precision ballistics vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsShotguns", "Shotguns", "Enable vibration for the shotguns weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsShotgunsStrength", "Shotguns Strength", "Multiplier for shotguns vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsHeavyBallistics", "Heavy Ballistics", "Enable vibration for the heavy ballistics weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsHeavyBallisticsStrength", "Heavy Ballistics Strength", "Multiplier for heavy ballistics vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsLaunchers", "Launchers", "Enable vibration for the launchers weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsLaunchersStrength", "Launchers Strength", "Multiplier for launchers vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsMagnetic", "Magnetic Weapons", "Enable vibration for the magnetic weapons weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsMagneticStrength", "Magnetic Weapons Strength", "Multiplier for magnetic weapons vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsLaser", "Laser Weapons", "Enable vibration for the laser weapons weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsLaserStrength", "Laser Weapons Strength", "Multiplier for laser weapons vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsParticle", "Particle Weapons", "Enable vibration for the particle weapons weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsParticleStrength", "Particle Weapons Strength", "Multiplier for particle weapons vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsSustainedEnergy", "Sustained Energy", "Enable vibration for the sustained energy weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsSustainedEnergyStrength", "Sustained Energy Strength", "Multiplier for sustained energy vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsEM", "EM Weapons", "Enable vibration for the em weapons weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsEMStrength", "EM Weapons Strength", "Multiplier for em weapons vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },
            { "WeaponHapticsMelee", "Melee Weapons", "Enable vibration for the melee weapons weapon group.", SettingApplyMode::Live },
            { "WeaponHapticsMeleeStrength", "Melee Weapons Strength", "Multiplier for melee weapons vibration on both USB and Bluetooth. Range: 0.0-3.0; 1.0 preserves the authored group tuning.", SettingApplyMode::Live },

            { "MusicHapticsEnabled", "Music Haptics", "Enable haptic feedback generated from Starfield's soundtrack.", SettingApplyMode::Live },
            { "MusicHapticsStrength", "Music Haptics Strength", "Controls soundtrack-only vibration strength. Gameplay haptics retain priority.", SettingApplyMode::Live },

            { "BoostpackHaptics", "Boostpack Haptics", "Enable haptic feedback for genuine player boostpack thrust.", SettingApplyMode::Live },
            { "BoostpackHapticsStrength", "Boostpack Haptics Strength", "Controls boostpack-only haptic intensity while retaining the global haptic strength. Range: 0.0-3.0.", SettingApplyMode::Live },

            { "ControllerSpeaker", "Controller Speaker", "When off, the controller speaker stays silent and new voice lines play through normal game audio. Your slate and radio output preferences are preserved.", SettingApplyMode::Live },
            { "SpeakerAutoMuteKeyboardMouse", "Auto Mute on KB/M", "Keyboard or mouse input mutes the controller speaker. In Controller Only mode, the current voice segment finishes first. DualSense input restores enabled sounds. Edge shortcuts keep them active.", SettingApplyMode::Live },
            { "SpeakerVolume", "Speaker Volume", "Master volume for the controller speaker. Each slider below scales one category. Game audio keeps its usual volume.", SettingApplyMode::Live },
            { "SpeakerOutputMode", "Slate Output", "Choose where to hear recorded slates. The slider affects only the controller. At zero, Controller Only is silent. Select Normal Speakers for game audio.", SettingApplyMode::Live },
            { "SpeakerSlateVolume", "Slate Volume", "Adjust recorded slates on the controller. At zero, Controller Only is silent.", SettingApplyMode::Live },
            { "RadioOutput", "Radio / Comms Output", "Choose where to hear radio calls and ship chatter. The slider affects only the controller. At zero, Controller Only is silent. Select Normal Speakers for game audio.", SettingApplyMode::Live },
            { "SpeakerRadioVolume", "Radio / Comms Volume", "Adjust radio calls and ship chatter on the controller. At zero, Controller Only is silent.", SettingApplyMode::Live },
            { "SpeakerVoiceLanguage", "Voice Language", "Choose the controller speaker language for slates and radio calls. Auto follows the game's supported voice language.", SettingApplyMode::Live },
            { "SpeakerShipSystems", "Ship Effects", "Play supported ship weapon sounds through the controller speaker. Radio and comms have their own output setting.", SettingApplyMode::Live },
            { "SpeakerShipSystemsVolume", "Ship Effects Volume", "Adjust ship weapon sounds on the controller independently of radio calls.", SettingApplyMode::Live },
            { "SpeakerScannerUI", "Scanner Speaker Sounds", "Play scanner sounds through the controller speaker.", SettingApplyMode::Live },
            { "SpeakerScannerUIVolume", "Scanner Volume", "Adjust scanner sounds on the controller.", SettingApplyMode::Live },
            { "SpeakerMenuSounds", "Menu Speaker Sounds", "Play dashboard, inventory/map menu cues, focus and selection clicks through the controller speaker. Does not affect the game's normal audio or scanner sounds.", SettingApplyMode::Live },
            { "SpeakerMenuSoundsVolume", "Menu Volume", "Adjust menu clicks and other menu sounds on the controller.", SettingApplyMode::Live },
            { "SpeakerWeapons", "Weapon Speaker Audio", "Enable standard and custom weapon sounds on the controller. This slider adjusts standard weapons only.", SettingApplyMode::Live },
            { "SpeakerWeaponsVolume", "Weapon Speaker Volume", "Adjust standard weapon sounds on the controller. Custom weapons have a separate volume.", SettingApplyMode::Live },
            { "CustomWeaponSpeakerAudioEnabled", "Custom Weapon Speaker Audio", "Use speaker profiles from TOML [[CustomWeapons]] entries when Weapon Speaker Audio is on. Re-equip after changing the toggle or mapping. Custom haptics and triggers stay independent.", SettingApplyMode::Live },
            { "SpeakerCustomWeaponsVolume", "Custom Weapon Volume", "Adjust controller sounds for weapons using custom TOML audio profiles.", SettingApplyMode::Live },
            { "SpeakerDigipick", "Digipick Speaker Audio", "Play supported digipick sounds through the controller speaker.", SettingApplyMode::Live },
            { "SpeakerDigipickVolume", "Digipick Volume", "Adjust lockpicking sounds on the controller.", SettingApplyMode::Live },
            { "SpeakerCrafting", "Crafting Speaker Audio", "Play supported crafting sounds through the controller speaker.", SettingApplyMode::Live },
            { "SpeakerCraftingVolume", "Crafting Volume", "Adjust crafting station sounds on the controller.", SettingApplyMode::Live },
            { "SpeakerLandVehicle", "Land Vehicle Speaker Audio", "Toggle rover engine, mounted-laser, and boost/thrust sounds together on the controller speaker.", SettingApplyMode::Live },
            { "SpeakerLandVehicleVolume", "Land Vehicle Volume", "Adjust rover controller-speaker audio independently of other sounds.", SettingApplyMode::Live },
            { "SpeakerBoostpack", "Boostpack Speaker Audio", "Play Starfield's real boostpack audio through the controller speaker.", SettingApplyMode::Live },
            { "SpeakerBoostpackVolume", "Boostpack Speaker Volume", "Controls controller-speaker volume for boostpack audio only.", SettingApplyMode::Live },

            { "Lightbar", "Lightbar", "Enable SAD's DualSense lightbar behavior.", SettingApplyMode::Live },
            { "Touchpad", "Touchpad", "Enable SAD's DualSense touchpad integration.", SettingApplyMode::Live },
            { "CreateButtonAction", "Create / Share Button", "Select the SAD shortcut for Create, or Disabled. Disabled does not guarantee native Starfield rebinding.", SettingApplyMode::Live },
            { "RightTouchpadPressAction", "Right Touchpad Press", "Choose the action for pressing the right half of the touchpad, or Disabled.", SettingApplyMode::Live },
            { "SwipeUpAction", "Swipe Up", "Choose the action for an upward touchpad swipe, or Disabled.", SettingApplyMode::Live },
            { "SwipeDownAction", "Swipe Down", "Choose the action for a downward touchpad swipe, or Disabled.", SettingApplyMode::Live },
            { "SwipeLeftAction", "Swipe Left", "Choose the action for a leftward touchpad swipe, or Disabled.", SettingApplyMode::Live },
            { "SwipeRightAction", "Swipe Right", "Choose the action for a rightward touchpad swipe, or Disabled.", SettingApplyMode::Live },

            { "BluetoothPowerOffOnExit", "Bluetooth Power Off on Exit", "Power off a Bluetooth-connected DualSense when Starfield exits. USB connections are unaffected.", SettingApplyMode::Live },
            { "BluetoothIdleTimeoutEnabled", "Bluetooth Idle Timeout", "Power off an idle Bluetooth-connected DualSense after the configured timeout. Meaningful controller input resets the timer; USB connections are unaffected.", SettingApplyMode::Live },
            { "BluetoothIdleTimeoutMinutes", "Bluetooth Idle Timeout Minutes", "Minutes of Bluetooth controller inactivity before automatic power-off. Range: 1-60 minutes; default: 15.", SettingApplyMode::Live },

            { "DebugLogging", "Debug Logging", "Enable detailed diagnostic logging for troubleshooting and hardware validation.", SettingApplyMode::Live },
            { "KeepLogHistory", "Keep Log History", "Keep up to 10 previous logs. When off, SAD overwrites the current log on launch and leaves existing backups alone.", SettingApplyMode::RestartRequired },
        }};

    [[nodiscard]]
    inline constexpr std::span<const SettingDescriptor>
        settingDescriptors() noexcept
    {
        return kSettingDescriptors;
    }

    class SettingsService
    {
    public:
        explicit SettingsService(
            std::filesystem::path configPath);

        [[nodiscard]] bool load();
        [[nodiscard]] bool reload();
        [[nodiscard]] bool save();

        [[nodiscard]] bool saveEdgeMappings(const EdgeMappingConfig& mappings);

        void resetToDefaults();
        void resetTouchpadBindingsToDefaults();
        void resetGyroToDefaults() noexcept { current_.gyro=GyroSettings{}; }

        [[nodiscard]]
        const Config& current() const noexcept;

        [[nodiscard]] VoiceOutputChoice voiceOutput() const noexcept;
        void setVoiceOutput(VoiceOutputChoice choice) noexcept;
        [[nodiscard]] VoiceOutputChoice radioOutput() const noexcept { return resolvedRadioOutput(current_); }
        void setRadioOutput(VoiceOutputChoice choice) noexcept { current_.radioOutput = choice; }

        [[nodiscard]]
        bool setBool(
            std::string_view key,
            bool value);

        [[nodiscard]]
        bool setFloat(
            std::string_view key,
            float value);

        [[nodiscard]]
        bool setString(
            std::string_view key,
            std::string_view value);

        [[nodiscard]]
        bool restartRequired() const noexcept;

    private:
        std::filesystem::path configPath_;
        Config current_{};
        bool restartRequired_{ false };
        bool startupLogHistory_{ false };
    };
}
