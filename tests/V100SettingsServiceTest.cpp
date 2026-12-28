#include "StarfieldDualSense/SettingsService.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>

namespace
{
    int failures = 0;

    void expect(bool condition, std::string_view name)
    {
        if (condition) {
            std::cout << "PASS " << name << '\n';
        } else {
            std::cerr << "FAIL " << name << '\n';
            ++failures;
        }
    }

    bool near(float a, float b)
    {
        return std::fabs(a - b) < 0.0001F;
    }

    std::string readAll(const std::filesystem::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        std::ostringstream output;
        output << input.rdbuf();
        return output.str();
    }

    void writeAll(
        const std::filesystem::path& path,
        std::string_view text)
    {
        std::ofstream output(
            path,
            std::ios::binary | std::ios::trunc);

        output.write(
            text.data(),
            static_cast<std::streamsize>(text.size()));
    }

    std::size_t countText(
        std::string_view haystack,
        std::string_view needle)
    {
        std::size_t count = 0;
        std::size_t pos = 0;

        while (
            (pos = haystack.find(needle, pos)) !=
            std::string_view::npos) {
            ++count;
            pos += needle.size();
        }

        return count;
    }
}

int main()
{
    const auto path =
        std::filesystem::temp_directory_path() /
        ("sad-v100-settings-service-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".toml");

    std::error_code ignored;
    std::filesystem::remove(path, ignored);

    writeAll(
        path,
        "# USER COMMENT A - KEEP THIS\n"
        "OperatingMode = \"Full\"\n"
        "MusicHapticsStrength    =    1.0\n"
        "SpeakerWeapons = true\n"
        "FutureSettingFromAnotherVersion = 123 # KEEP UNKNOWN\n"
        "# USER COMMENT B - KEEP THIS TOO\n");

    sds::SettingsService settings(path);

    expect(
        settings.load(),
        "SettingsService loads TOML");

    expect(
        settings.current().operatingMode ==
            sds::OperatingMode::Full,
        "loaded OperatingMode is Full");

    expect(
        near(
            settings.current().musicHapticsStrength,
            1.0F),
        "loaded music strength is 1.0");

    expect(
        !settings.restartRequired(),
        "fresh load does not require restart");
    expect(settings.current().hapticsAutoMuteKeyboardMouse && settings.current().triggersAutoDisableKeyboardMouse, "missing feedback preferences default enabled");
    expect(settings.setBool("HapticsAutoMuteKeyboardMouse", false) &&
        !settings.current().hapticsAutoMuteKeyboardMouse && settings.current().triggersAutoDisableKeyboardMouse, "haptics opt-out is independent");
    expect(settings.setBool("TriggersAutoDisableKeyboardMouse", false) &&
        !settings.current().triggersAutoDisableKeyboardMouse && !settings.restartRequired(), "trigger opt-out is live");
    expect(settings.current().speakerAutoMuteKeyboardMouse, "missing auto mute key defaults enabled");
    expect(settings.setBool("SpeakerAutoMuteKeyboardMouse", false) &&
        !settings.current().speakerAutoMuteKeyboardMouse && !settings.restartRequired(),
        "auto mute can opt out live without restart");

    expect(
        settings.setFloat(
            "MusicHapticsStrength",
            1.5F),
        "setFloat accepts MusicHapticsStrength");

    expect(
        near(
            settings.current().musicHapticsStrength,
            1.5F),
        "music strength changes in memory");

    expect(
        !settings.restartRequired(),
        "live music change does not require restart");

    expect(settings.setFloat("HapticStrength", 99.0F),
        "setFloat accepts HapticStrength overdrive");
    expect(near(settings.current().hapticStrength, 3.0F),
        "HapticStrength clamps high to 3.0");
    expect(
        settings.setBool(
            "SpeakerWeapons",
            false),
        "setBool accepts SpeakerWeapons");

    expect(
        !settings.current().speakerWeapons,
        "SpeakerWeapons changes in memory");

    expect(
        settings.setFloat(
            "BoostpackHapticsStrength",
            99.0F),
        "setFloat accepts BoostpackHapticsStrength");

    expect(
        near(
            settings.current().boostpackHapticsStrength,
            3.0F),
        "boostpack haptics clamp to 3.0");

    expect(
        settings.setFloat(
            "SpeakerBoostpackVolume",
            -9.0F),
        "setFloat accepts SpeakerBoostpackVolume");

    expect(
        near(
            settings.current().speakerBoostpackVolume,
            0.0F),
        "boostpack speaker volume clamps to 0.0");

    expect(
        settings.setString(
            "SpeakerOutputMode",
            "ControllerOnly"),
        "setString accepts SpeakerOutputMode");

    expect(
        settings.current().speakerOutputMode ==
            sds::SpeakerOutputMode::ControllerOnly,
        "SpeakerOutputMode changes to ControllerOnly");

    expect(
        !settings.restartRequired(),
        "speaker routing remains live");

    expect(
        settings.setString(
            "SpeakerVoiceLanguage",
            "Spanish"),
        "setString accepts Spanish SpeakerVoiceLanguage");

    expect(
        settings.current().speakerVoiceLanguage ==
            sds::SpeakerVoiceLanguage::Spanish,
        "SpeakerVoiceLanguage changes to Spanish");

    expect(
        !settings.restartRequired(),
        "speaker voice language remains live");

    expect(
        settings.setString(
            "OperatingMode",
            "ReconnectFixOnly"),
        "setString accepts ReconnectFixOnly");

    expect(
        settings.current().operatingMode ==
            sds::OperatingMode::ReconnectFixOnly,
        "OperatingMode changes in memory");

    expect(
        settings.current().dualSenseReconnectFix,
        "ReconnectFixOnly enforces reconnect fix");

    expect(
        settings.restartRequired(),
        "OperatingMode change requires restart");

    expect(
        settings.save(),
        "SettingsService saves TOML");

    const auto saved = readAll(path);
    expect(saved.find("HapticsAutoMuteKeyboardMouse = false") != std::string::npos &&
        countText(saved,"HapticsAutoMuteKeyboardMouse =") == 1, "haptics opt-out saved once");
    expect(saved.find("TriggersAutoDisableKeyboardMouse = false") != std::string::npos &&
        countText(saved,"TriggersAutoDisableKeyboardMouse =") == 1, "trigger opt-out saved once");
    expect(saved.find("SpeakerAutoMuteKeyboardMouse = false") != std::string::npos &&
        countText(saved,"SpeakerAutoMuteKeyboardMouse =") == 1, "auto mute preference saved once");

    expect(
        saved.find(
            "# USER COMMENT A - KEEP THIS") !=
            std::string::npos,
        "leading user comment preserved");

    expect(
        saved.find(
            "# USER COMMENT B - KEEP THIS TOO") !=
            std::string::npos,
        "trailing user comment preserved");

    expect(
        saved.find(
            "FutureSettingFromAnotherVersion = 123 "
            "# KEEP UNKNOWN") !=
            std::string::npos,
        "unknown future setting preserved exactly");

    expect(
        saved.find(
            "MusicHapticsStrength    =    1.5") !=
            std::string::npos,
        "existing key spacing preserved while value changes");

    expect(
        saved.find(
            "SpeakerWeapons = false") !=
            std::string::npos,
        "existing bool updated in place");

    expect(
        saved.find(
            "SpeakerVoiceLanguage = \"Spanish\"") !=
            std::string::npos,
        "missing SpeakerVoiceLanguage appended as Spanish");

    expect(
        countText(
            saved,
            "FutureSettingFromAnotherVersion") == 1,
        "unknown future key remains exactly once");

    expect(
        countText(
            saved,
            "OperatingMode =") == 1,
        "OperatingMode remains exactly once");

    expect(
        countText(
            saved,
            "MusicHapticsStrength") == 1,
        "MusicHapticsStrength remains exactly once");

    expect(
        countText(
            saved,
            "DualSenseReconnectFix =") == 1,
        "missing reconnect key appended once");

    expect(
        countText(
            saved,
            "SpeakerBoostpackVolume =") == 1,
        "missing boostpack speaker volume appended once");

    const auto posA =
        saved.find("# USER COMMENT A - KEEP THIS");

    const auto posMusic =
        saved.find("MusicHapticsStrength");

    const auto posUnknown =
        saved.find("FutureSettingFromAnotherVersion");

    const auto posB =
        saved.find("# USER COMMENT B - KEEP THIS TOO");

    expect(
        posA < posMusic &&
        posMusic < posUnknown &&
        posUnknown < posB,
        "existing line ordering remains unchanged");

    sds::SettingsService reloaded(path);

    expect(
        reloaded.load(),
        "second service loads saved TOML");
    expect(!reloaded.current().hapticsAutoMuteKeyboardMouse && !reloaded.current().triggersAutoDisableKeyboardMouse, "both feedback preferences survive reload");
    expect(!reloaded.current().speakerAutoMuteKeyboardMouse, "auto mute preference survives reload");

    expect(
        reloaded.current().operatingMode ==
            sds::OperatingMode::ReconnectFixOnly,
        "saved OperatingMode reloads correctly");

    expect(
        reloaded.current().dualSenseReconnectFix,
        "saved reconnect fix reloads enabled");

    expect(
        near(
            reloaded.current().musicHapticsStrength,
            1.5F),
        "saved music strength reloads correctly");

    expect(
        !reloaded.current().speakerWeapons,
        "saved SpeakerWeapons reloads false");

    expect(
        near(
            reloaded.current().boostpackHapticsStrength,
            3.0F),
        "saved boostpack strength reloads clamped value");

    expect(
        near(
            reloaded.current().speakerBoostpackVolume,
            0.0F),
        "saved boostpack speaker volume reloads clamped value");

    expect(
        reloaded.current().speakerOutputMode ==
            sds::SpeakerOutputMode::ControllerOnly,
        "saved SpeakerOutputMode reloads correctly");

    expect(
        reloaded.current().speakerVoiceLanguage ==
            sds::SpeakerVoiceLanguage::Spanish,
        "saved SpeakerVoiceLanguage reloads Spanish");

    expect(
        !reloaded.setBool(
            "DefinitelyNotASetting",
            true),
        "unknown bool setting is rejected");

    expect(
        !reloaded.setFloat(
            "DefinitelyNotASetting",
            0.5F),
        "unknown float setting is rejected");

    expect(
        !reloaded.setString(
            "DefinitelyNotASetting",
            "Whatever"),
        "unknown string setting is rejected");

    reloaded.resetToDefaults();
    expect(reloaded.current().hapticsAutoMuteKeyboardMouse && reloaded.current().triggersAutoDisableKeyboardMouse, "global defaults restore feedback switching");
    expect(reloaded.current().speakerAutoMuteKeyboardMouse, "global defaults restore automatic mute");

    expect(
        reloaded.current().operatingMode ==
            sds::OperatingMode::Full,
        "reset restores Full operating mode");

    expect(
        reloaded.current().dualSenseReconnectFix,
        "reset restores reconnect fix enabled");

    expect(
        near(
            reloaded.current().musicHapticsStrength,
            1.0F),
        "reset restores music strength 1.0");

    expect(
        reloaded.current().speakerOutputMode ==
            sds::SpeakerOutputMode::Both,
        "reset restores speaker output Both");

    expect(
        reloaded.current().speakerVoiceLanguage ==
            sds::SpeakerVoiceLanguage::Auto,
        "reset restores speaker voice language Auto");

    using Output=sds::VoiceOutputChoice;
    for (bool master : {false,true}) {
        for (bool comms : {false,true}) {
            for (bool controllerOnly : {false,true}) {
                const std::string mode=controllerOnly ? "ControllerOnly" : "Both";
                const auto expected=!comms ? Output::NormalSpeakers :
                    controllerOnly ? Output::ControllerOnly : Output::Both;
                writeAll(path, std::string("ControllerSpeaker = ")+(master?"true":"false")+
                    "\nSpeakerOutputMode = \""+mode+"\" # keep mode\nSpeakerComms = "+
                    (comms?"true":"false")+" # keep voice\nSpeakerMenuSounds = false\n");
                sds::SettingsService legacy(path);
                expect(legacy.load() && legacy.voiceOutput()==expected && legacy.radioOutput()==expected,
                    "both routes inherit legacy voice selection independently of the master");
                legacy.setVoiceOutput(Output::NormalSpeakers);
                expect(legacy.save() && legacy.reload() &&
                    legacy.voiceOutput()==Output::NormalSpeakers && legacy.radioOutput()==expected &&
                    !legacy.current().speakerComms &&
                    legacy.current().controllerSpeaker==master && !legacy.current().speakerMenuSounds &&
                    !legacy.restartRequired(),"Normal Speakers persists independently of other settings");
                const auto text=readAll(path);
                expect(text.find("SpeakerOutputMode = \""+mode+"\" # keep mode")!=text.npos &&
                    text.find("SpeakerComms = false # keep voice")!=text.npos &&
                    countText(text,"SpeakerOutputMode =")==1 && countText(text,"SpeakerComms =")==1 &&
                    countText(text,"RadioOutput =")==1 && text.find("VoiceOutput =")==text.npos,"legacy mode, comments and TOML keys preserved");
            }
        }
    }

    const auto badRadio=sds::loadConfig("RadioOutput = \"bogus\"\nSpeakerComms = false\n");
    expect(sds::resolvedRadioOutput(badRadio)==Output::NormalSpeakers,
        "invalid radio route inherits the fully parsed legacy preference");
    const auto earlyRadio=sds::loadConfig("RadioOutput = \"ControllerOnly\"\nSpeakerComms = false\n");
    expect(sds::resolvedRadioOutput(earlyRadio)==Output::ControllerOnly &&
        !sds::speakerCategoryEnabled(earlyRadio,sds::SpeakerCategory::Comms) &&
        sds::speakerCategoryEnabled(earlyRadio,sds::SpeakerCategory::Radio),
        "explicit radio route takes priority regardless of key order");

    writeAll(path, "\xEF\xBB\xBF" "SpeakerComms = true # preserve\r\n"
        "SpeakerOutputMode = \"ControllerOnly\"\r\n[[CustomWeapons]]\r\n"
        "Name = \"test\"\r\nRadioOutput = \"NormalSpeakers\" # unrelated\r\n");
    sds::SettingsService routes(path);
    expect(routes.load() && routes.radioOutput()==Output::ControllerOnly,
        "a nested key cannot override the root radio preference");
    expect(!routes.setString("RadioOutput","Invalid") && routes.radioOutput()==Output::ControllerOnly,
        "invalid live radio selection leaves active preference intact");
    for (const auto slate : {Output::Both,Output::ControllerOnly,Output::NormalSpeakers}) {
        routes.setVoiceOutput(slate);
        for (const auto radio : {Output::NormalSpeakers,Output::Both,Output::ControllerOnly}) {
            expect(routes.setString("RadioOutput",sds::voiceOutputToken(radio)) &&
                routes.save() && routes.reload() && routes.voiceOutput()==slate &&
                routes.radioOutput()==radio && !routes.restartRequired(),
                "each slate and radio combination persists independently");
            const auto& cfg=routes.current();
            expect(sds::speakerCategoryEnabled(cfg,sds::SpeakerCategory::Comms)==(slate!=Output::NormalSpeakers) &&
                sds::speakerCategoryEnabled(cfg,sds::SpeakerCategory::Radio)==(radio!=Output::NormalSpeakers),
                "independent capture gates respect each destination");
        }
    }
    const auto upgraded=readAll(path);
    expect(upgraded.starts_with("\xEF\xBB\xBF" "SpeakerComms = false # preserve\r\nRadioOutput = \"ControllerOnly\"\r\n") &&
        upgraded.find("RadioOutput = \"NormalSpeakers\" # unrelated\r\n")!=upgraded.npos &&
        countText(upgraded,"RadioOutput =")==2,"upgrade writes one root key and preserves unrelated table keys");
    routes.resetToDefaults();
    routes.setVoiceOutput(Output::NormalSpeakers);
    expect(routes.radioOutput()==Output::Both && routes.voiceOutput()==Output::NormalSpeakers,
        "defaults also keep the choices independent");

    const std::string nested = "[[CustomWeapons]]\r\nName = \"test\"\r\nSpeakerCustomWeaponsVolume = 0.12 # unrelated\r\n";
    writeAll(path, "\xEF\xBB\xBF" "SpeakerWeaponsVolume = 0.46 # keep\r\n"
        "SpeakerComms = false\r\nRadioOutput = \"Both\"\r\nSpeakerShipSystems = false\r\n" + nested);
    sds::SettingsService mix(path);
    expect(mix.load() && near(mix.current().speakerCustomWeaponsVolume, 0.46F) &&
        mix.setFloat("SpeakerWeaponsVolume", 0.72F) && near(mix.current().speakerCustomWeaponsVolume, 0.46F) &&
        mix.save() && mix.reload() && near(mix.current().speakerCustomWeaponsVolume, 0.46F) &&
        near(mix.current().speakerWeaponsVolume, 0.72F), "legacy weapon levels separate and persist after first edit");
    const auto migrated = readAll(path);
    expect(migrated.starts_with("\xEF\xBB\xBF" "SpeakerWeaponsVolume = 0.72 # keep\r\n") &&
        migrated.find(nested) != migrated.npos, "volume migration preserves BOM, comments and unrelated table values");

    unsigned index = 0;
    for (const auto& gain : sds::kSpeakerVolumeSettings) {
        const float value = static_cast<float>(++index) * 0.05F;
        expect(mix.setFloat(gain.key, -1.0F) && near(mix.current().*(gain.field), 0.0F) &&
            mix.setFloat(gain.key, 2.0F) && near(mix.current().*(gain.field), 1.0F) &&
            mix.setFloat(gain.key, value) && !mix.setFloat(gain.key, std::numeric_limits<float>::quiet_NaN()) &&
            !mix.setFloat(gain.key, std::numeric_limits<float>::infinity()) && near(mix.current().*(gain.field), value),
            gain.key);
    }
    expect(index == 12 && !mix.restartRequired() && mix.save() && mix.save() && mix.reload(),
        "all volumes apply live and survive repeated saves");
    const auto savedMix = readAll(path);
    const auto rootMix = savedMix.substr(0, savedMix.find("[[CustomWeapons]]"));
    index = 0;
    for (const auto& gain : sds::kSpeakerVolumeSettings) {
        const float value = static_cast<float>(++index) * 0.05F;
        expect(near(mix.current().*(gain.field), value) &&
            countText(rootMix, std::string(gain.key) + " =") == 1, "one independent root setting per volume");
    }
    expect(!mix.current().speakerShipSystems && mix.voiceOutput() == Output::NormalSpeakers &&
        mix.radioOutput() == Output::Both, "gain changes preserve routing choices and disabled categories");
    mix.resetToDefaults();
    expect(mix.save() && mix.reload(), "save and reload reset volume levels");
    for (const auto& gain : sds::kSpeakerVolumeSettings) {
        expect(near(mix.current().*(gain.field), sds::Config::defaults().*(gain.field)), "reset restores default gain");
    }

    std::filesystem::remove(path, ignored);

    return failures == 0 ? 0 : 1;
}