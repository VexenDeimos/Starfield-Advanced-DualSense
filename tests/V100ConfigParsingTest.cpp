#include "StarfieldDualSense/Config.h"

#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace
{
    int failures = 0;

    bool near(float a, float b)
    {
        return std::fabs(a - b) < 0.0001F;
    }

    void expect(bool condition, std::string_view name)
    {
        if (condition) {
            std::cout << "PASS " << name << '\n';
        } else {
            std::cerr << "FAIL " << name << '\n';
            ++failures;
        }
    }
}

int main(int argc, char** argv)
{
    const auto defaults = sds::loadConfig("");
    const sds::GyroSettings gyroDefaults{};
    expect(!gyroDefaults.enabled && gyroDefaults.shipGyro && gyroDefaults.landVehicleGyro,
        "gyro starts off with ship and land vehicle profiles selected");
    expect(defaults.gyro == gyroDefaults && sds::Config::defaults().gyro == gyroDefaults,
        "empty config and missing file use the same gyro defaults");
    if (argc > 1) {
        // The release build passes the actual TOML being staged with the DLL.
        std::ifstream input(argv[1], std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(input)), {});
        expect(input.is_open() && !input.bad() && !text.empty() &&
            sds::loadConfig(text).gyro == gyroDefaults,
            "shipped TOML matches every built-in gyro setting");
    }
    const auto customGyro = sds::loadConfig(
        "GyroEnabled = true\nGyroShipEnabled = false\nGyroLandVehicleEnabled = false\n");
    expect(customGyro.gyro.enabled && !customGyro.gyro.shipGyro && !customGyro.gyro.landVehicleGyro,
        "explicit gyro preferences override the new defaults");
    expect(near(defaults.speakerVolume, 0.8F) && near(defaults.speakerLandVehicleVolume, 0.7F) &&
           near(defaults.speakerBoostpackVolume, 1.0F) && near(defaults.speakerWeaponsVolume, 1.0F) &&
           near(defaults.speakerSlateVolume, 1.0F) && near(defaults.speakerRadioVolume, 1.0F) &&
           near(defaults.speakerScannerUIVolume, 1.0F) && near(defaults.speakerShipSystemsVolume, 1.0F) &&
           near(defaults.speakerMenuSoundsVolume, 1.0F) && near(defaults.speakerCustomWeaponsVolume, 1.0F) &&
           near(defaults.speakerDigipickVolume, 1.0F) && near(defaults.speakerCraftingVolume, 1.0F),
        "all 12 speaker gains preserve the previous mix by default");
    const auto oldMix = sds::loadConfig("SpeakerWeaponsVolume = 0.31\n");
    expect(near(oldMix.speakerCustomWeaponsVolume, 0.31F), "old weapon volume applies once to custom weapons");
    const auto mixed = sds::loadConfig(
        "SpeakerCustomWeaponsVolume = 0.25\nSpeakerWeaponsVolume = 0.62\n"
        "SpeakerSlateVolume = 0.09\nSpeakerRadioVolume = 0.17\nSpeakerShipSystemsVolume = 0.38\n"
        "SpeakerMenuSoundsVolume = 0.54\nSpeakerScannerUIVolume = 0.43\n"
        "SpeakerCraftingVolume = 0.86\nSpeakerDigipickVolume = 0.77\n"
        "[[CustomWeapons]]\nSpeakerRadioVolume = 0.99\nSpeakerCustomWeaponsVolume = 0.12\n");
    expect(near(mixed.speakerCustomWeaponsVolume, 0.25F) && near(mixed.speakerWeaponsVolume, 0.62F) &&
        near(mixed.speakerSlateVolume, 0.09F) && near(mixed.speakerRadioVolume, 0.17F) &&
        near(mixed.speakerShipSystemsVolume, 0.38F) && near(mixed.speakerMenuSoundsVolume, 0.54F) &&
        near(mixed.speakerScannerUIVolume, 0.43F) && near(mixed.speakerCraftingVolume, 0.86F) &&
        near(mixed.speakerDigipickVolume, 0.77F), "speaker gains use separate root keys in any order");
    const auto bounded = sds::loadConfig(
        "SpeakerWeaponsVolume = 0.64\nSpeakerCustomWeaponsVolume = nan\n"
        "SpeakerSlateVolume = -9\nSpeakerRadioVolume = 15\nSpeakerShipSystemsVolume = -inf\n"
        "SpeakerMenuSoundsVolume = nope\nSpeakerDigipickVolume = 0\nSpeakerCraftingVolume = 1e100\n");
    expect(near(bounded.speakerSlateVolume, 0.0F) && near(bounded.speakerRadioVolume, 1.0F) &&
        near(bounded.speakerCustomWeaponsVolume, 0.64F) && near(bounded.speakerShipSystemsVolume, 1.0F) &&
        near(bounded.speakerMenuSoundsVolume, 1.0F) && near(bounded.speakerDigipickVolume, 0.0F) &&
        near(bounded.speakerCraftingVolume, 1.0F), "clamp valid gains, reject nonfinite and malformed values");

    expect(defaults.hapticsAutoMuteKeyboardMouse && defaults.triggersAutoDisableKeyboardMouse,
        "feedback automatic switching defaults enabled for legacy TOML");
    const auto feedbackOptOut = sds::loadConfig("HapticsAutoMuteKeyboardMouse = false\nTriggersAutoDisableKeyboardMouse = false");
    expect(!feedbackOptOut.hapticsAutoMuteKeyboardMouse && !feedbackOptOut.triggersAutoDisableKeyboardMouse && feedbackOptOut.speakerAutoMuteKeyboardMouse,
        "feedback opt-out parses independently of speaker");
    expect(defaults.speakerAutoMuteKeyboardMouse, "SpeakerAutoMuteKeyboardMouse defaults true for legacy TOML");
    expect(!sds::loadConfig("SpeakerAutoMuteKeyboardMouse = false").speakerAutoMuteKeyboardMouse,
        "SpeakerAutoMuteKeyboardMouse parses false");
    expect(sds::loadConfig("SpeakerAutoMuteKeyboardMouse = true").speakerAutoMuteKeyboardMouse,
        "SpeakerAutoMuteKeyboardMouse parses true");

    expect(
        defaults.operatingMode == sds::OperatingMode::Full,
        "OperatingMode defaults Full");

    expect(
        defaults.dualSenseReconnectFix,
        "DualSenseReconnectFix defaults true");

    expect(
        defaults.boostpackHaptics,
        "BoostpackHaptics defaults true");

    expect(
        near(defaults.boostpackHapticsStrength, 1.0F),
        "BoostpackHapticsStrength defaults 1.0");

    expect(
        defaults.speakerBoostpack,
        "SpeakerBoostpack defaults true");

    expect(
        near(defaults.speakerBoostpackVolume, 1.0F),
        "SpeakerBoostpackVolume defaults 1.0");

    expect(
        defaults.speakerVoiceLanguage ==
            sds::SpeakerVoiceLanguage::Auto,
        "SpeakerVoiceLanguage defaults Auto");

    const auto spanishVoice =
        sds::loadConfig("SpeakerVoiceLanguage = \"Spanish\"");

    expect(
        spanishVoice.speakerVoiceLanguage ==
            sds::SpeakerVoiceLanguage::Spanish,
        "SpeakerVoiceLanguage parses Spanish");

    const auto autoVoice =
        sds::loadConfig("SpeakerVoiceLanguage = \"Auto\"");

    expect(
        autoVoice.speakerVoiceLanguage ==
            sds::SpeakerVoiceLanguage::Auto,
        "SpeakerVoiceLanguage parses Auto");

    const auto invalidVoice =
        sds::loadConfig("SpeakerVoiceLanguage = \"Klingon\"");

    expect(
        invalidVoice.speakerVoiceLanguage ==
            sds::SpeakerVoiceLanguage::Auto,
        "invalid SpeakerVoiceLanguage preserves Auto default");

    expect(
        near(defaults.bluetoothHapticStrength, 1.0F),
        "BluetoothHapticStrength defaults 1.0");

    const auto hapticNormal =
        sds::loadConfig("HapticStrength = 1.0");
    expect(near(hapticNormal.hapticStrength, 1.0F),
        "HapticStrength 1.0 preserves normal tuning");

    const auto hapticOverdrive =
        sds::loadConfig("HapticStrength = 2.0");
    expect(near(hapticOverdrive.hapticStrength, 2.0F),
        "HapticStrength preserves first overdrive level 2.0");    const auto hapticExtreme =
        sds::loadConfig("HapticStrength = 3.0");

    expect(
        near(hapticExtreme.hapticStrength, 3.0F),
        "HapticStrength parses extreme maximum 3.0");



    const auto hapticTooHigh =
        sds::loadConfig("HapticStrength = 99.0");
    expect(near(hapticTooHigh.hapticStrength, 3.0F),
        "HapticStrength clamps high to 3.0");
    const auto bluetoothHalf =
        sds::loadConfig("BluetoothHapticStrength = 0.5");

    expect(
        near(bluetoothHalf.bluetoothHapticStrength, 0.5F),
        "BluetoothHapticStrength parses 0.5");

    const auto bluetoothHigh =
        sds::loadConfig("BluetoothHapticStrength = 99.0");

    expect(
        near(bluetoothHigh.bluetoothHapticStrength, 1.0F),
        "BluetoothHapticStrength clamps high");

    const auto bluetoothLow =
        sds::loadConfig("BluetoothHapticStrength = -4.0");

    expect(
        near(bluetoothLow.bluetoothHapticStrength, 0.0F),
        "BluetoothHapticStrength clamps low");

    const auto weaponGroup =
        sds::loadConfig(
            "WeaponHaptics = true\n"
            "WeaponHapticsBallisticHandguns = false\n"
            "WeaponHapticsBallisticHandgunsStrength = 9.0\n");

    expect(
        weaponGroup.weaponHaptics &&
            !weaponGroup.weaponHapticsBallisticHandguns,
        "weapon haptics master/group booleans parse");

    expect(
        near(
            weaponGroup.weaponHapticsBallisticHandgunsStrength,
            3.0F),
        "weapon group strength clamps high to 3.0");

    const auto reconnectOnly =
        sds::loadConfig("OperatingMode = \"ReconnectFixOnly\"");

    expect(
        reconnectOnly.operatingMode ==
            sds::OperatingMode::ReconnectFixOnly,
        "OperatingMode parses ReconnectFixOnly");

    const auto fullMode =
        sds::loadConfig("OperatingMode = \"Full\"");

    expect(
        fullMode.operatingMode == sds::OperatingMode::Full,
        "OperatingMode parses Full");

    const auto invalidMode =
        sds::loadConfig("OperatingMode = \"SomethingElse\"");

    expect(
        invalidMode.operatingMode == sds::OperatingMode::Full,
        "invalid OperatingMode preserves Full default");

    const auto reconnectOff =
        sds::loadConfig("DualSenseReconnectFix = false");

    expect(
        !reconnectOff.dualSenseReconnectFix,
        "DualSenseReconnectFix parses false");

    const auto boostOff =
        sds::loadConfig("BoostpackHaptics = false");

    expect(
        !boostOff.boostpackHaptics,
        "BoostpackHaptics parses false");

    const auto boostHalf =
        sds::loadConfig("BoostpackHapticsStrength = 0.5");

    expect(
        near(boostHalf.boostpackHapticsStrength, 0.5F),
        "BoostpackHapticsStrength parses 0.5");

    const auto boostDouble =
        sds::loadConfig("BoostpackHapticsStrength = 2.0");

    expect(
        near(boostDouble.boostpackHapticsStrength, 2.0F),
        "BoostpackHapticsStrength parses 2.0");

    const auto boostHigh =
        sds::loadConfig("BoostpackHapticsStrength = 99.0");

    expect(
        near(boostHigh.boostpackHapticsStrength, 3.0F),
        "BoostpackHapticsStrength clamps high to 3.0");

    const auto boostLow =
        sds::loadConfig("BoostpackHapticsStrength = -4.0");

    expect(
        near(boostLow.boostpackHapticsStrength, 0.0F),
        "BoostpackHapticsStrength clamps low to 0.0");

    const auto boostInvalid =
        sds::loadConfig("BoostpackHapticsStrength = nope");

    expect(
        near(boostInvalid.boostpackHapticsStrength, 1.0F),
        "invalid BoostpackHapticsStrength preserves default");

    const auto speakerBoostOff =
        sds::loadConfig("SpeakerBoostpack = false");

    expect(
        !speakerBoostOff.speakerBoostpack,
        "SpeakerBoostpack parses false");

    const auto speakerQuarter =
        sds::loadConfig("SpeakerBoostpackVolume = 0.25");

    expect(
        near(speakerQuarter.speakerBoostpackVolume, 0.25F),
        "SpeakerBoostpackVolume parses 0.25");

    const auto speakerHigh =
        sds::loadConfig("SpeakerBoostpackVolume = 8.0");

    expect(
        near(speakerHigh.speakerBoostpackVolume, 1.0F),
        "SpeakerBoostpackVolume clamps high to 1.0");

    const auto speakerLow =
        sds::loadConfig("SpeakerBoostpackVolume = -2.0");

    expect(
        near(speakerLow.speakerBoostpackVolume, 0.0F),
        "SpeakerBoostpackVolume clamps low to 0.0");

    const auto speakerInvalid =
        sds::loadConfig("SpeakerBoostpackVolume = nope");

    expect(
        near(speakerInvalid.speakerBoostpackVolume, 1.0F),
        "invalid SpeakerBoostpackVolume preserves default");

    return failures == 0 ? 0 : 1;
}