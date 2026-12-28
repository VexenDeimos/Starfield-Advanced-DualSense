#include <StarfieldDualSense/Config.h>
#include <StarfieldDualSense/HapticStrength.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>

namespace
{
    std::string_view trim(std::string_view value)
    {
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) {
            value.remove_prefix(1);
        }
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) {
            value.remove_suffix(1);
        }
        return value;
    }

    bool parseBool(std::string_view value, bool& out)
    {
        value = trim(value);
        if (value == "true") {
            out = true;
            return true;
        }
        if (value == "false") {
            out = false;
            return true;
        }
        return false;
    }

    bool parseFloat(std::string_view value, float& out, float maxValue = 1.0F)
    {
        value = trim(value);
        if (value.empty()) {
            return false;
        }

        std::string copy(value);
        char* end = nullptr;
        const float parsed = std::strtof(copy.c_str(), &end);
        if (end == copy.c_str() || *end != '\0' || !std::isfinite(parsed)) {
            return false;
        }
        out = std::clamp(parsed, 0.0F, maxValue);
        return true;
    }
    bool parseSpeakerOutputMode(std::string_view value, sds::SpeakerOutputMode& out)
    {
        value = trim(value);
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
            value.remove_prefix(1);
            value.remove_suffix(1);
        }
        if (value == "Both") {
            out = sds::SpeakerOutputMode::Both;
            return true;
        }
        if (value == "ControllerOnly") {
            out = sds::SpeakerOutputMode::ControllerOnly;
            return true;
        }
        return false;
    }

    bool parseSpeakerVoiceLanguage(
        std::string_view value,
        sds::SpeakerVoiceLanguage& out)
    {
        value = trim(value);
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
            value.remove_prefix(1);
            value.remove_suffix(1);
        }

        if (value == "English") {
            out = sds::SpeakerVoiceLanguage::English;
            return true;
        }
        if (value == "Auto") {
            out = sds::SpeakerVoiceLanguage::Auto;
            return true;
        }
        if (value == "French") {
            out = sds::SpeakerVoiceLanguage::French;
            return true;
        }
        if (value == "German") {
            out = sds::SpeakerVoiceLanguage::German;
            return true;
        }
        if (value == "Spanish") {
            out = sds::SpeakerVoiceLanguage::Spanish;
            return true;
        }
        if (value == "Japanese") {
            out = sds::SpeakerVoiceLanguage::Japanese;
            return true;
        }

        return false;
    }


}

sds::Config sds::loadConfig(std::string_view text)
{
    Config config = Config::defaults();
    config.edgeMappings = parseEdgeMappingConfig(text);
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    // The original dev-1 boolean is accepted as a migration fallback.
    // An explicit CreateButtonAction always wins, regardless of TOML order.
    bool hasExplicitCreateAction = false;
    bool hasCustomVolume = false;
    bool inRootTable = true;

    while (!text.empty()) {
        const auto newline = text.find('\n');
        auto line = newline == std::string_view::npos ? text : text.substr(0, newline);
        text = newline == std::string_view::npos ? std::string_view{} : text.substr(newline + 1);

        if (const auto comment = line.find('#'); comment != std::string_view::npos) {
            line = line.substr(0, comment);
        }
        line = trim(line);
        if (line.empty()) {
            continue;
        }

        if (line.front() == '[') inRootTable = false;
        const auto equals = line.find('=');
        if (equals == std::string_view::npos) {
            continue;
        }

        const auto key = trim(line.substr(0, equals));
        const auto value = trim(line.substr(equals + 1));

        if (const auto* volume = speakerVolumeSetting(key)) {
            if (inRootTable && parseFloat(value, config.*(volume->field)) &&
                volume->field == &Config::speakerCustomWeaponsVolume) {
                hasCustomVolume = true;
            }
            continue;
        }
        if (key.starts_with("Gyro")) {
            if (!inRootTable) continue;
            bool b{};
            if (parseBool(value,b) && setGyroBool(config.gyro,key,b)) continue;
            if (setGyroString(config.gyro,key,value)) continue;
            const std::string copy(value);
            char* end=nullptr;
            const float v=std::strtof(copy.c_str(),&end);
            if(end!=copy.c_str() && *end=='\0') (void)setGyroFloat(config.gyro,key,v);
            continue;
        }
        if (key == "AdaptiveTriggers") {
            parseBool(value, config.adaptiveTriggers);
        } else if (key == "TriggersAutoDisableKeyboardMouse") {
            parseBool(value, config.triggersAutoDisableKeyboardMouse);
        } else if (key == "TriggerStrength") {
            parseFloat(value, config.triggerStrength);
        } else if (key == "AdvancedHaptics") {
            parseBool(value, config.advancedHaptics);
        } else if (key == "HapticsAutoMuteKeyboardMouse") {
            parseBool(value, config.hapticsAutoMuteKeyboardMouse);
        } else if (key == "HapticStrength") {
            parseFloat(value, config.hapticStrength, sds::kHapticStrengthSettingMax);
        } else if (key == "BluetoothHapticStrength") {
            parseFloat(value, config.bluetoothHapticStrength);
        } else if (key == "ShipEngineHapticsMode") {
            (void)parseShipEngineHapticsMode(value, config.shipEngineHapticsMode);
        } else if (key == "WeaponHaptics") {
            parseBool(value, config.weaponHaptics);
        } else if (key == "CustomWeaponsEnabled") {
            parseBool(value, config.customWeaponsEnabled);
        } else if (key == "CustomWeaponAdaptiveTriggersEnabled") {
            parseBool(value, config.customWeaponAdaptiveTriggersEnabled);
        } else if (key == "WeaponHapticsBallisticHandguns") {
            parseBool(value, config.weaponHapticsBallisticHandguns);
        } else if (key == "WeaponHapticsBallisticHandgunsStrength") {
            parseFloat(value, config.weaponHapticsBallisticHandgunsStrength, 3.0F);
        } else if (key == "WeaponHapticsRapidBallistics") {
            parseBool(value, config.weaponHapticsRapidBallistics);
        } else if (key == "WeaponHapticsRapidBallisticsStrength") {
            parseFloat(value, config.weaponHapticsRapidBallisticsStrength, 3.0F);
        } else if (key == "WeaponHapticsBallisticRifles") {
            parseBool(value, config.weaponHapticsBallisticRifles);
        } else if (key == "WeaponHapticsBallisticRiflesStrength") {
            parseFloat(value, config.weaponHapticsBallisticRiflesStrength, 3.0F);
        } else if (key == "WeaponHapticsPrecisionBallistics") {
            parseBool(value, config.weaponHapticsPrecisionBallistics);
        } else if (key == "WeaponHapticsPrecisionBallisticsStrength") {
            parseFloat(value, config.weaponHapticsPrecisionBallisticsStrength, 3.0F);
        } else if (key == "WeaponHapticsShotguns") {
            parseBool(value, config.weaponHapticsShotguns);
        } else if (key == "WeaponHapticsShotgunsStrength") {
            parseFloat(value, config.weaponHapticsShotgunsStrength, 3.0F);
        } else if (key == "WeaponHapticsHeavyBallistics") {
            parseBool(value, config.weaponHapticsHeavyBallistics);
        } else if (key == "WeaponHapticsHeavyBallisticsStrength") {
            parseFloat(value, config.weaponHapticsHeavyBallisticsStrength, 3.0F);
        } else if (key == "WeaponHapticsLaunchers") {
            parseBool(value, config.weaponHapticsLaunchers);
        } else if (key == "WeaponHapticsLaunchersStrength") {
            parseFloat(value, config.weaponHapticsLaunchersStrength, 3.0F);
        } else if (key == "WeaponHapticsMagnetic") {
            parseBool(value, config.weaponHapticsMagnetic);
        } else if (key == "WeaponHapticsMagneticStrength") {
            parseFloat(value, config.weaponHapticsMagneticStrength, 3.0F);
        } else if (key == "WeaponHapticsLaser") {
            parseBool(value, config.weaponHapticsLaser);
        } else if (key == "WeaponHapticsLaserStrength") {
            parseFloat(value, config.weaponHapticsLaserStrength, 3.0F);
        } else if (key == "WeaponHapticsParticle") {
            parseBool(value, config.weaponHapticsParticle);
        } else if (key == "WeaponHapticsParticleStrength") {
            parseFloat(value, config.weaponHapticsParticleStrength, 3.0F);
        } else if (key == "WeaponHapticsSustainedEnergy") {
            parseBool(value, config.weaponHapticsSustainedEnergy);
        } else if (key == "WeaponHapticsSustainedEnergyStrength") {
            parseFloat(value, config.weaponHapticsSustainedEnergyStrength, 3.0F);
        } else if (key == "WeaponHapticsEM") {
            parseBool(value, config.weaponHapticsEM);
        } else if (key == "WeaponHapticsEMStrength") {
            parseFloat(value, config.weaponHapticsEMStrength, 3.0F);
        } else if (key == "WeaponHapticsMelee") {
            parseBool(value, config.weaponHapticsMelee);
        } else if (key == "WeaponHapticsMeleeStrength") {
            parseFloat(value, config.weaponHapticsMeleeStrength, 3.0F);
        } else if (key == "MusicHapticsEnabled") {
            parseBool(value, config.musicHapticsEnabled);
        } else if (key == "MusicHapticsStrength") {
            parseFloat(value, config.musicHapticsStrength, 2.0F);
        } else if (key == "OperatingMode") {
            if (value == "\"Full\"" || value == "Full") {
                config.operatingMode = OperatingMode::Full;
            } else if (value == "\"ReconnectFixOnly\"" || value == "ReconnectFixOnly") {
                config.operatingMode = OperatingMode::ReconnectFixOnly;
            }
        } else if (key == "DualSenseReconnectFix") {
            parseBool(value, config.dualSenseReconnectFix);
        } else if (key == "BoostpackHaptics") {
            parseBool(value, config.boostpackHaptics);
        } else if (key == "BoostpackHapticsStrength") {
            parseFloat(value, config.boostpackHapticsStrength, 3.0F);
        } else if (key == "SpeakerBoostpack") {
            parseBool(value, config.speakerBoostpack);
        } else if (key == "ControllerSpeaker") {
            parseBool(value, config.controllerSpeaker);
        } else if (key == "SpeakerAutoMuteKeyboardMouse") {
            parseBool(value, config.speakerAutoMuteKeyboardMouse);
        } else if (key == "SpeakerOutputMode") {
            parseSpeakerOutputMode(value, config.speakerOutputMode);
        } else if (key == "SpeakerComms") {
            parseBool(value, config.speakerComms);
        } else if (inRootTable && key == "RadioOutput") {
            if (const auto choice = parseVoiceOutputChoice(value)) config.radioOutput = *choice;
        } else if (key == "SpeakerVoiceLanguage") {
            parseSpeakerVoiceLanguage(value, config.speakerVoiceLanguage);
        } else if (key == "SpeakerScannerUI") {
            parseBool(value, config.speakerScannerUI);
        } else if (key == "SpeakerMenuSounds") {
            parseBool(value, config.speakerMenuSounds);
        } else if (key == "SpeakerWeapons") {
            parseBool(value, config.speakerWeapons);
        } else if (key == "CustomWeaponSpeakerAudioEnabled") {
            parseBool(value, config.customWeaponSpeakerAudioEnabled);
        } else if (key == "SpeakerDigipick") {
            parseBool(value, config.speakerDigipick);
        } else if (key == "SpeakerCrafting") {
            parseBool(value, config.speakerCrafting);
        } else if (key == "SpeakerLandVehicle") {
            parseBool(value, config.speakerLandVehicle);
        } else if (key == "SpeakerShipSystems") {
            parseBool(value, config.speakerShipSystems);
        } else if (key == "Lightbar") {
            parseBool(value, config.lightbar);
        } else if (key == "Touchpad") {
            parseBool(value, config.touchpad);
        } else if (key == "CreateButtonPhotoMode") {
            bool legacyEnabled = true;
            if (parseBool(value, legacyEnabled) && !hasExplicitCreateAction) {
                config.createButtonAction = legacyEnabled
                    ? TouchpadShortcut::PhotoMode : TouchpadShortcut::Disabled;
            }
        } else if (key == "CreateButtonAction") {
            if (parseTouchpadShortcut(value, config.createButtonAction)) {
                hasExplicitCreateAction = true;
            }
        } else if (key == "RightTouchpadPressAction") {
            (void)parseTouchpadShortcut(value, config.rightTouchpadPressAction);
        } else if (key == "SwipeUpAction") {
            (void)parseTouchpadShortcut(value, config.swipeUpAction);
        } else if (key == "SwipeDownAction") {
            (void)parseTouchpadShortcut(value, config.swipeDownAction);
        } else if (key == "SwipeLeftAction") {
            (void)parseTouchpadShortcut(value, config.swipeLeftAction);
        } else if (key == "SwipeRightAction") {
            (void)parseTouchpadShortcut(value, config.swipeRightAction);
        } else if (key == "BluetoothPowerOffOnExit") {
            parseBool(value, config.bluetoothPowerOffOnExit);
        } else if (key == "BluetoothIdleTimeoutEnabled") {
            parseBool(value, config.bluetoothIdleTimeoutEnabled);
        } else if (key == "BluetoothIdleTimeoutMinutes") {
            if (parseFloat(
                    value,
                    config.bluetoothIdleTimeoutMinutes,
                    120.0F) &&
                config.bluetoothIdleTimeoutMinutes < 1.0F) {

                config.bluetoothIdleTimeoutMinutes = 1.0F;
            }
        } else if (key == "DebugLogging") {
            parseBool(value, config.debugLogging);
        } else if (inRootTable && key == "KeepLogHistory") {
            parseBool(value, config.keepLogHistory);
        }
    }

    // Older TOMLs used SpeakerWeaponsVolume for both sound sources.
    // Snapshot the shared value once, independent of key order.
    if (!hasCustomVolume) config.speakerCustomWeaponsVolume = config.speakerWeaponsVolume;

    // Snapshot the previous shared preference after reading both legacy keys.
    // Later edits to Slate Output must leave the radio selection alone.
    config.radioOutput = resolvedRadioOutput(config);
    return config;
}


bool sds::speakerCategoryEnabled(const Config& config, SpeakerCategory category) noexcept
{
    if (!config.controllerSpeaker) {
        return false;
    }
    switch (category) {
    case SpeakerCategory::Comms: return config.speakerComms;
    case SpeakerCategory::Radio: return resolvedRadioOutput(config) != VoiceOutputChoice::NormalSpeakers;
    case SpeakerCategory::ScannerUI: return config.speakerScannerUI;
    case SpeakerCategory::Menu: return config.speakerMenuSounds;
    case SpeakerCategory::Weapons: return config.speakerWeapons;
    case SpeakerCategory::Digipick: return config.speakerDigipick;
    case SpeakerCategory::Crafting: return config.speakerCrafting;
    case SpeakerCategory::ShipSystems: return config.speakerShipSystems;
    case SpeakerCategory::LandVehicle: return config.speakerLandVehicle;
    default: return false;
    }
}
