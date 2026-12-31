#include "StarfieldDualSense/SettingsMenu.h"
#include <StarfieldDualSense/EdgeEditorDraft.h>
#include <StarfieldDualSense/GyroAimMailbox.h>

#include <SFSEMCP/SFSEMenuFramework.hpp>

#include <algorithm>
#include <array>
#include <iterator>
#include <string_view>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <optional>

namespace sds
{
    namespace
    {
        std::unique_ptr<SettingsService> g_settings;
        SettingsMenuLog g_log = nullptr;
        SettingsMenuApply g_apply = nullptr;
        SettingsMenuApply g_applyEdge = nullptr;
        std::optional<EdgeEditorDraft> g_edgeDraft;
        enum class EdgeResetChoice { None, Defaults, Clear };
        EdgeResetChoice g_edgeResetChoice=EdgeResetChoice::None;
        std::string g_status;
        enum class NoticeSeverity { Info, Warning, Error };
        NoticeSeverity g_statusSeverity=NoticeSeverity::Info;

        void setStatus(std::string message, NoticeSeverity severity=NoticeSeverity::Info) {
            g_status=std::move(message);
            g_statusSeverity=severity;
        }

        // Use the authenticated SDK resolver, not an independent DLL lookup.
        // Both style exports must be available; otherwise retain readable prefixed text.
        void renderNotice(NoticeSeverity severity, const char* message) {
            if(severity==NoticeSeverity::Info) {
                ImGuiMCP::TextWrapped("%s",message);
                return;
            }
            const auto line=std::string(severity==NoticeSeverity::Error?"ERROR: ":"WARNING: ")+message;
            using Push=void (*)(ImGuiMCP::ImGuiCol, const ImGuiMCP::ImVec4);
            using Pop=void (*)(int);
            static const auto push=GetMenuFrameworkFunction<Push>("igPushStyleColor_Vec4");
            static const auto pop=GetMenuFrameworkFunction<Pop>("igPopStyleColor");
            if(push && pop) {
                push(ImGuiMCP::ImGuiCol_Text, ImGuiMCP::ImVec4{1.0F,0.36F,0.36F,1.0F});
                ImGuiMCP::TextWrapped("%s",line.c_str());
                pop(1);
            } else ImGuiMCP::TextWrapped("%s",line.c_str());
        }
        void renderStatus() {
            if(!g_status.empty()) renderNotice(g_statusSeverity,g_status.c_str());
        }
        bool g_registered = false;

        void logLine(std::string_view text) noexcept
        {
            if (g_log) {
                g_log(text);
            }
        }

        void applyCurrentSettings() noexcept
        {
            if (g_apply && g_settings) {
                g_apply(g_settings->current());
            }
        }

        const SettingDescriptor* findDescriptor(std::string_view key) noexcept
        {
            for (const auto& descriptor : settingDescriptors()) {
                if (descriptor.key == key) {
                    return &descriptor;
                }
            }
            return nullptr;
        }

        bool readBool(std::string_view key, const Config& c, bool& value) noexcept
        {
            if (key == "GyroEnabled") { value=c.gyro.enabled; return true; }
            if (key == "GyroShipEnabled") { value=c.gyro.shipGyro; return true; }
            if (key == "GyroLandVehicleEnabled") { value=c.gyro.landVehicleGyro; return true; }
            if (key == "GyroShipInvertHorizontal") { value=c.gyro.shipInvertHorizontal; return true; }
            if (key == "GyroShipInvertVertical") { value=c.gyro.shipInvertVertical; return true; }
            if (key == "GyroLandInvertSteering") { value=c.gyro.landInvertSteering; return true; }
            if (key == "GyroLandTiltDrive") { value=c.gyro.landTiltDrive; return true; }
            if (key == "GyroLandInvertDrive") { value=c.gyro.landInvertDrive; return true; }
            if (key == "GyroInvertHorizontal") { value=c.gyro.invertHorizontal; return true; }
            if (key == "GyroInvertVertical") { value=c.gyro.invertVertical; return true; }
            if (key == "DualSenseReconnectFix") value = c.dualSenseReconnectFix;
            else if (key == "AdaptiveTriggers") value = c.adaptiveTriggers;
            else if (key == "TriggersAutoDisableKeyboardMouse") value = c.triggersAutoDisableKeyboardMouse;
            else if (key == "HapticsAutoMuteKeyboardMouse") value = c.hapticsAutoMuteKeyboardMouse;
            else if (key == "AdvancedHaptics") value = c.advancedHaptics;
            else if (key == "WeaponHaptics") value = c.weaponHaptics;
            else if (key == "CustomWeaponsEnabled") value = c.customWeaponsEnabled;
            else if (key == "CustomWeaponAdaptiveTriggersEnabled") value = c.customWeaponAdaptiveTriggersEnabled;
            else if (key == "WeaponHapticsBallisticHandguns") value = c.weaponHapticsBallisticHandguns;
            else if (key == "WeaponHapticsRapidBallistics") value = c.weaponHapticsRapidBallistics;
            else if (key == "WeaponHapticsBallisticRifles") value = c.weaponHapticsBallisticRifles;
            else if (key == "WeaponHapticsPrecisionBallistics") value = c.weaponHapticsPrecisionBallistics;
            else if (key == "WeaponHapticsShotguns") value = c.weaponHapticsShotguns;
            else if (key == "WeaponHapticsHeavyBallistics") value = c.weaponHapticsHeavyBallistics;
            else if (key == "WeaponHapticsLaunchers") value = c.weaponHapticsLaunchers;
            else if (key == "WeaponHapticsMagnetic") value = c.weaponHapticsMagnetic;
            else if (key == "WeaponHapticsLaser") value = c.weaponHapticsLaser;
            else if (key == "WeaponHapticsParticle") value = c.weaponHapticsParticle;
            else if (key == "WeaponHapticsSustainedEnergy") value = c.weaponHapticsSustainedEnergy;
            else if (key == "WeaponHapticsEM") value = c.weaponHapticsEM;
            else if (key == "WeaponHapticsMelee") value = c.weaponHapticsMelee;
            else if (key == "MusicHapticsEnabled") value = c.musicHapticsEnabled;
            else if (key == "BoostpackHaptics") value = c.boostpackHaptics;
            else if (key == "ControllerSpeaker") value = c.controllerSpeaker;
            else if (key == "SpeakerAutoMuteKeyboardMouse") value = c.speakerAutoMuteKeyboardMouse;
            else if (key == "SpeakerScannerUI") value = c.speakerScannerUI;
            else if (key == "SpeakerMenuSounds") value = c.speakerMenuSounds;
            else if (key == "SpeakerWeapons") value = c.speakerWeapons;
            else if (key == "CustomWeaponSpeakerAudioEnabled") value = c.customWeaponSpeakerAudioEnabled;
            else if (key == "SpeakerDigipick") value = c.speakerDigipick;
            else if (key == "SpeakerCrafting") value = c.speakerCrafting;
            else if (key == "SpeakerShipSystems") value = c.speakerShipSystems;
            else if (key == "SpeakerLandVehicle") value = c.speakerLandVehicle;
            else if (key == "SpeakerBoostpack") value = c.speakerBoostpack;
            else if (key == "Lightbar") value = c.lightbar;
            else if (key == "Touchpad") value = c.touchpad;
            else if (key == "BluetoothPowerOffOnExit") value = c.bluetoothPowerOffOnExit;
            else if (key == "BluetoothIdleTimeoutEnabled") value = c.bluetoothIdleTimeoutEnabled;
            else if (key == "DebugLogging") value = c.debugLogging;
            else if (key == "KeepLogHistory") value = c.keepLogHistory;
            else return false;
            return true;
        }

        bool readFloat(std::string_view key, const Config& c, float& value) noexcept
        {
            if (key == "GyroHorizontalSensitivity") { value=c.gyro.horizontalSensitivity; return true; }
            if (key == "GyroVerticalSensitivity") { value=c.gyro.verticalSensitivity; return true; }
            if (key == "GyroMaximumSpeed") { value=c.gyro.maximumSpeed; return true; }
            if (key == "GyroDeadzone") { value=c.gyro.deadzone; return true; }
            if (key == "GyroSmoothingMs") { value=c.gyro.smoothingMs; return true; }
            if (key == "GyroShipHorizontalSensitivity") { value=c.gyro.shipHorizontalSensitivity; return true; }
            if (key == "GyroShipVerticalSensitivity") { value=c.gyro.shipVerticalSensitivity; return true; }
            if (key == "GyroShipMaximumSpeed") { value=c.gyro.shipMaximumSpeed; return true; }
            if (key == "GyroShipDeadzone") { value=c.gyro.shipDeadzone; return true; }
            if (key == "GyroShipSmoothingMs") { value=c.gyro.shipSmoothingMs; return true; }
            if (key == "GyroLandSensitivity") { value=c.gyro.landSensitivity; return true; }
            if (key == "GyroLandMaximumSteering") { value=c.gyro.landMaximumSteering; return true; }
            if (key == "GyroLandDeadzoneDegrees") { value=c.gyro.landDeadzoneDegrees; return true; }
            if (key == "GyroLandSmoothingMs") { value=c.gyro.landSmoothingMs; return true; }
            if (key == "GyroLandFullTurnDegrees") { value=c.gyro.landFullTurnDegrees; return true; }
            if (key == "GyroLandDriveDeadzoneDegrees") { value=c.gyro.landDriveDeadzoneDegrees; return true; }
            if (key == "GyroLandFullDriveDegrees") { value=c.gyro.landFullDriveDegrees; return true; }
            if (key == "GyroLandMaximumDrive") { value=c.gyro.landMaximumDrive; return true; }
            if (key == "TriggerStrength") value = c.triggerStrength;
            else if (key == "HapticStrength") value = c.hapticStrength;
            else if (key == "BluetoothHapticStrength") value = c.bluetoothHapticStrength;
            else if (key == "WeaponHapticsBallisticHandgunsStrength") value = c.weaponHapticsBallisticHandgunsStrength;
            else if (key == "WeaponHapticsRapidBallisticsStrength") value = c.weaponHapticsRapidBallisticsStrength;
            else if (key == "WeaponHapticsBallisticRiflesStrength") value = c.weaponHapticsBallisticRiflesStrength;
            else if (key == "WeaponHapticsPrecisionBallisticsStrength") value = c.weaponHapticsPrecisionBallisticsStrength;
            else if (key == "WeaponHapticsShotgunsStrength") value = c.weaponHapticsShotgunsStrength;
            else if (key == "WeaponHapticsHeavyBallisticsStrength") value = c.weaponHapticsHeavyBallisticsStrength;
            else if (key == "WeaponHapticsLaunchersStrength") value = c.weaponHapticsLaunchersStrength;
            else if (key == "WeaponHapticsMagneticStrength") value = c.weaponHapticsMagneticStrength;
            else if (key == "WeaponHapticsLaserStrength") value = c.weaponHapticsLaserStrength;
            else if (key == "WeaponHapticsParticleStrength") value = c.weaponHapticsParticleStrength;
            else if (key == "WeaponHapticsSustainedEnergyStrength") value = c.weaponHapticsSustainedEnergyStrength;
            else if (key == "WeaponHapticsEMStrength") value = c.weaponHapticsEMStrength;
            else if (key == "WeaponHapticsMeleeStrength") value = c.weaponHapticsMeleeStrength;
            else if (key == "MusicHapticsStrength") value = c.musicHapticsStrength;
            else if (key == "BoostpackHapticsStrength") value = c.boostpackHapticsStrength;
            else if (const auto* volume = speakerVolumeSetting(key)) value = c.*(volume->field);
            else if (key == "BluetoothIdleTimeoutMinutes") value = c.bluetoothIdleTimeoutMinutes;
            else return false;
            return true;
        }

        void saveAfterEdit(std::string_view key)
        {
            if (!g_settings) return;
            if (g_settings->save()) {
                setStatus("Saved " + std::string(key) + " to TOML.");
            } else {
                setStatus("Failed to save " + std::string(key) + " to TOML.",NoticeSeverity::Error);
            }
        }

        void renderDescription(const SettingDescriptor& descriptor)
        {
            const std::string description(descriptor.description);
            ImGuiMCP::TextWrapped("%s", description.c_str());
            if (descriptor.applyMode == SettingApplyMode::RestartRequired) {
                renderNotice(NoticeSeverity::Warning,"Requires a Starfield restart after changing this setting.");
            }
        }

        // A row is only a display position. Persist the corresponding value,
        // even when filtering removes rows or their presentation order changes.
        template<typename T> struct MenuChoice { T value; const char* label; };

        template<typename T, std::size_t N>
        std::optional<T> chooseValue(const char* label, T current, const MenuChoice<T> (&options)[N])
        {
            std::array<const char*,N> labels{};
            int index=-1;
            for(std::size_t i=0;i<N;++i) {
                labels[i]=options[i].label;
                if(options[i].value==current) index=static_cast<int>(i);
            }
            if(!ImGuiMCP::Combo(label,&index,labels.data(),static_cast<int>(N)) ||
               index<0 || index>=static_cast<int>(N)) return std::nullopt;
            return options[index].value;
        }

        void renderControl(const SettingsMenuControlDescriptor& control, const SettingDescriptor& descriptor)
        {
            const std::string label(descriptor.label);

            if (control.kind == SettingsControlKind::Boolean) {
                bool value = false;
                if (readBool(control.key, g_settings->current(), value) &&
                    ImGuiMCP::Checkbox(label.c_str(), &value)) {
                    if (g_settings->setBool(control.key, value)) {
                        applyCurrentSettings();
                        saveAfterEdit(control.key);
                    }
                }
            } else if (control.kind == SettingsControlKind::Float) {
                float value = 0.0F;
                if (readFloat(control.key, g_settings->current(), value)) {
                    const bool changed = ImGuiMCP::SliderFloat(
                        label.c_str(), &value, control.minValue, control.maxValue, "%.2f");
                    if (changed && g_settings->setFloat(control.key, value)) {
                        applyCurrentSettings();
                    }
                    if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                        saveAfterEdit(control.key);
                    }
                }
            } else if (control.kind == SettingsControlKind::GyroActivation) {
                constexpr MenuChoice<GyroActivationMode> modes[]{
                    {GyroActivationMode::Always,"Always On"}, {GyroActivationMode::WeaponDrawn,"Weapon Drawn"},
                    {GyroActivationMode::Aim,"While Aiming (L2)"}};
                const auto mode=chooseValue(label.c_str(),g_settings->current().gyro.activation,modes);
                if(mode && g_settings->setString(control.key,gyroActivationValue(*mode))) {
                    applyCurrentSettings();saveAfterEdit(control.key);
                }
            } else if (control.kind == SettingsControlKind::GyroSpace) {
                constexpr MenuChoice<GyroAimingSpace> spaces[]{
                    {GyroAimingSpace::Controller,"Controller-relative"}, {GyroAimingSpace::Gravity,"Gravity-relative"}};
                const auto space=chooseValue(label.c_str(),g_settings->current().gyro.aimingSpace,spaces);
                if(space && g_settings->setString(control.key,gyroAimingSpaceValue(*space))) {
                    applyCurrentSettings();saveAfterEdit(control.key);
                }
            } else if (control.kind == SettingsControlKind::TouchpadShortcut) {
                const auto& config = g_settings->current();
                TouchpadShortcut selected = TouchpadShortcut::Disabled;
                if (control.key == "SwipeUpAction") selected = config.swipeUpAction;
                else if (control.key == "SwipeDownAction") selected = config.swipeDownAction;
                else if (control.key == "SwipeLeftAction") selected = config.swipeLeftAction;
                else if (control.key == "SwipeRightAction") selected = config.swipeRightAction;
                else if (control.key == "RightTouchpadPressAction") selected = config.rightTouchpadPressAction;
                else if (control.key == "CreateButtonAction") selected = config.createButtonAction;

                using Action=TouchpadShortcut;
                constexpr MenuChoice<Action> actions[]{
                    {Action::Disabled,"Disabled"}, {Action::DataMenu,"Data Menu"},
                    {Action::Inventory,"Inventory"}, {Action::Map,"Map"}, {Action::Missions,"Missions"},
                    {Action::PhotoMode,"Photo Mode"}, {Action::Powers,"Powers"}, {Action::Skills,"Skills"},
                    {Action::TogglePOV,"Toggle POV"}};
                const auto action=chooseValue(label.c_str(),selected,actions);
                if(action && g_settings->setString(control.key,touchpadShortcutValue(*action))) {
                    applyCurrentSettings();
                    saveAfterEdit(control.key);
                }
            } else if (control.kind == SettingsControlKind::OperatingMode) {
                int current = g_settings->current().operatingMode == OperatingMode::ReconnectFixOnly ? 1 : 0;
                const char* items[] = { "Full", "Reconnect Fix Only" };
                if (ImGuiMCP::Combo(label.c_str(), &current, items, 2)) {
                    if (g_settings->setString("OperatingMode", current == 1 ? "ReconnectFixOnly" : "Full")) {
                        applyCurrentSettings();
                        saveAfterEdit(control.key);
                    }
                }
            } else if (control.kind == SettingsControlKind::ShipEngineHapticsMode) {
                using Mode=ShipEngineHapticsMode;
                constexpr MenuChoice<Mode> modes[]{
                    {Mode::AcceleratingOnly,"Accelerating Only"}, {Mode::BoostOnly,"Boost Only"},
                    {Mode::Continuous,"Continuous"}, {Mode::Off,"Off"}};
                const auto mode=chooseValue(label.c_str(),g_settings->current().shipEngineHapticsMode,modes);
                if(mode && g_settings->setString("ShipEngineHapticsMode",shipEngineHapticsModeValue(*mode))) {
                    applyCurrentSettings();
                    saveAfterEdit(control.key);
                }
            } else if (control.kind == SettingsControlKind::SpeakerOutputMode) {
                using Output = VoiceOutputChoice;
                constexpr MenuChoice<Output> choices[]{
                    {Output::NormalSpeakers, "Normal Speakers"},
                    {Output::ControllerOnly, "Controller Only"},
                    {Output::Both, "Both"}};
                const bool radio = control.key == "RadioOutput";
                const auto selected = radio ? g_settings->radioOutput() : g_settings->voiceOutput();
                if (const auto output = chooseValue(label.c_str(), selected, choices)) {
                    if (radio) g_settings->setRadioOutput(*output);
                    else g_settings->setVoiceOutput(*output);
                    applyCurrentSettings();
                    saveAfterEdit(label);
                }
            } else if (control.kind == SettingsControlKind::SpeakerVoiceLanguage) {
                using Language=SpeakerVoiceLanguage;
                constexpr MenuChoice<Language> languages[]{
                    {Language::Auto,"Auto (Game Language)"}, {Language::English,"English"},
                    {Language::French,"French"}, {Language::German,"German"},
                    {Language::Japanese,"Japanese"}, {Language::Spanish,"Spanish"}};
                const auto language=chooseValue(label.c_str(),g_settings->current().speakerVoiceLanguage,languages);
                if(language) {
                    for(const auto& entry:languages) if(entry.value==*language) {
                        const char* token=*language==Language::Auto?"Auto":entry.label;
                        if(g_settings->setString("SpeakerVoiceLanguage",token)) {
                            applyCurrentSettings();
                            saveAfterEdit(control.key);
                        }
                        break;
                    }
                }
            }
        }

        void renderControlsForTab(SettingsMenuTab tab)
        {
            if (!g_settings) return;
            const auto controls = settingsMenuControls();
            for (std::size_t i = 0; i < controls.size(); ++i) {
                const auto& control = controls[i];
                if (control.tab == tab) {
                    const auto* descriptor = findDescriptor(control.key);
                    if (!descriptor) continue;
                    if (tab == SettingsMenuTab::Gyro) {
                        if (control.key == "GyroEnabled") ImGuiMCP::TextWrapped("%s", "On-Foot Gyro (Enable Gyro is the master switch)");
                        if (control.key == "GyroShipEnabled") ImGuiMCP::TextWrapped("%s", "Ship Gyro");
                        if (control.key == "GyroLandVehicleEnabled") ImGuiMCP::TextWrapped("%s", "Land Vehicle Gyro");
                    }
                    renderControl(control, *descriptor);
                    // Keep a category and its volume together, with one shared description.
                    if (tab == SettingsMenuTab::ControllerSpeaker && i + 1 < controls.size()) {
                        const auto& next = controls[i + 1];
                        if (next.tab == tab && next.key != "SpeakerVolume" && speakerVolumeSetting(next.key)) {
                            if (const auto* volume = findDescriptor(next.key)) {
                                renderControl(next, *volume);
                                ++i;
                            }
                        }
                    }
                    renderDescription(*descriptor);
                    ImGuiMCP::Separator();
                    if (control.key == "GyroLandInvertDrive" && ImGuiMCP::Button("Recenter Land Tilt")) {
                        gyroAimMailbox().recenterLandTilt();
                        setStatus("Return to the rover and hold the controller still with the left stick centered for half a second.");
                    }
                    if (tab == SettingsMenuTab::ControllerFeatures &&
                        control.key == "SwipeRightAction") {
                        if (ImGuiMCP::Button("Reset Touchpad Bindings to SAD Defaults")) {
                            g_settings->resetTouchpadBindingsToDefaults();
                            applyCurrentSettings();
                            if(g_settings->save()) setStatus("SAD touchpad bindings restored and saved.");
                            else setStatus("SAD touchpad bindings restored in memory; TOML save failed.",NoticeSeverity::Error);
                        }
                        ImGuiMCP::TextWrapped(
                            "%s",
                            "Restores only SAD's six default shortcuts. Touchpad master switch and other settings are preserved.");
                        ImGuiMCP::Separator();
                    }
                }
            }
            if(tab==SettingsMenuTab::Gyro && ImGuiMCP::Button("Reset Gyro to SAD Defaults")) {
                g_settings->resetGyroToDefaults();
                applyCurrentSettings();
                if(g_settings->save()) setStatus("SAD gyro settings restored and saved.");
                else setStatus("SAD gyro settings restored in memory; TOML save failed.",NoticeSeverity::Error);
            }
        }

        void renderDiagnostics()
        {
            renderControlsForTab(SettingsMenuTab::DiagnosticsStatus);
            const auto api = SFSEMenuFramework::GetMenuFrameworkAPIVersion();
            const std::string apiLine = "SFSE Menu Framework API version: " + std::to_string(api);
            ImGuiMCP::TextUnformatted(apiLine.c_str());
            ImGuiMCP::TextUnformatted("Config: Data/SFSE/Plugins/StarfieldDualSense.toml");
        }

        // Independent drafts for every button; a single explicit transaction.
        constexpr std::array<const char*,4> kEdgeButtonLabels{"Left Fn","Right Fn","Left Back","Right Back"};
        void commitEdge(EdgeMappingConfig next, const char* operation) {
            next.invalidMask=0;
            std::string details=std::string("EDGE PHASE9 B3 MENU: operation=")+operation+
                " enabled="+(next.enabled?"true":"false");
            for(std::size_t i=0;i<next.bindings.size();++i)
                details+=" "+std::string(kEdgeBindingKeys[i])+"="+edgeBindingText(next.bindings[i]);
            logLine(details+" result=REQUEST");
            if(g_settings->saveEdgeMappings(next)) {
                if(g_applyEdge) g_applyEdge(g_settings->current());
                logLine(details+" result=SAVED");
                setStatus(std::string(operation)+": saved to TOML. New assignments activate after old inputs release.");
                g_edgeDraft.reset();
                g_edgeResetChoice=EdgeResetChoice::None;
            } else {
                logLine(details+" result=SAVE_FAILED");
                setStatus("Edge mapping not saved or applied. Check the TOML and file permissions.",NoticeSeverity::Error);
            }
        }
        struct EdgeMenuItem {
            EdgeTarget target;
            std::string label;
        };

        // The runtime arrays double as ownership indices, XInput lookup tables
        // and chord order. Build a separate, immutable menu once per process.
        const auto& edgeMenuItems() {
            static const auto items=[] {
                std::array<std::vector<EdgeMenuItem>,7> groups{};
                const auto add=[&](EdgeTarget target) {
                    const auto category=edgeTargetCategory(target);
                    auto label=edgeTargetName(target);
                    if(target.kind==EdgeTargetKind::NativeAction && edgeGyroAction(static_cast<EdgeNativeAction>(target.code)))
                        label=std::string("Gyro ")+edgeNativeActionName(static_cast<EdgeNativeAction>(target.code));
                    groups[category].push_back({target,std::move(label)});
                };
                for(auto t:kEdgePcTargets) add(t);
                for(auto b:kEdgeControllerButtons) add({EdgeTargetKind::Controller,static_cast<std::uint32_t>(b)});
                const auto actions=[&](const auto& catalog) {
                    for(auto a:catalog) add({EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(a)});
                };
                actions(kEdgeNativeActions);
                actions(kEdgeSpecificPowerActions);
                actions(kEdgeGyroActions);

                const auto rank=[](const EdgeMenuItem& item) -> unsigned {
                    // Single-letter and numeric keys have contiguous VK ranges.
                    // F7 has an early internal index, but its VK is still 0x76.
                    const auto [kind,code]=item.target;
                    const auto position=[](const auto& order, std::string_view name) {
                        return static_cast<unsigned>(std::find(std::begin(order),std::end(order),name)-std::begin(order));
                    };
                    if(kind==EdgeTargetKind::Keyboard) {
                        if(code>=0x41 && code<=0x5A) return code-0x41;
                        if(code>=0x30 && code<=0x39) return 26+code-0x30;
                        if(code>=0x70 && code<=0x7B) return 36+code-0x70;
                        constexpr std::string_view keys[]{
                            "Backspace","Enter","Escape","Space","Tab",
                            "LeftCtrl","RightCtrl","LeftShift","RightShift",
                            "Up","Down","Left","Right","Home","End","PageUp","PageDown","Insert","Delete",
                            "Backslash","Comma","Equals","Grave","LeftBracket","RightBracket",
                            "Minus","Period","Quote","Semicolon","Slash"};
                        return 48+position(keys,kEdgePcNames[*edgePcIndex(item.target)]);
                    }
                    if(kind==EdgeTargetKind::Mouse) return code; // Left, right, middle, X1, X2.
                    if(kind==EdgeTargetKind::Controller) {
                        constexpr std::string_view buttons[]{
                            "Circle","Cross","Square","Triangle","DpadUp","DpadDown","DpadLeft","DpadRight",
                            "L1","R1","L3","R3","Options"};
                        return position(buttons,edgeControllerName(code));
                    }
                    return 0; // Named actions sort alphabetically.
                };
                for(auto& group:groups) {
                    std::sort(group.begin(),group.end(),[&](const auto& a,const auto& b) {
                        const auto x=rank(a), y=rank(b);
                        return x!=y?x<y:a.label<b.label;
                    });
                }
                return groups;
            }();
            return items;
        }

        // Keep category identity independent of display position or late SFSE
        // registration. Unavailable saved entries remain editable and round-trip.
        std::optional<int> chooseEdgeCategory(const char* label, int current,
                const std::vector<EdgeCompanionActions::Row>& companions) {
            std::vector<MenuChoice<int>> options{
                {0,"None"},{3,"Controller"},{6,"Gyro"},{1,"Keyboard"},{2,"Mouse"},{4,"Native Starfield"},{5,"Powers"}};
            for(const auto& row:companions) {
                if(std::none_of(options.begin(),options.end(),[&](const auto& o){return o.value==row.category;}))
                    options.push_back({row.category,row.mod});
            }
            std::sort(options.begin()+1,options.end(),[](const auto& a,const auto& b) {
                return std::string_view(a.label)<b.label;
            });
            std::vector<const char*> labels;
            int index=-1;
            for(const auto& o:options) {
                if(o.value==current) index=static_cast<int>(labels.size());
                labels.push_back(o.label);
            }
            if(index<0) {
                index=static_cast<int>(labels.size());
                labels.push_back("Unavailable mod");
            }
            if(!ImGuiMCP::Combo(label,&index,labels.data(),static_cast<int>(labels.size()),12) ||
                index<0 || index>=static_cast<int>(options.size())) return std::nullopt;
            return options[static_cast<std::size_t>(index)].value;
        }

        void renderEdge() {
            const auto config=g_settings->current().edgeMappings;
            if(!g_edgeDraft || g_edgeDraft->saved!=config) {g_edgeDraft.emplace(config);g_edgeResetChoice=EdgeResetChoice::None;}
            auto& editor=*g_edgeDraft;
            if(g_edgeResetChoice!=EdgeResetChoice::None) {
                const bool defaults=g_edgeResetChoice==EdgeResetChoice::Defaults;
                const auto next=defaults?edgeSadDefaults():EdgeMappingConfig{};
                ImGuiMCP::TextUnformatted(defaults?"Restore SAD Defaults?":"Clear All Assignments?");
                renderNotice(NoticeSeverity::Warning,"This replaces all four saved Edge mappings and any unsaved Edge edits. Other SAD settings are preserved.");
                ImGuiMCP::TextUnformatted(next.enabled?"Edge mapping: Enabled":"Edge mapping: Disabled");
                for(std::size_t i=0;i<next.bindings.size();++i) {
                    const auto line=std::string(kEdgeButtonLabels[i])+": "+edgeBindingText(next.bindings[i]);
                    ImGuiMCP::TextWrapped("%s",line.c_str());
                }
                if(ImGuiMCP::Button(defaults?"Confirm Restore SAD Defaults":"Confirm Clear All Assignments")) {
                    commitEdge(next,defaults?"restore-defaults":"clear-all");
                    return;
                }
                ImGuiMCP::SameLine();
                if(ImGuiMCP::Button("Cancel Edge Reset")) {
                    logLine("EDGE PHASE9 B3 MENU: operation=reset result=CANCELLED");
                    g_edgeResetChoice=EdgeResetChoice::None;
                    setStatus("Edge reset cancelled. Saved mappings and unsaved edits retained.");
                }
                return;
            }
            ImGuiMCP::Checkbox("Enable Edge Button Mapping",&editor.enabled);
            if(!edgeLiveWorkerReady.load(std::memory_order_acquire))
                renderNotice(NoticeSeverity::Warning,"Live mapping runtime not ready. Saved settings take effect when the supported full runtime starts.");
            else if(edgeNativeActionMailbox().mappingSnapshot().pending)
                ImGuiMCP::TextWrapped("%s","Applying: waiting for previous mapped inputs to release.");
            else ImGuiMCP::TextUnformatted("Live mapping runtime ready.");
            ImGuiMCP::TextWrapped("%s","Edit any button, then Apply and Save All. Unsaved changes are not active. Alt and Windows keys are reserved.");
            if(config.invalidMask) renderNotice(NoticeSeverity::Warning,"TOML contains rejected assignments. Saving an Edge edit repairs rejected entries and duplicate keys.");
            for(std::size_t i=0;i<editor.buttons.size();++i) {
                const auto& d=editor.buttons[i];
                const auto summary=std::string(kEdgeButtonLabels[i])+": "+edgeBindingText(d.binding())+(editor.dirty(i)?" [Unsaved]":"")+(d.error()?" [Invalid]":"");
                renderNotice(d.error()?NoticeSeverity::Error:NoticeSeverity::Info,summary.c_str());
                if(editor.dirty(i)) {
                    const auto saved=std::string("  Saved: ")+edgeBindingText(config.bindings[i]);
                    ImGuiMCP::TextWrapped("%s",saved.c_str());
                }
            }
            ImGuiMCP::Separator();
            static int selected=0;
            ImGuiMCP::Combo("Edit button",&selected,kEdgeButtonLabels.data(),static_cast<int>(kEdgeButtonLabels.size()));
            if(selected<0 || selected>=static_cast<int>(editor.buttons.size())) selected=0;
            auto& draft=editor.buttons[static_cast<std::size_t>(selected)];
            auto companions=edgeCompanionActions().menu();
            std::sort(companions.begin(),companions.end(),[](const auto& a,const auto& b) {
                return std::string_view(a.action)<b.action;
            });
            constexpr MenuChoice<int> nonSemantic[]{{0,"None"},{3,"Controller"},{1,"Keyboard"},{2,"Mouse"}};
            ImGuiMCP::TextWrapped("Powers: all 24 Starborn powers. A power must be equipped for mapped powers to work. Uses the current unlocked rank. Locked powers will not cast.");
            ImGuiMCP::TextWrapped("Gyro Toggle: toggle free aiming (While Aiming) or pause/resume automatic activation (Always On or Weapon Drawn). Gyro Hold: motion aiming while held. Both respect Enable Gyro and gameplay context.");
            for(std::size_t slot=0;slot<draft.targets.size();++slot) {
                const auto suffix=std::to_string(slot+1);
                const auto previous=draft.categories[slot];
                bool otherNative=false;
                for(std::size_t j=0;j<draft.targets.size();++j)
                    if(j!=slot && edgeSemanticCategory(draft.categories[j])) otherNative=true;
                const auto categoryLabel="Target "+suffix+" category";
                const auto category=otherNative && !edgeSemanticCategory(previous)
                    ? chooseValue(categoryLabel.c_str(),previous,nonSemantic)
                    : chooseEdgeCategory(categoryLabel.c_str(),previous,companions);
                if(category) {
                    draft.categories[slot]=*category;
                    bool nativeConflict=false;
                    if(edgeSemanticCategory(draft.categories[slot])) {
                        for(std::size_t j=0;j<draft.targets.size();++j)
                            if(j!=slot && edgeSemanticCategory(draft.categories[j])) nativeConflict=true;
                    }
                    if(nativeConflict) {
                        draft.categories[slot]=previous;
                        setStatus("Only one Native Starfield, Power, Gyro or mod action is allowed per button. Original draft retained.",NoticeSeverity::Error);
                    } else draft.targets[slot].reset();
                }
                if(!draft.categories[slot]) {draft.targets[slot].reset();continue;}
                const auto selectedCategory=draft.categories[slot];
                std::vector<EdgeMenuItem> modItems;
                if(selectedCategory>=EdgeCompanionActions::firstCategory) {
                    for(const auto& row:companions)
                        if(row.category==selectedCategory)
                            modItems.push_back({{EdgeTargetKind::NativeAction,row.code},row.action});
                    const auto current=draft.targets[slot];
                    if(current && std::none_of(modItems.begin(),modItems.end(),[&](const auto& item) {
                        return item.target==*current;
                    })) {
                        modItems.push_back({*current,edgeTargetName(*current)+" (unavailable)"});
                        renderNotice(NoticeSeverity::Warning,"This saved mod action is unavailable. It will stay assigned until you change it.");
                    }
                }
                const auto& group=selectedCategory>=EdgeCompanionActions::firstCategory?
                    modItems:edgeMenuItems()[static_cast<std::size_t>(selectedCategory)];
                std::vector<EdgeTarget> choices;
                std::vector<const char*> labels{"Select target..."};
                choices.reserve(group.size());
                labels.reserve(group.size()+1);
                int index=0;
                for(const auto& item:group) {
                    if(!draft.canChoose(slot,item.target)) continue;
                    choices.push_back(item.target);
                    labels.push_back(item.label.c_str());
                    if(draft.targets[slot]==item.target) index=static_cast<int>(choices.size());
                }
                if(ImGuiMCP::Combo(("Target "+suffix).c_str(),&index,labels.data(),static_cast<int>(labels.size()),12))
                    draft.targets[slot]=index>0 && index<=static_cast<int>(choices.size())?std::optional<EdgeTarget>{choices[static_cast<std::size_t>(index-1)]}:std::nullopt;
            }
            if(ImGuiMCP::Button("Unassign Selected Button")) draft={};
            for(std::size_t i=0;i<editor.buttons.size();++i) if(const auto* error=editor.buttons[i].error()) {
                const auto message=std::string(kEdgeButtonLabels[i])+": "+error;
                renderNotice(NoticeSeverity::Error,message.c_str());
            }
            if(const auto duplicates=editor.duplicateCompanions()) {
                std::string message="Assign each mod action to only one Edge button. Check";
                for(std::size_t i=0;i<editor.buttons.size();++i)
                    if(duplicates&(1u<<i)) message+=std::string(" [")+kEdgeButtonLabels[i]+"]";
                renderNotice(NoticeSeverity::Error,message.c_str());
            }
            const auto candidate=editor.candidate();
            renderNotice(editor.dirty()?NoticeSeverity::Warning:NoticeSeverity::Info,editor.dirty()?"Unsaved changes. Apply all to activate.":"No unsaved changes.");
            if(editor.enabled!=config.enabled) renderNotice(NoticeSeverity::Warning,config.enabled?"Saved master switch: Enabled (disable not applied).":"Saved master switch: Disabled (enable not applied).");
            if(ImGuiMCP::Button("Apply and Save All")) {
                if(candidate) {commitEdge(*candidate,"apply-all");return;}
                setStatus("Invalid or incomplete Edge assignment. Nothing saved or applied.",NoticeSeverity::Error);
            }
            ImGuiMCP::SameLine();
            if(ImGuiMCP::Button("Discard All Edits")) {g_edgeDraft.reset();g_edgeResetChoice=EdgeResetChoice::None;setStatus("Unsaved Edge edits discarded.");return;}
            ImGuiMCP::Separator();
            if(ImGuiMCP::Button("Restore SAD Defaults")) {
                g_edgeResetChoice=EdgeResetChoice::Defaults;
                setStatus("");
                logLine("EDGE PHASE9 B3 MENU: operation=restore-defaults result=AWAITING_CONFIRMATION");
                return;
            }
            if(ImGuiMCP::Button("Clear All Assignments")) {
                g_edgeResetChoice=EdgeResetChoice::Clear;
                setStatus("");
                logLine("EDGE PHASE9 B3 MENU: operation=clear-all result=AWAITING_CONFIRMATION");
                return;
            }
            ImGuiMCP::TextWrapped("%s","Restore SAD Defaults enables Inventory, Map, Cross and Square. Clear All disables mappings. Each opens a confirmation screen.");
        }
        void renderAbout()
        {
            ImGuiMCP::TextUnformatted("Starfield Advanced DualSense (SAD) v1.0.2");
            ImGuiMCP::TextWrapped(
                "%s",
                "Settings for the current Starfield Advanced DualSense runtime.");
            ImGuiMCP::TextWrapped(
                "%s",
                "The SFSE Menu Framework is an optional runtime dependency. Without it, controller functionality continues and the TOML file remains authoritative.");
        }

        void __stdcall renderSettingsMenu()
        {
            if (!g_settings) return;

            ImGuiMCP::TextUnformatted("Starfield Advanced DualSense");
            ImGuiMCP::TextUnformatted("SAD Settings");
            ImGuiMCP::Separator();

            // A confirmation is a separate screen, not a tab with the global footer.
            // Keep it isolated even on the frame that confirms or cancels the reset.
            if(g_edgeResetChoice!=EdgeResetChoice::None) {
                renderEdge();
                renderStatus();
                return;
            }

            if (ImGuiMCP::BeginTabBar("##SADSettingsTabs")) {
                for (std::size_t i = 0; i < kSettingsMenuTabLabels.size(); ++i) {
                    const auto tab = static_cast<SettingsMenuTab>(i);
                    const std::string label(kSettingsMenuTabLabels[i]);
                    if (ImGuiMCP::BeginTabItem(label.c_str())) {
                        if (tab == SettingsMenuTab::DiagnosticsStatus) {
                            renderDiagnostics();
                        } else if (tab == SettingsMenuTab::DualSenseEdge) {
                            renderEdge();
                        } else if (tab == SettingsMenuTab::About) {
                            renderAbout();
                        } else {
                            renderControlsForTab(tab);
                        }
                        ImGuiMCP::EndTabItem();
                    }
                }
                ImGuiMCP::EndTabBar();
            }

            // The Edge tab may have opened a confirmation during this frame.
            if(g_edgeResetChoice!=EdgeResetChoice::None) return;

            ImGuiMCP::Separator();

            if (ImGuiMCP::Button("Save to TOML")) {
                if(g_settings->save()) setStatus("Saved settings to TOML.");
                else setStatus("Failed to save settings to TOML.",NoticeSeverity::Error);
            }
            ImGuiMCP::SameLine();
            if (ImGuiMCP::Button("Reload from TOML")) {
                if (g_settings->reload()) {
                    applyCurrentSettings();
                    if(g_applyEdge) g_applyEdge(g_settings->current());
                    g_edgeDraft.reset();
                    g_edgeResetChoice=EdgeResetChoice::None;
                    setStatus("Reloaded settings from TOML.");
                } else {
                    setStatus("Failed to reload settings from TOML.",NoticeSeverity::Error);
                }
            }
            ImGuiMCP::SameLine();
            if (ImGuiMCP::Button("Reset to Defaults")) {
                g_settings->resetToDefaults();
                applyCurrentSettings();
                if(g_settings->save()) setStatus("Defaults restored and saved to TOML.");
                else setStatus("Defaults restored in memory, but TOML save failed.",NoticeSeverity::Error);
            }

            if (g_settings->restartRequired()) {
                renderNotice(NoticeSeverity::Warning,
                    "Restart required: one or more restart-only settings have changed.");
            }

            renderStatus();
        }
    }

    void registerSettingsMenu(
        const std::filesystem::path& configPath,
        SettingsMenuLog log,
        SettingsMenuApply apply,
        SettingsMenuApply applyEdge) noexcept
    {
        if (g_registered) {
            return;
        }

        g_log = log;
        g_apply = apply;
        g_applyEdge = applyEdge;

        try {
            if (!SFSEMenuFramework::IsInstalled()) {
                logLine("SAD settings menu: INACTIVE reason=SFSE-Menu-Framework-not-installed optional=yes");
                return;
            }

            auto service = std::make_unique<SettingsService>(configPath);
            if (!service->load()) {
                logLine("SAD settings menu: config load failed; using defaults until first successful save");
            }

            g_settings = std::move(service);

            SFSEMenuFramework::SetSection("Starfield Advanced DualSense");
            SFSEMenuFramework::AddSectionItem("Settings", &renderSettingsMenu);
            g_registered = true;

            const auto api = SFSEMenuFramework::GetMenuFrameworkAPIVersion();
            logLine(
                std::string("SAD settings menu: ACTIVE section=Starfield Advanced DualSense item=Settings api=") +
                std::to_string(api) +
                " persistence=TOML autosave=yes");
        } catch (...) {
            g_settings.reset();
            g_apply = nullptr;
            g_applyEdge = nullptr;
            logLine("SAD settings menu: INACTIVE reason=registration-exception optional=yes");
        }
    }
}
