#include "StarfieldDualSense/SettingsMenu.h"

#include <array>
#include <cmath>
#include <iostream>
#include <string>
#include <string_view>

namespace
{
    struct ExpectedControl
    {
        std::string_view key;
        sds::SettingsMenuTab tab;
        sds::SettingsControlKind kind;
        float minValue;
        float maxValue;
    };

    constexpr std::array<std::string_view, 11> kExpectedTabs{
        "General", "Haptics", "Weapons", "Music", "Triggers", "Speaker",
        "Features", "Gyro", "Edge", "Diagnostics", "About",
    };

    constexpr std::array<ExpectedControl, 112> kExpectedControls{{
        { "OperatingMode", sds::SettingsMenuTab::General, sds::SettingsControlKind::OperatingMode, 0.0F, 0.0F },
        { "DualSenseReconnectFix", sds::SettingsMenuTab::General, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "AdvancedHaptics", sds::SettingsMenuTab::Haptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "HapticsAutoMuteKeyboardMouse", sds::SettingsMenuTab::Haptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "HapticStrength", sds::SettingsMenuTab::Haptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "BluetoothHapticStrength", sds::SettingsMenuTab::Haptics, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "BoostpackHaptics", sds::SettingsMenuTab::Haptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "BoostpackHapticsStrength", sds::SettingsMenuTab::Haptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHaptics", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsBallisticHandguns", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsBallisticHandgunsStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsRapidBallistics", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsRapidBallisticsStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsBallisticRifles", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsBallisticRiflesStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsPrecisionBallistics", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsPrecisionBallisticsStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsShotguns", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsShotgunsStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsHeavyBallistics", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsHeavyBallisticsStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsLaunchers", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsLaunchersStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsMagnetic", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsMagneticStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsLaser", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsLaserStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsParticle", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsParticleStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsSustainedEnergy", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsSustainedEnergyStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsEM", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsEMStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "WeaponHapticsMelee", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "WeaponHapticsMeleeStrength", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Float, 0.0F, 3.0F },
        { "MusicHapticsEnabled", sds::SettingsMenuTab::Music, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "MusicHapticsStrength", sds::SettingsMenuTab::Music, sds::SettingsControlKind::Float, 0.0F, 2.0F },
        { "AdaptiveTriggers", sds::SettingsMenuTab::AdaptiveTriggers, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "TriggersAutoDisableKeyboardMouse", sds::SettingsMenuTab::AdaptiveTriggers, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "TriggerStrength", sds::SettingsMenuTab::AdaptiveTriggers, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "ControllerSpeaker", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerAutoMuteKeyboardMouse", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerOutputMode", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::SpeakerOutputMode, 0.0F, 0.0F },
        { "SpeakerSlateVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "RadioOutput", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::SpeakerOutputMode, 0.0F, 0.0F },
        { "SpeakerRadioVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerVoiceLanguage", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::SpeakerVoiceLanguage, 0.0F, 0.0F },
        { "SpeakerShipSystems", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerShipSystemsVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerScannerUI", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerScannerUIVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerMenuSounds", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerMenuSoundsVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerWeapons", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerWeaponsVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "CustomWeaponSpeakerAudioEnabled", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerCustomWeaponsVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerDigipick", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerDigipickVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerCrafting", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerCraftingVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerLandVehicle", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerLandVehicleVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "SpeakerBoostpack", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "SpeakerBoostpackVolume", sds::SettingsMenuTab::ControllerSpeaker, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "Lightbar", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "Touchpad", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "DebugLogging", sds::SettingsMenuTab::DiagnosticsStatus, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "KeepLogHistory", sds::SettingsMenuTab::DiagnosticsStatus, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "ShipEngineHapticsMode", sds::SettingsMenuTab::Haptics, sds::SettingsControlKind::ShipEngineHapticsMode, 0.0F, 0.0F },
        { "CustomWeaponsEnabled", sds::SettingsMenuTab::WeaponHaptics, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "CustomWeaponAdaptiveTriggersEnabled", sds::SettingsMenuTab::AdaptiveTriggers, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "CreateButtonAction", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "RightTouchpadPressAction", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "SwipeUpAction", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "SwipeDownAction", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "SwipeLeftAction", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "SwipeRightAction", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::TouchpadShortcut, 0.0F, 0.0F },
        { "BluetoothPowerOffOnExit", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "BluetoothIdleTimeoutEnabled", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "BluetoothIdleTimeoutMinutes", sds::SettingsMenuTab::ControllerFeatures, sds::SettingsControlKind::Float, 1.0F, 60.0F },
        { "GyroEnabled", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroShipEnabled", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroShipHorizontalSensitivity", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroShipVerticalSensitivity", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroShipMaximumSpeed", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "GyroShipDeadzone", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 300.0F },
        { "GyroShipSmoothingMs", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 150.0F },
        { "GyroShipInvertHorizontal", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroShipInvertVertical", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroLandVehicleEnabled", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroLandSensitivity", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroLandMaximumSteering", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "GyroLandDeadzoneDegrees", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 20.0F },
        { "GyroLandFullTurnDegrees", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 25.0F, 75.0F },
        { "GyroLandSmoothingMs", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 150.0F },
        { "GyroLandInvertSteering", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroLandTiltDrive", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroLandDriveDeadzoneDegrees", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 2.0F, 12.0F },
        { "GyroLandFullDriveDegrees", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 15.0F, 40.0F },
        { "GyroLandMaximumDrive", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "GyroLandInvertDrive", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroActivationMode", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::GyroActivation, 0.0F, 0.0F },
        { "GyroHorizontalSensitivity", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroVerticalSensitivity", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 5.0F },
        { "GyroMaximumSpeed", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 1.0F },
        { "GyroDeadzone", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 300.0F },
        { "GyroSmoothingMs", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Float, 0.0F, 150.0F },
        { "GyroInvertHorizontal", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroInvertVertical", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::Boolean, 0.0F, 0.0F },
        { "GyroAimingSpace", sds::SettingsMenuTab::Gyro, sds::SettingsControlKind::GyroSpace, 0.0F, 0.0F },
    }};

    bool near(float a, float b) { return std::fabs(a - b) < 0.0001F; }
}

int main()
{
    int failures = 0;
    const auto expect = [&](bool condition, std::string_view message) {
        if (condition) std::cout << "PASS " << message << '\n';
        else { std::cerr << "FAIL " << message << '\n'; ++failures; }
    };

    const auto tabs = sds::settingsMenuTabLabels();
    expect(tabs.size() == kExpectedTabs.size(), "11 SAD settings tabs exist");
    for (std::size_t i = 0; i < kExpectedTabs.size() && i < tabs.size(); ++i)
        expect(tabs[i] == kExpectedTabs[i], std::string("tab label: ") + std::string(kExpectedTabs[i]));

    const auto controls = sds::settingsMenuControls();
    expect(controls.size() == 112, "exactly 112 public controls are mapped");

    for (const auto& expected : kExpectedControls) {
        std::size_t matches = 0;
        for (const auto& actual : controls) {
            if (actual.key == expected.key) {
                ++matches;
                expect(actual.tab == expected.tab, std::string("correct tab: ") + std::string(expected.key));
                expect(actual.kind == expected.kind, std::string("correct kind: ") + std::string(expected.key));
                expect(near(actual.minValue, expected.minValue), std::string("correct min: ") + std::string(expected.key));
                expect(near(actual.maxValue, expected.maxValue), std::string("correct max: ") + std::string(expected.key));
            }
        }
        expect(matches == 1, std::string("mapped exactly once: ") + std::string(expected.key));
    }

    return failures == 0 ? 0 : 1;
}
