#include <StarfieldDualSense/WeaponProfiles.h>
#include <array>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <utility>

using namespace sds;
using P = L2TriggerProfile;
void check(bool ok, std::string_view label)
{
    if (!ok) { std::cerr << "FAIL: " << label << '\n'; std::exit(1); }
}
int main()
{
    const std::array<std::pair<std::string_view, P>, 15> expected{{
        {"Eon", P::Light}, {"Urban Eagle", P::Light}, {"Grendel", P::Medium},
        {"Maelstrom", P::Medium}, {"Drum Beat", P::Medium}, {"Hard Target", P::Heavy},
        {"Coachman", P::Medium}, {"Microgun", P::Extreme}, {"Negotiator", P::Medium},
        {"Magshot", P::Light}, {"Orion", P::Medium}, {"Big Bang", P::Medium},
        {"Cutter", P::ContinuousHeavy}, {"Novablast Disruptor", P::Medium}, {"Combat Knife", P::Melee}
    }};
    for (const auto& [name, value] : expected) check(resolveL2TriggerProfile(name) == value, name);
    for (const auto& profile : weaponProfiles()) check(defaultL2TriggerProfile(profile) != P::None, profile.name);
    check(!resolveL2TriggerProfile("ZZZ_NoMatch_123456"), "unidentified weapon is not assumed unarmed");
    check(parseL2TriggerProfile("None") == P::None, "explicit None");
    check(parseL2TriggerProfile("ContinuousHeavy") == P::ContinuousHeavy, "smooth heavy token");
    check(!parseL2TriggerProfile("Invalid"), "invalid token distinct from None");
    constexpr auto toml = R"toml(
[[CustomWeapons]]
EditorID = "SADTestInherited"
ControllerFeedbackProfile = "Microgun"
[[CustomWeapons]]
EditorID = "SADTestOverride"
ControllerFeedbackProfile = "Maelstrom"
L2TriggerProfile = "Light"
[[CustomWeapons]]
EditorID = "SADTestDisabled"
L2TriggerProfile = "None"
[[CustomWeapons]]
EditorID = "SADTestOnly"
L2TriggerProfile = "Extreme"
[[CustomWeapons]]
EditorID = "SADTestInvalid"
ControllerFeedbackProfile = "Eon"
L2TriggerProfile = "NotAProfile"
[[CustomWeapons]]
EditorID = "SADTestSpeakerOnly"
SpeakerAudioProfile = "Eon"
[[CustomWeapons]]
EditorID = "SADTestOverride"
L2TriggerProfile = "Heavy"
)toml";
    const auto loaded = configureCustomWeaponProfiles(true, toml);
    check(loaded.loaded == 3 && loaded.ignored == 0, "legacy counts unchanged");
    check(loaded.l2Loaded == 3 && loaded.l2Ignored == 1, "independent L2 counts");
    check(customWeaponProfileCount() == 3, "legacy count excludes L2-only aliases");
    check(resolveL2TriggerProfile("SADTestInherited|Alias") == P::Extreme, "inherit existing profile");
    check(resolveL2TriggerProfile("SADTestOverride|Alias") == P::Heavy, "last valid explicit L2 wins");
    const auto* right = findWeaponProfile("SADTestOverride|Alias");
    check(right && right->name == "Maelstrom", "R2 mapping preserved");
    check(resolveL2TriggerProfile("SADTestDisabled|Alias") == P::None, "explicit disable");
    check(resolveL2TriggerProfile("SADTestOnly|Alias") == P::Extreme, "L2-only mapping");
    check(!isCustomWeaponProfileMatch("SADTestOnly|Alias"), "L2-only does not alter R2 alias");
    check(resolveL2TriggerProfile("SADTestOnly|Alias", false) == P::None, "custom adaptive switch");
    check(resolveL2TriggerProfile("SADTestInherited|Alias", false) == P::None, "inherited custom switch");
    check(resolveL2TriggerProfile("Eon", false) == P::Light, "built-in unaffected by custom switch");
    check(resolveL2TriggerProfile("SADTestInvalid|Alias") == P::Light, "invalid L2 inherits valid R2 profile");
    check(!resolveL2TriggerProfile("SADTestSpeakerOnly|Alias"), "speaker-only unaffected");
    (void)configureCustomWeaponProfiles(false, toml);
    check(!findCustomL2TriggerProfile("SADTestOnly|Alias"), "registry disabled");
    (void)configureCustomWeaponProfiles(true, {});
    check(!findCustomL2TriggerProfile("SADTestOnly|Alias"), "registry reset clears override");
    std::cout << "PASS: 15 measured mappings, all built-ins, custom L2 isolation and fallback\n";
}
