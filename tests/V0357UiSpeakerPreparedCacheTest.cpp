#include <StarfieldDualSense/UiAudioCandidateCatalog.h>
#include <StarfieldDualSense/UiSpeakerPreparedCache.h>

#include <array>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <utility>

namespace {
void require(bool condition, std::string_view message)
{
    if (!condition) {
        std::cerr << "FAIL " << message << '\n';
        std::exit(1);
    }
    std::cout << "PASS " << message << '\n';
}

sds::PreparedSpeakerPcm tiny(float marker)
{
    sds::PreparedSpeakerPcm pcm{};
    pcm.frames = { { marker, marker }, { marker * 0.5F, marker * 0.5F } };
    pcm.gain = 1.0F;
    return pcm;
}
}

int main()
{
    constexpr std::array<std::pair<std::uint32_t, std::string_view>, 12> uiExpected{{
        { 0x05234A32u, "UIMenuGeneralFocus" },
        { 0x5C8034FCu, "UIMenuGeneralOK" },
        { 0x7956E9B0u, "UIMenuGeneralCancel" },
        { 0x297426A6u, "UIMenuDashboardOpen" },
        { 0x42BF2272u, "UIMenuDashboardClose" },
        { 0x12D8B183u, "UIMenuMonocleOpen" },
        { 0x1F770B61u, "UIMenuMonocleClose" },
        { 0xF488F841u, "UIMenuSkillsSkillFocus" },
        { 0x7470A961u, "UIMenuStarmapRolloverFade" },
        { 0xC7F9CACCu, "UIMenuSurfaceMapRollover" },
        { 0x0976086Cu, "UIMenuMissionsMenuSelectionChange" },
        { 0xB32B4C8Eu, "UIMenuMissionsMenuSubtasksToggle" },
    }};

    const auto catalog = sds::uiSpeakerCueDefinitions();
    require(catalog.size() == 43u, "production speaker catalog contains 43 proven cues");
    for (std::size_t i = 0; i < uiExpected.size(); ++i) {
        require(catalog[i].eventId == uiExpected[i].first, "UI cue preserves approved event order");
        require(catalog[i].expectedEventName == uiExpected[i].second, "UI cue preserves exact Wwise event name");
        require(catalog[i].requiredGameObjectId == 0x3u, "UI cue still requires game object 0x3");
        const auto id = uiExpected[i].first;
        const auto expectedCategory = (id == 0x12D8B183u || id == 0x1F770B61u)
            ? sds::SpeakerCategory::ScannerUI : sds::SpeakerCategory::Menu;
        require(catalog[i].category == expectedCategory, "scanner and menu sounds have independent categories");
    }

    std::size_t menu = 0u;
    std::size_t scanner = 0u;
    std::size_t digipick = 0u;
    std::size_t crafting = 0u;
    std::size_t comms = 0u;
    for (const auto& def : catalog) {
        if (def.category == sds::SpeakerCategory::Menu ||
            def.category == sds::SpeakerCategory::ScannerUI ||
            def.eventId == 0x16C4E58Fu) {
            require(def.requiredGameObjectId == 0x3u,
                "cue with runtime-proven game object keeps required object 0x3");
        } else {
            require(def.requiredGameObjectId == 0u,
                "cue without proven fixed game object remains unrestricted");
        }
        switch (def.category) {
        case sds::SpeakerCategory::Menu:
            ++menu;
            break;
        case sds::SpeakerCategory::ScannerUI:
            ++scanner;
            break;
        case sds::SpeakerCategory::Digipick:
            ++digipick;
            break;
        case sds::SpeakerCategory::Crafting:
            ++crafting;
            break;
        case sds::SpeakerCategory::Radio:
            ++comms;
            break;
        default:
            require(false, "production speaker catalog contains only approved controller-speaker categories");
        }
    }
    require(menu == 10u && scanner == 2u && digipick == 11u && crafting == 19u && comms == 1u,
        "catalog category counts match runtime-proven scope");
    require(sds::findUiSpeakerCueDefinition(0xFFE19CA3u)->category == sds::SpeakerCategory::Digipick,
        "Digipick Select Shape is promoted as Digipick");
    require(sds::findUiSpeakerCueDefinition(0x653DEE01u)->category == sds::SpeakerCategory::Crafting,
        "Cooking menu open is promoted as Crafting");

    const auto* commsStatic =
        sds::findUiSpeakerCueDefinition(0x27A3CE98u);
    require(
        commsStatic &&
            commsStatic->expectedEventName == "VOC_SFX_ShipComms_Static" &&
            commsStatic->requiredGameObjectId == 0u &&
            commsStatic->category == sds::SpeakerCategory::Radio,
        "ship comms static is promoted as exact Comms event without fixed runtime game object");

    require(!sds::isPromotedUiSpeakerEvent(0x06D80D5Eu), "UIItemFocus remains unpromoted");

    sds::UiSpeakerPreparedCache cache;
    sds::PreparedUiSpeakerCue focus{
        .eventId = 0x05234A32u,
        .eventName = "UIMenuGeneralFocus",
        .mediaId = 716947300u,
        .pcm = tiny(0.2F),
    };
    require(cache.publish(focus), "legacy single-media UI cue still publishes");
    require(cache.find(0x05234A32u) != nullptr, "published UI cue is atomically readable");

    sds::PreparedUiSpeakerCue rotate{
        .eventId = 0x0A9F7EB0u,
        .eventName = "UI_Menu_Minigame_Security_Rotate",
        .variants = {
            { .mediaId = 125296063u, .pcm = tiny(0.3F) },
            { .mediaId = 219014608u, .pcm = tiny(0.4F) },
        },
    };
    require(cache.publish(rotate), "real multi-WEM Digipick cue publishes");
    const auto preparedRotate = cache.find(0x0A9F7EB0u);
    require(preparedRotate && preparedRotate->variants.size() == 2u,
        "multi-WEM Digipick variants are retained atomically");

    sds::PreparedUiSpeakerCue commsStaticCue{
        .eventId = 0x27A3CE98u,
        .eventName = "VOC_SFX_ShipComms_Static",
        .variants = {
            { .mediaId = 425592252u, .pcm = tiny(0.5F) },
            { .mediaId = 448251717u, .pcm = tiny(0.6F) },
            { .mediaId = 508024415u, .pcm = tiny(0.7F) },
        },
    };
    require(cache.publish(commsStaticCue), "real three-WEM ship comms static cue publishes");
    const auto preparedCommsStatic = cache.find(0x27A3CE98u);
    require(preparedCommsStatic && preparedCommsStatic->variants.size() == 3u,
        "three ship comms static variants are retained atomically");

    require(cache.stats().readyCues == 3u && cache.stats().catalogCues == 43u,
        "speaker cache readiness counts current 43-cue catalog");

    focus.eventName = "WrongName";
    require(!cache.publish(focus), "event-name mismatch is rejected");
    focus.eventName = "UIMenuGeneralFocus";
    focus.mediaId = 0u;
    require(!cache.publish(focus), "legacy zero media id is rejected");

    rotate.variants.front().mediaId = 0u;
    require(!cache.publish(rotate), "variant zero media id is rejected");
}
