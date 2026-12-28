#include "StarfieldDualSense/SettingsService.h"
#include "StarfieldDualSense/HapticStrength.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace sds
{
    namespace
    {
        struct SerializedSetting
        {
            std::string_view key;
            std::string value;
        };

        [[nodiscard]]
        std::string readFile(
            const std::filesystem::path& path)
        {
            std::ifstream input(
                path,
                std::ios::binary);

            if (!input) {
                return {};
            }

            std::ostringstream output;
            output << input.rdbuf();
            return output.str();
        }

        [[nodiscard]]
        bool writeFile(
            const std::filesystem::path& path,
            std::string_view text)
        {
            std::error_code error;

            if (path.has_parent_path()) {
                std::filesystem::create_directories(
                    path.parent_path(),
                    error);

                if (error) {
                    return false;
                }
            }

            std::ofstream output(
                path,
                std::ios::binary | std::ios::trunc);

            if (!output) {
                return false;
            }

            output.write(
                text.data(),
                static_cast<std::streamsize>(
                    text.size()));

            return static_cast<bool>(output);
        }

        [[nodiscard]]
        std::string formatFloat(float value)
        {
            std::ostringstream stream;

            stream
                << std::fixed
                << std::setprecision(4)
                << value;

            auto text = stream.str();

            while (
                text.size() > 2 &&
                text.back() == '0') {
                text.pop_back();
            }

            if (!text.empty() &&
                text.back() == '.') {
                text.push_back('0');
            }

            return text;
        }

        [[nodiscard]]
        std::string boolText(bool value)
        {
            return value ? "true" : "false";
        }

        [[nodiscard]]
        std::string quote(std::string_view value)
        {
            std::string result;
            result.reserve(value.size() + 2);

            result.push_back('"');
            result.append(value);
            result.push_back('"');

            return result;
        }

        [[nodiscard]]
        std::string_view trimQuotes(
            std::string_view value)
        {
            if (
                value.size() >= 2 &&
                value.front() == '"' &&
                value.back() == '"') {
                value.remove_prefix(1);
                value.remove_suffix(1);
            }

            return value;
        }

        [[nodiscard]]
        std::string_view speakerVoiceLanguageText(
            SpeakerVoiceLanguage language) noexcept
        {
            switch (language) {
            case SpeakerVoiceLanguage::Auto:
                return "Auto";
            case SpeakerVoiceLanguage::French:
                return "French";
            case SpeakerVoiceLanguage::German:
                return "German";
            case SpeakerVoiceLanguage::Spanish:
                return "Spanish";
            case SpeakerVoiceLanguage::Japanese:
                return "Japanese";
            case SpeakerVoiceLanguage::English:
            default:
                return "English";
            }
        }

        [[nodiscard]]
        bool lineHasKey(
            std::string_view line,
            std::string_view key)
        {
            if (line.starts_with("\xEF\xBB\xBF")) line.remove_prefix(3);
            while (
                !line.empty() &&
                (line.back() == '\r' ||
                 line.back() == '\n')) {
                line.remove_suffix(1);
            }

            const auto first =
                line.find_first_not_of(" \t");

            if (first == std::string_view::npos) {
                return false;
            }

            if (
                line.size() - first < key.size() ||
                line.substr(first, key.size()) != key) {
                return false;
            }

            auto cursor = first + key.size();

            while (
                cursor < line.size() &&
                (line[cursor] == ' ' ||
                 line[cursor] == '\t')) {
                ++cursor;
            }

            return
                cursor < line.size() &&
                line[cursor] == '=';
        }

        [[nodiscard]]
        std::size_t commentStart(
            std::string_view line,
            std::size_t start)
        {
            bool quoted = false;
            bool escaped = false;

            for (
                std::size_t i = start;
                i < line.size();
                ++i) {
                const char ch = line[i];

                if (escaped) {
                    escaped = false;
                    continue;
                }

                if (ch == '\\' && quoted) {
                    escaped = true;
                    continue;
                }

                if (ch == '"') {
                    quoted = !quoted;
                    continue;
                }

                if (ch == '#' && !quoted) {
                    return i;
                }
            }

            return std::string_view::npos;
        }

        [[nodiscard]]
        bool updateExistingKey(
            std::string& text,
            std::string_view key,
            std::string_view value)
        {
            std::size_t cursor = 0;
            std::size_t matchStart =
                std::string::npos;
            std::size_t matchEnd =
                std::string::npos;
            std::size_t matches = 0;

            while (cursor <= text.size()) {
                const auto newline =
                    text.find('\n', cursor);

                const auto end =
                    newline == std::string::npos
                        ? text.size()
                        : newline;

                const std::string_view line(
                    text.data() + cursor,
                    end - cursor);

                if (lineHasKey(line, key)) {
                    ++matches;
                    matchStart = cursor;
                    matchEnd = end;
                }

                if (newline == std::string::npos) {
                    break;
                }

                cursor = newline + 1;
            }

            if (matches == 0) {
                return false;
            }

            if (matches != 1) {
                return false;
            }

            std::string line =
                text.substr(
                    matchStart,
                    matchEnd - matchStart);

            const auto equals =
                line.find('=');

            if (equals == std::string::npos) {
                return false;
            }

            auto valueStart = equals + 1;

            while (
                valueStart < line.size() &&
                (line[valueStart] == ' ' ||
                 line[valueStart] == '\t')) {
                ++valueStart;
            }

            auto comment =
                commentStart(line, valueStart);

            auto valueEnd =
                comment == std::string::npos
                    ? line.size()
                    : comment;

            if (
                valueEnd > 0 &&
                line[valueEnd - 1] == '\r') {
                --valueEnd;
            }

            while (
                valueEnd > valueStart &&
                (line[valueEnd - 1] == ' ' ||
                 line[valueEnd - 1] == '\t')) {
                --valueEnd;
            }

            const auto replacement =
                line.substr(0, valueStart) +
                std::string(value) +
                line.substr(valueEnd);

            text.replace(
                matchStart,
                matchEnd - matchStart,
                replacement);

            return true;
        }

        [[nodiscard]]
        std::vector<SerializedSetting>
            serialize(const Config& config)
        {
            std::vector<SerializedSetting> result{
                { "GyroEnabled", boolText(config.gyro.enabled) },
                { "GyroShipEnabled", boolText(config.gyro.shipGyro) },
                { "GyroLandVehicleEnabled", boolText(config.gyro.landVehicleGyro) },
                { "GyroShipHorizontalSensitivity", formatFloat(config.gyro.shipHorizontalSensitivity) },
                { "GyroShipVerticalSensitivity", formatFloat(config.gyro.shipVerticalSensitivity) },
                { "GyroShipMaximumSpeed", formatFloat(config.gyro.shipMaximumSpeed) },
                { "GyroShipDeadzone", formatFloat(config.gyro.shipDeadzone) },
                { "GyroShipSmoothingMs", formatFloat(config.gyro.shipSmoothingMs) },
                { "GyroShipInvertHorizontal", boolText(config.gyro.shipInvertHorizontal) },
                { "GyroShipInvertVertical", boolText(config.gyro.shipInvertVertical) },
                { "GyroLandSensitivity", formatFloat(config.gyro.landSensitivity) },
                { "GyroLandMaximumSteering", formatFloat(config.gyro.landMaximumSteering) },
                { "GyroLandDeadzoneDegrees", formatFloat(config.gyro.landDeadzoneDegrees) },
                { "GyroLandFullTurnDegrees", formatFloat(config.gyro.landFullTurnDegrees) },
                { "GyroLandSmoothingMs", formatFloat(config.gyro.landSmoothingMs) },
                { "GyroLandInvertSteering", boolText(config.gyro.landInvertSteering) },
                { "GyroLandTiltDrive", boolText(config.gyro.landTiltDrive) },
                { "GyroLandDriveDeadzoneDegrees", formatFloat(config.gyro.landDriveDeadzoneDegrees) },
                { "GyroLandFullDriveDegrees", formatFloat(config.gyro.landFullDriveDegrees) },
                { "GyroLandMaximumDrive", formatFloat(config.gyro.landMaximumDrive) },
                { "GyroLandInvertDrive", boolText(config.gyro.landInvertDrive) },
                { "GyroActivationMode", quote(gyroActivationValue(config.gyro.activation)) },
                { "GyroHorizontalSensitivity", formatFloat(config.gyro.horizontalSensitivity) },
                { "GyroVerticalSensitivity", formatFloat(config.gyro.verticalSensitivity) },
                { "GyroMaximumSpeed", formatFloat(config.gyro.maximumSpeed) },
                { "GyroDeadzone", formatFloat(config.gyro.deadzone) },
                { "GyroSmoothingMs", formatFloat(config.gyro.smoothingMs) },
                { "GyroInvertHorizontal", boolText(config.gyro.invertHorizontal) },
                { "GyroInvertVertical", boolText(config.gyro.invertVertical) },
                { "GyroAimingSpace", quote(gyroAimingSpaceValue(config.gyro.aimingSpace)) },
                {
                    "OperatingMode",
                    quote(
                        config.operatingMode ==
                                OperatingMode::ReconnectFixOnly
                            ? "ReconnectFixOnly"
                            : "Full")
                },
                {
                    "DualSenseReconnectFix",
                    boolText(
                        config.dualSenseReconnectFix)
                },

                {
                    "AdaptiveTriggers",
                    boolText(config.adaptiveTriggers)
                },
                {
                    "TriggersAutoDisableKeyboardMouse",
                    boolText(config.triggersAutoDisableKeyboardMouse)
                },
                {
                    "TriggerStrength",
                    formatFloat(config.triggerStrength)
                },

                {
                    "AdvancedHaptics",
                    boolText(config.advancedHaptics)
                },
                {
                    "HapticsAutoMuteKeyboardMouse",
                    boolText(config.hapticsAutoMuteKeyboardMouse)
                },
                {
                    "HapticStrength",
                    formatFloat(config.hapticStrength)
                },

                {
                    "BluetoothHapticStrength",
                    formatFloat(
                        config.bluetoothHapticStrength)
                },

                {
                    "ShipEngineHapticsMode",
                    quote(shipEngineHapticsModeValue(config.shipEngineHapticsMode))
                },
                {
                    "WeaponHaptics",
                    boolText(config.weaponHaptics)
                },

                {
                    "CustomWeaponsEnabled",
                    boolText(config.customWeaponsEnabled)
                },
                {
                    "CustomWeaponAdaptiveTriggersEnabled",
                    boolText(config.customWeaponAdaptiveTriggersEnabled)
                },

                {
                    "WeaponHapticsBallisticHandguns",
                    boolText(config.weaponHapticsBallisticHandguns)
                },
                {
                    "WeaponHapticsBallisticHandgunsStrength",
                    formatFloat(config.weaponHapticsBallisticHandgunsStrength)
                },

                {
                    "WeaponHapticsRapidBallistics",
                    boolText(config.weaponHapticsRapidBallistics)
                },
                {
                    "WeaponHapticsRapidBallisticsStrength",
                    formatFloat(config.weaponHapticsRapidBallisticsStrength)
                },

                {
                    "WeaponHapticsBallisticRifles",
                    boolText(config.weaponHapticsBallisticRifles)
                },
                {
                    "WeaponHapticsBallisticRiflesStrength",
                    formatFloat(config.weaponHapticsBallisticRiflesStrength)
                },

                {
                    "WeaponHapticsPrecisionBallistics",
                    boolText(config.weaponHapticsPrecisionBallistics)
                },
                {
                    "WeaponHapticsPrecisionBallisticsStrength",
                    formatFloat(config.weaponHapticsPrecisionBallisticsStrength)
                },

                {
                    "WeaponHapticsShotguns",
                    boolText(config.weaponHapticsShotguns)
                },
                {
                    "WeaponHapticsShotgunsStrength",
                    formatFloat(config.weaponHapticsShotgunsStrength)
                },

                {
                    "WeaponHapticsHeavyBallistics",
                    boolText(config.weaponHapticsHeavyBallistics)
                },
                {
                    "WeaponHapticsHeavyBallisticsStrength",
                    formatFloat(config.weaponHapticsHeavyBallisticsStrength)
                },

                {
                    "WeaponHapticsLaunchers",
                    boolText(config.weaponHapticsLaunchers)
                },
                {
                    "WeaponHapticsLaunchersStrength",
                    formatFloat(config.weaponHapticsLaunchersStrength)
                },

                {
                    "WeaponHapticsMagnetic",
                    boolText(config.weaponHapticsMagnetic)
                },
                {
                    "WeaponHapticsMagneticStrength",
                    formatFloat(config.weaponHapticsMagneticStrength)
                },

                {
                    "WeaponHapticsLaser",
                    boolText(config.weaponHapticsLaser)
                },
                {
                    "WeaponHapticsLaserStrength",
                    formatFloat(config.weaponHapticsLaserStrength)
                },

                {
                    "WeaponHapticsParticle",
                    boolText(config.weaponHapticsParticle)
                },
                {
                    "WeaponHapticsParticleStrength",
                    formatFloat(config.weaponHapticsParticleStrength)
                },

                {
                    "WeaponHapticsSustainedEnergy",
                    boolText(config.weaponHapticsSustainedEnergy)
                },
                {
                    "WeaponHapticsSustainedEnergyStrength",
                    formatFloat(config.weaponHapticsSustainedEnergyStrength)
                },

                {
                    "WeaponHapticsEM",
                    boolText(config.weaponHapticsEM)
                },
                {
                    "WeaponHapticsEMStrength",
                    formatFloat(config.weaponHapticsEMStrength)
                },

                {
                    "WeaponHapticsMelee",
                    boolText(config.weaponHapticsMelee)
                },
                {
                    "WeaponHapticsMeleeStrength",
                    formatFloat(config.weaponHapticsMeleeStrength)
                },

                {
                    "MusicHapticsEnabled",
                    boolText(
                        config.musicHapticsEnabled)
                },
                {
                    "MusicHapticsStrength",
                    formatFloat(
                        config.musicHapticsStrength)
                },

                {
                    "BoostpackHaptics",
                    boolText(config.boostpackHaptics)
                },
                {
                    "BoostpackHapticsStrength",
                    formatFloat(
                        config.boostpackHapticsStrength)
                },

                {
                    "ControllerSpeaker",
                    boolText(config.controllerSpeaker)
                },
                {
                    "SpeakerAutoMuteKeyboardMouse",
                    boolText(config.speakerAutoMuteKeyboardMouse)
                },
                {
                    "SpeakerOutputMode",
                    quote(
                        config.speakerOutputMode ==
                                SpeakerOutputMode::ControllerOnly
                            ? "ControllerOnly"
                            : "Both")
                },
                {
                    "SpeakerComms",
                    boolText(config.speakerComms)
                },
                { "RadioOutput", quote(voiceOutputToken(resolvedRadioOutput(config))) },
                {
                    "SpeakerVoiceLanguage",
                    quote(
                        speakerVoiceLanguageText(
                            config.speakerVoiceLanguage))
                },
                {
                    "SpeakerScannerUI",
                    boolText(config.speakerScannerUI)
                },
                {
                    "SpeakerMenuSounds",
                    boolText(config.speakerMenuSounds)
                },
                {
                    "SpeakerWeapons",
                    boolText(config.speakerWeapons)
                },
                {
                    "CustomWeaponSpeakerAudioEnabled",
                    boolText(config.customWeaponSpeakerAudioEnabled)
                },
                {
                    "SpeakerDigipick",
                    boolText(config.speakerDigipick)
                },
                {
                    "SpeakerCrafting",
                    boolText(config.speakerCrafting)
                },
                {
                    "SpeakerShipSystems",
                    boolText(config.speakerShipSystems)
                },
                { "SpeakerLandVehicle", boolText(config.speakerLandVehicle) },
                {
                    "SpeakerBoostpack",
                    boolText(config.speakerBoostpack)
                },

                {
                    "Lightbar",
                    boolText(config.lightbar)
                },
                {
                    "Touchpad",
                    boolText(config.touchpad)
                },
                { "CreateButtonAction", quote(touchpadShortcutValue(config.createButtonAction)) },
                { "RightTouchpadPressAction", quote(touchpadShortcutValue(config.rightTouchpadPressAction)) },
                { "SwipeUpAction", quote(touchpadShortcutValue(config.swipeUpAction)) },
                { "SwipeDownAction", quote(touchpadShortcutValue(config.swipeDownAction)) },
                { "SwipeLeftAction", quote(touchpadShortcutValue(config.swipeLeftAction)) },
                { "SwipeRightAction", quote(touchpadShortcutValue(config.swipeRightAction)) },

                {
                    "BluetoothPowerOffOnExit",
                    boolText(
                        config.bluetoothPowerOffOnExit)
                },
                {
                    "BluetoothIdleTimeoutEnabled",
                    boolText(
                        config.bluetoothIdleTimeoutEnabled)
                },
                {
                    "BluetoothIdleTimeoutMinutes",
                    formatFloat(
                        config.bluetoothIdleTimeoutMinutes)
                },

                {
                    "DebugLogging",
                    boolText(config.debugLogging)
                },
                { "KeepLogHistory", boolText(config.keepLogHistory) },
            };
            for (const auto& volume : kSpeakerVolumeSettings) {
                result.push_back({ volume.key, formatFloat(config.*(volume.field)) });
            }
            return result;
        }
    }

    SettingsService::SettingsService(
        std::filesystem::path configPath) :
        configPath_(std::move(configPath))
    {
        current_.radioOutput = resolvedRadioOutput(current_);
    }

    bool SettingsService::load()
    {
        std::ifstream input(
            configPath_,
            std::ios::binary);

        if (!input) {
            return false;
        }

        std::ostringstream output;
        output << input.rdbuf();

        current_ =
            loadConfig(output.str());

        if (
            current_.operatingMode ==
            OperatingMode::ReconnectFixOnly) {
            current_.dualSenseReconnectFix = true;
        }

        startupLogHistory_ = current_.keepLogHistory;
        restartRequired_ = false;
        return true;
    }

    bool SettingsService::reload()
    {
        // The logger keeps the policy selected when Starfield launched.
        const bool activeHistory = startupLogHistory_;
        const bool loaded = load();
        startupLogHistory_ = activeHistory;
        return loaded;
    }

    bool SettingsService::save()
    {
        auto text = readFile(configPath_);

        // Remove the two discontinued per-sound switches on an explicit save.
        // All unrelated keys and comments remain untouched.
        for (const std::string_view obsolete : {"SpeakerLandVehicleEngine", "SpeakerLandVehicleGun"}) {
            std::size_t cursor = 0;
            while (cursor < text.size()) {
                const auto end = text.find('\n', cursor);
                const auto lineEnd = end == std::string::npos ? text.size() : end;
                const std::string_view line(text.data() + cursor, lineEnd - cursor);
                if (lineHasKey(line, obsolete)) {
                    text.erase(cursor, end == std::string::npos ? text.size() - cursor : end + 1 - cursor);
                } else {
                    cursor = end == std::string::npos ? text.size() : end + 1;
                }
            }
        }

        const bool hadExistingFile =
            std::filesystem::exists(configPath_);

        if (!hadExistingFile) {
            text.clear();
        }

        const auto newline =
            text.find("\r\n") != std::string::npos
                ? "\r\n"
                : "\n";

        std::vector<SerializedSetting> missing;

        for (const auto& setting : serialize(current_)) {
            const auto* volume = speakerVolumeSetting(setting.key);
            if (volume || setting.key.starts_with("Gyro") || setting.key == "DebugLogging" ||
                setting.key == "KeepLogHistory" || setting.key == "RadioOutput") {
                std::size_t rootEnd=text.size();
                for (std::size_t pos=0;pos<text.size();) {
                    const auto end=text.find('\n',pos);
                    auto line=std::string_view(text).substr(pos,end==std::string::npos?text.size()-pos:end-pos);
                    const bool hasBom=pos==0 && line.starts_with("\xEF\xBB\xBF");
                    if(hasBom) line.remove_prefix(3);
                    if(edgeTrim(line).starts_with("[")) {rootEnd=pos+(hasBom?3:0);break;}
                    if(end==std::string::npos) break;
                    pos=end+1;
                }
                auto root=text.substr(0,rootEnd);
                const auto tail=text.substr(rootEnd);
                const std::string bom=root.starts_with("\xEF\xBB\xBF")?root.substr(0,3):std::string{};
                if(!bom.empty()) root.erase(0,3);
                // Keep these settings outside custom weapon tables, including on upgrades.
                std::size_t insertAfter = std::string::npos;
                bool found=false;
                for(std::size_t pos=0;pos<root.size();) {
                    const auto end=root.find('\n',pos), next=end==std::string::npos?root.size():end+1;
                    const auto line = std::string_view(root).substr(pos, next-pos);
                    if ((volume && lineHasKey(line, volume->insertAfter)) ||
                        (setting.key == "KeepLogHistory" && lineHasKey(line, "DebugLogging")) ||
                        (setting.key == "RadioOutput" && lineHasKey(line, "SpeakerComms")))
                        insertAfter = next;
                    if(lineHasKey(line,setting.key)) {
                        if(found) {root.erase(pos,next-pos);continue;}
                        found=true;
                    }
                    pos=next;
                }
                if(!updateExistingKey(root,setting.key,setting.value)) {
                    if(!root.empty() && root.back()!='\n') root+=newline;
                    const auto entry = std::string(setting.key) + " = " + setting.value + newline;
                    if (insertAfter != std::string::npos && insertAfter > 0 && root[insertAfter - 1] == '\n')
                        root.insert(insertAfter, entry);
                    else
                        root += entry;
                }
                text=bom+root+tail;
                continue;
            }
            if (
                !updateExistingKey(
                    text,
                    setting.key,
                    setting.value)) {
                missing.push_back(setting);
            }
        }

        if (const auto entry = std::find_if(missing.begin(), missing.end(),
                [](const SerializedSetting& item) { return item.key == "ShipEngineHapticsMode"; });
            entry != missing.end()) {
            auto firstWeaponBlock = text.find("\n[[CustomWeapons]]");
            if (firstWeaponBlock != std::string::npos) {
                ++firstWeaponBlock;
            } else if (text.starts_with("[[CustomWeapons]]")) {
                firstWeaponBlock = 0;
            }
            if (firstWeaponBlock != std::string::npos) {
                text.insert(firstWeaponBlock,
                    std::string(entry->key) + " = " + entry->value + newline + newline);
                missing.erase(entry);
            }
        }

        if (!missing.empty()) {
            if (!text.empty() &&
                text.back() != '\n') {
                text += newline;
            }

            if (!text.empty() &&
                !text.ends_with(
                    std::string(newline) +
                    std::string(newline))) {
                text += newline;
            }

            text +=
                "# SAD settings added automatically";
            text += newline;

            for (const auto& setting : missing) {
                text += setting.key;
                text += " = ";
                text += setting.value;
                text += newline;
            }
        }

        return writeFile(
            configPath_,
            text);
    }

    bool SettingsService::saveEdgeMappings(const EdgeMappingConfig& mappings)
    {
        if(mappings.invalidMask) return false;
        for(const auto& b:mappings.bindings) if(!edgeBindingValid(b)) return false;
        // Only touch root-level Edge keys. Preserve nested tables verbatim.
        std::error_code ec;
        const bool exists=std::filesystem::exists(configPath_,ec);
        if(ec) return false;
        std::string text;
        if(exists) {
            std::ifstream in(configPath_,std::ios::binary);
            if(!in) return false;
            std::ostringstream buffer; buffer<<in.rdbuf();
            if(in.bad()) return false;
            text=buffer.str();
        }
        std::string bom;
        if(text.starts_with("\xEF\xBB\xBF")) {bom=text.substr(0,3);text.erase(0,3);}
        const std::string newline=text.find("\r\n")!=std::string::npos?"\r\n":"\n";
        std::size_t rootEnd=text.size();
        for(std::size_t pos=0;pos<text.size();) {
            const auto end=text.find('\n',pos);
            const auto line=edgeTrim(std::string_view(text).substr(pos,end==std::string::npos?text.size()-pos:end-pos));
            if(line.starts_with("[")) {rootEnd=pos;break;}
            if(end==std::string::npos) break;
            pos=end+1;
        }
        auto root=text.substr(0,rootEnd);
        const auto tail=text.substr(rootEnd);
        const auto upsert=[&](std::string_view key,std::string value) {
            bool seen=false;
            for(std::size_t pos=0;pos<root.size();) {
                const auto end=root.find('\n',pos);
                const auto next=end==std::string::npos?root.size():end+1;
                if(lineHasKey(std::string_view(root).substr(pos,next-pos),key)) {
                    if(seen) {root.erase(pos,next-pos);continue;}
                    seen=true;
                }
                pos=next;
            }
            if(!updateExistingKey(root,key,value)) {
                if(!root.empty() && root.back()!='\n') root+=newline;
                root+=std::string(key)+" = "+value+newline;
            }
        };
        upsert("EdgeMappingsEnabled",boolText(mappings.enabled));
        for(std::size_t i=0;i<kEdgeBindingKeys.size();++i)
            upsert(kEdgeBindingKeys[i],quote(edgeBindingText(mappings.bindings[i])));
        const auto result=bom+root+tail;
        // Verify the exact serialized values before replacing the deployed TOML.
        const auto verified=parseEdgeMappingConfig(result);
        if(verified.enabled!=mappings.enabled || verified.invalidMask) return false;
        for(std::size_t i=0;i<verified.bindings.size();++i)
            if(edgeBindingText(verified.bindings[i])!=edgeBindingText(mappings.bindings[i])) return false;
        auto temp=configPath_;temp += ".edge-tmp";
        // Do not overwrite a pre-existing staging file or directory.
        if(std::filesystem::exists(temp,ec) || ec) return false;
        if(temp.has_parent_path()) {
            std::filesystem::create_directories(temp.parent_path(),ec);
            if(ec) return false;
        }
        {
            std::ofstream out(temp,std::ios::binary|std::ios::trunc);
            if(!out) return false;
            out.write(result.data(),static_cast<std::streamsize>(result.size()));
            out.flush(); out.close();
            if(!out) {std::filesystem::remove(temp,ec);return false;}
        }
        std::filesystem::rename(temp,configPath_,ec);
        if(ec) {std::filesystem::remove(temp,ec);return false;}
        current_.edgeMappings=verified;
        return true;
    }

    void SettingsService::resetToDefaults()
    {
        const Config defaults{};

        if (
            current_.operatingMode !=
                defaults.operatingMode) {
            restartRequired_ = true;
        }

        // Global settings reset deliberately preserves independent Edge mappings.
        const auto edgeMappings = current_.edgeMappings;
        current_ = defaults;
        current_.radioOutput = resolvedRadioOutput(current_);
        current_.edgeMappings = edgeMappings;
    }

    void SettingsService::resetTouchpadBindingsToDefaults()
    {
        // Deliberately restore only the six custom shortcut actions.
        // Preserve the Touchpad master switch, custom weapons, audio,
        // haptic configuration, and all other user preferences.
        const Config defaults{};
        current_.swipeUpAction = defaults.swipeUpAction;
        current_.swipeDownAction = defaults.swipeDownAction;
        current_.swipeLeftAction = defaults.swipeLeftAction;
        current_.swipeRightAction = defaults.swipeRightAction;
        current_.rightTouchpadPressAction = defaults.rightTouchpadPressAction;
        current_.createButtonAction = defaults.createButtonAction;
    }

    const Config&
        SettingsService::current() const noexcept
    {
        return current_;
    }

    VoiceOutputChoice SettingsService::voiceOutput() const noexcept
    {
        // Display the preference even while the master or KB/M has muted the pad.
        return resolvedSlateOutput(current_);
    }

    void SettingsService::setVoiceOutput(VoiceOutputChoice choice) noexcept
    {
        if (choice == VoiceOutputChoice::NormalSpeakers) {
            // Keep the last controller mode for users who edit SpeakerComms in TOML.
            current_.speakerComms = false;
            return;
        }
        current_.speakerOutputMode = choice == VoiceOutputChoice::ControllerOnly
            ? SpeakerOutputMode::ControllerOnly : SpeakerOutputMode::Both;
        current_.speakerComms = true;
    }

    bool SettingsService::setBool(
        std::string_view key,
        bool value)
    {
        if (setGyroBool(current_.gyro,key,value)) return true;
        if (key == "DualSenseReconnectFix") {
            if (
                current_.operatingMode ==
                    OperatingMode::ReconnectFixOnly &&
                !value) {
                current_.dualSenseReconnectFix = true;
            } else {
                current_.dualSenseReconnectFix = value;
            }

            return true;
        }

        if (key == "TriggersAutoDisableKeyboardMouse") {
            current_.triggersAutoDisableKeyboardMouse = value;
            return true;
        }
        if (key == "HapticsAutoMuteKeyboardMouse") {
            current_.hapticsAutoMuteKeyboardMouse = value;
            return true;
        }

        if (key == "AdaptiveTriggers") {
            current_.adaptiveTriggers = value;
            return true;
        }

        if (key == "AdvancedHaptics") {
            current_.advancedHaptics = value;
            return true;
        }

        if (key == "WeaponHaptics") {
            current_.weaponHaptics = value;
            return true;
        }

        if (key == "CustomWeaponsEnabled") {
            current_.customWeaponsEnabled = value;
            return true;
        }
        if (key == "CustomWeaponAdaptiveTriggersEnabled") {
            current_.customWeaponAdaptiveTriggersEnabled = value;
            return true;
        }

        if (key == "WeaponHapticsBallisticHandguns") {
            current_.weaponHapticsBallisticHandguns = value;
            return true;
        }

        if (key == "WeaponHapticsRapidBallistics") {
            current_.weaponHapticsRapidBallistics = value;
            return true;
        }

        if (key == "WeaponHapticsBallisticRifles") {
            current_.weaponHapticsBallisticRifles = value;
            return true;
        }

        if (key == "WeaponHapticsPrecisionBallistics") {
            current_.weaponHapticsPrecisionBallistics = value;
            return true;
        }

        if (key == "WeaponHapticsShotguns") {
            current_.weaponHapticsShotguns = value;
            return true;
        }

        if (key == "WeaponHapticsHeavyBallistics") {
            current_.weaponHapticsHeavyBallistics = value;
            return true;
        }

        if (key == "WeaponHapticsLaunchers") {
            current_.weaponHapticsLaunchers = value;
            return true;
        }

        if (key == "WeaponHapticsMagnetic") {
            current_.weaponHapticsMagnetic = value;
            return true;
        }

        if (key == "WeaponHapticsLaser") {
            current_.weaponHapticsLaser = value;
            return true;
        }

        if (key == "WeaponHapticsParticle") {
            current_.weaponHapticsParticle = value;
            return true;
        }

        if (key == "WeaponHapticsSustainedEnergy") {
            current_.weaponHapticsSustainedEnergy = value;
            return true;
        }

        if (key == "WeaponHapticsEM") {
            current_.weaponHapticsEM = value;
            return true;
        }

        if (key == "WeaponHapticsMelee") {
            current_.weaponHapticsMelee = value;
            return true;
        }
        if (key == "MusicHapticsEnabled") {
            current_.musicHapticsEnabled = value;
            return true;
        }

        if (key == "BoostpackHaptics") {
            current_.boostpackHaptics = value;
            return true;
        }

        if (key == "ControllerSpeaker") {
            current_.controllerSpeaker = value;
            return true;
        }

        if (key == "SpeakerAutoMuteKeyboardMouse") {
            current_.speakerAutoMuteKeyboardMouse = value;
            return true;
        }

        if (key == "SpeakerComms") {
            current_.speakerComms = value;
            return true;
        }

        if (key == "SpeakerScannerUI") {
            current_.speakerScannerUI = value;
            return true;
        }

        if (key == "SpeakerMenuSounds") {
            current_.speakerMenuSounds = value;
            return true;
        }

        if (key == "SpeakerWeapons") {
            current_.speakerWeapons = value;
            return true;
        }

        if (key == "CustomWeaponSpeakerAudioEnabled") {
            current_.customWeaponSpeakerAudioEnabled = value;
            return true;
        }

        if (key == "SpeakerDigipick") {
            current_.speakerDigipick = value;
            return true;
        }

        if (key == "SpeakerCrafting") {
            current_.speakerCrafting = value;
            return true;
        }

        if (key == "SpeakerShipSystems") {
            current_.speakerShipSystems = value;
            return true;
        }
        if (key == "SpeakerLandVehicle") {
            current_.speakerLandVehicle = value;
            return true;
        }

        if (key == "SpeakerBoostpack") {
            current_.speakerBoostpack = value;
            return true;
        }

        if (key == "Lightbar") {
            current_.lightbar = value;
            return true;
        }

        if (key == "Touchpad") {
            current_.touchpad = value;
            return true;
        }

         if (key == "BluetoothPowerOffOnExit") {
            current_.bluetoothPowerOffOnExit = value;
            return true;
        }

        if (key == "BluetoothIdleTimeoutEnabled") {
            current_.bluetoothIdleTimeoutEnabled = value;
            return true;
        }

        if (key == "DebugLogging") {
            current_.debugLogging = value;
            return true;
        }
        if (key == "KeepLogHistory") {
            current_.keepLogHistory = value;
            return true;
        }

        return false;
    }

    bool SettingsService::setFloat(
        std::string_view key,
        float value)
    {
        if (key.starts_with("Gyro")) return setGyroFloat(current_.gyro,key,value);
        if (key == "TriggerStrength") {
            current_.triggerStrength =
                std::clamp(value, 0.0F, 1.0F);
            return true;
        }

        if (key == "HapticStrength") {
            current_.hapticStrength =
                clampHapticStrengthSetting(value);
            return true;
        }

        if (key == "BluetoothHapticStrength") {
            current_.bluetoothHapticStrength =
                std::clamp(value, 0.0F, 1.0F);
            return true;
        }

        if (key == "WeaponHapticsBallisticHandgunsStrength") {
            current_.weaponHapticsBallisticHandgunsStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsRapidBallisticsStrength") {
            current_.weaponHapticsRapidBallisticsStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsBallisticRiflesStrength") {
            current_.weaponHapticsBallisticRiflesStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsPrecisionBallisticsStrength") {
            current_.weaponHapticsPrecisionBallisticsStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsShotgunsStrength") {
            current_.weaponHapticsShotgunsStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsHeavyBallisticsStrength") {
            current_.weaponHapticsHeavyBallisticsStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsLaunchersStrength") {
            current_.weaponHapticsLaunchersStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsMagneticStrength") {
            current_.weaponHapticsMagneticStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsLaserStrength") {
            current_.weaponHapticsLaserStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsParticleStrength") {
            current_.weaponHapticsParticleStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsSustainedEnergyStrength") {
            current_.weaponHapticsSustainedEnergyStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsEMStrength") {
            current_.weaponHapticsEMStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "WeaponHapticsMeleeStrength") {
            current_.weaponHapticsMeleeStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (key == "MusicHapticsStrength") {
            current_.musicHapticsStrength =
                std::clamp(value, 0.0F, 2.0F);
            return true;
        }

        if (key == "BoostpackHapticsStrength") {
            current_.boostpackHapticsStrength =
                std::clamp(value, 0.0F, 3.0F);
            return true;
        }

        if (const auto* volume = speakerVolumeSetting(key)) {
            if (!std::isfinite(value)) return false;
            current_.*(volume->field) = std::clamp(value, 0.0F, 1.0F);
            return true;
        }

        if (key == "BluetoothIdleTimeoutMinutes") {
            current_.bluetoothIdleTimeoutMinutes =
                std::clamp(
                    std::round(value),
                    1.0F,
                    60.0F);
            return true;
        }

        return false;
    }

    bool SettingsService::setString(
        std::string_view key,
        std::string_view value)
    {
        value = trimQuotes(value);
        if (key.starts_with("Gyro")) return setGyroString(current_.gyro,key,value);

        if (key == "OperatingMode") {
            OperatingMode mode{};

            if (value == "Full") {
                mode = OperatingMode::Full;
            } else if (
                value == "ReconnectFixOnly") {
                mode =
                    OperatingMode::ReconnectFixOnly;
            } else {
                return false;
            }

            if (current_.operatingMode != mode) {
                restartRequired_ = true;
            }

            current_.operatingMode = mode;

            if (
                mode ==
                OperatingMode::ReconnectFixOnly) {
                current_.dualSenseReconnectFix = true;
            }

            return true;
        }

        if (key == "ShipEngineHapticsMode") {
            ShipEngineHapticsMode mode{};
            if (!parseShipEngineHapticsMode(value, mode)) return false;
            current_.shipEngineHapticsMode = mode;
            return true;
        }

        if (key == "RadioOutput") {
            const auto choice = parseVoiceOutputChoice(value);
            if (!choice) return false;
            setRadioOutput(*choice);
            return true;
        }

        if (key == "SpeakerOutputMode") {
            if (value == "Both") {
                current_.speakerOutputMode =
                    SpeakerOutputMode::Both;
                return true;
            }

            if (value == "ControllerOnly") {
                current_.speakerOutputMode =
                    SpeakerOutputMode::ControllerOnly;
                return true;
            }

            return false;
        }

        if (key == "SwipeUpAction" || key == "SwipeDownAction" ||
            key == "SwipeLeftAction" || key == "SwipeRightAction" ||
            key == "RightTouchpadPressAction" || key == "CreateButtonAction") {
            TouchpadShortcut shortcut{};
            if (!parseTouchpadShortcut(value, shortcut)) {
                return false;
            }
            if (key == "SwipeUpAction") current_.swipeUpAction = shortcut;
            else if (key == "SwipeDownAction") current_.swipeDownAction = shortcut;
            else if (key == "SwipeLeftAction") current_.swipeLeftAction = shortcut;
            else if (key == "SwipeRightAction") current_.swipeRightAction = shortcut;
            else if (key == "RightTouchpadPressAction") current_.rightTouchpadPressAction = shortcut;
            else current_.createButtonAction = shortcut;
            return true;
        }

        if (key == "SpeakerVoiceLanguage") {
            if (value == "English") {
                current_.speakerVoiceLanguage =
                    SpeakerVoiceLanguage::English;
                return true;
            }
            if (value == "Auto") {
                current_.speakerVoiceLanguage =
                    SpeakerVoiceLanguage::Auto;
                return true;
            }
            if (value == "French") {
                current_.speakerVoiceLanguage =
                    SpeakerVoiceLanguage::French;
                return true;
            }
            if (value == "German") {
                current_.speakerVoiceLanguage =
                    SpeakerVoiceLanguage::German;
                return true;
            }
            if (value == "Spanish") {
                current_.speakerVoiceLanguage =
                    SpeakerVoiceLanguage::Spanish;
                return true;
            }
            if (value == "Japanese") {
                current_.speakerVoiceLanguage =
                    SpeakerVoiceLanguage::Japanese;
                return true;
            }

            return false;
        }

        return false;
    }

    bool SettingsService::restartRequired()
        const noexcept
    {
        return restartRequired_ || current_.keepLogHistory != startupLogHistory_;
    }
}