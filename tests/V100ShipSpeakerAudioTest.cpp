#include <StarfieldDualSense/ShipSpeakerAudio.h>

#include <iostream>
#include <limits>

int main()
{
    using namespace sds;
    using namespace sds::ship_speaker;
    unsigned failed = 0;
    const auto check = [&](bool test, const char* name) {
        if (!test) { ++failed; std::cerr << "FAIL " << name << '\n'; }
    };
    WwiseSoundBanksInfoIndex index;
    index.mediaById[1] = {1, "WPN_Ship_Laser_C_Test_Fire_PC_Semi_3rd_01.wav", ""};
    index.mediaById[2] = {2, "WPN_Ship_Laser_C_Test_Fire_NPC_Semi_1st_02.wav", ""};
    index.mediaById[3] = {3, "3.wem", R"(SFX\WPN\Ship\WPN_SHIP_LASER_FIRE_PC_1st_03.wem)"};
    index.mediaById[4] = {4, "SFX_Cockpit_Boost_On.wav", ""};
    index.eventsById[0x7F83A79Bu].push_back({0x7F83A79Bu, "Play_Laser", "Starfield_WPN", {1, 2, 3}});
    index.eventsById[11].push_back({11, "Start", "SFX", {4}});
    index.eventsById[12].push_back({12, "UI_Ship_Lock_Alert", "UI", {}});
    index.eventsById[13].push_back({13, "UI_DataMenu_Open", "UI", {}});
    index.eventsById[14].push_back({14, "Alert", "SFX", {99}});

    ShipSpeakerBank bank;
    discover(index, bank);
    check(bank.shots.empty(), "metadata alone cannot authorize a clip");
    check(shipName("Play_Boost_On") && shipName("Play_Low_Shield_Warning") &&
          shipName("UI_Lock_Alarm") && shipName("Landing_Touchdown"),
          "log possible additional effects independently of playback");
    check(bank.candidates.contains(0x7F83A79Bu) && bank.candidates.at(0x7F83A79Bu).find("Laser") != std::string::npos,
        "retain native event label");
    check(bank.candidates.contains(11) && bank.candidates.at(11).find("Cockpit_Boost") != std::string::npos,
        "recognize a cockpit sample under an anonymous event");
    check(bank.candidates.contains(12), "discover system event without streamed files");
    check(!bank.candidates.contains(13) && !bank.candidates.contains(14), "skip unrelated and missing samples");
    check(label("ab\rc\nd\"").find_first_of("\r\n\"") == std::string::npos, "single-line diagnostic");
    const auto third = shotRank(index.mediaById.at(1), "laser");
    check(third > 0 && shotRank(index.mediaById.at(3), "laser") > third, "prefer player cockpit sample");
    check(shotRank(index.mediaById.at(2), "laser") == 0, "reject NPC shots");
    check(shotRank(index.mediaById.at(1), "ballistic") == 0, "require exact family");
    for (const auto* name : {"WPN_Ship_Laser_Fire_PC_Tail_01", "WPN_Ship_Laser_Fire_PC_Lp_01",
                             "WPN_Hand_Laser_Fire_PC_01", "WPN_Ship_Laser_Reload_PC_01",
                             "WPN_Ship_Laser_Fire_PC_Ballistic_01", "WPN_Ship_Laser_Fire_PC_Impact_01"}) {
        check(shotRank({5, name, ""}, "laser") == 0, name);
    }
    check(shotRank({5, "WPN_Ship_EM_Fire_PC_01", ""}, "em") > 0, "full EM token");
    check(shotRank({5, "WPN_Ship_EM_Fire_PC_01", "WPN_Ship_EM_Fire_NPC_01"}, "em") == 0, "reject conflicting source");
    // Synthetic shot names based on the linked Horizon PCSemi event. The
    // first six metadata entries in the RC10 log were all shake/tail layers.
    constexpr auto horizon = 0x38DBBDF3u;
    constexpr auto horizonName = "WPNShip_Horizon_Cannon_A_Fire_PCSemi";
    const auto cannon = [&](const WwiseMediaMetadata& m) {
        return shotRank(m, "ballistic", horizon, horizonName);
    };
    const WwiseMediaMetadata direct{6, R"(WPN\Ship\Projectile\Cannon\A\Horizon\WPN_Ship_Cannon_A_Horizon_Fire_PC_Semi_01.wav)", ""};
    const int preferred = cannon(direct);
    check(preferred > 0, "linked player cannon layer with no literal ballistic token");
    check(cannon({7, "7.wem", R"(SFX\WPN\Ship\WPNShip_Horizon_Cannon_A_Fire_PCSemi_02.wem)"}) > 0,
          "joined WPNShip and PCSemi tokens on original path");
    check(cannon({8, "WPN_Ship_Horizon_Cannon_A_FirePCSemi_03.wav", ""}) > 0, "joined fire marker");
    const WwiseMediaMetadata variant{9, R"(WPN\Ship\Projectile\Cannon\Horizon\WPN_Ship_Horizon_Cannon_A_03.wav)", ""};
    check(cannon(variant) > 0 && cannon(variant) < preferred, "numbered Horizon A variant after explicit player fire");
    check(shotRank(variant, "ballistic", horizon, "") == 0, "untagged requires named player event");
    check(shotRank(direct, "ballistic") == 0 &&
          shotRank(direct, "ballistic", 0x490502BDu, horizonName) == 0 &&
          shotRank(direct, "laser", 0x7F83A79Bu, "") == 0, "no aliases for unrelated events or catalog examples");
    check(cannon(index.mediaById.at(1)) == 0, "never substitute a laser");
    for (const auto* name : {
            R"(VEH\Player_Spaceship\Shake\NovaGalactic\WeaponsFire\WPN_Ship_CockpitShake_Cannon_A_NovaGalactic_01.wav)",
            R"(WPN\Tail\Ship\Ext\Space\WPN_Tail_Ship_Ext_Space_CannonBallisticA_01.wav)",
            "WPN_Ship_Horizon_Cannon_A_Fire_NPCSemi_01.wav", "WPN_Ship_Horizon_Cannon_A_Fire_PC_Loop_01.wav",
            "WPN_Ship_Horizon_Cannon_A_Fire_PC_Tail_01.wav", "WPN_Ship_Horizon_Cannon_A_Fire_PC_Shake_01.wav",
            "WPN_Ship_Horizon_Cannon_A_Fire_PC_LFE_01.wav", "WPN_Ship_Cannon_Laser_Fire_PCSemi_01.wav",
            "WPN_Ship_Cannon_A_Fire_01.wav", "WPN_Ship_Horizon_Cannon_A_01.wav",
            R"(WPN\Ship\Cannon\WPN_Ship_Horizon_Cannon_A_01_Tail.wav)",
            R"(WPN\Ship\Projectile\Horizon\WPN_Ship_Horizon_Particle_A_03.wav)"}) {
        check(!cannon({10, name, ""}), name);
    }
    check(!cannon({11, direct.shortName, "WPN_Ship_Cannon_Fire_NPCSemi_01.wem"}), "conflicting NPC metadata");
    PreparedSpeakerPcm pcm;
    check(!finishShot(pcm), "empty clip");
    pcm.frames.resize(500u);
    check(!finishShot(pcm), "silent clip");
    pcm.frames.front().left = std::numeric_limits<float>::quiet_NaN();
    check(!finishShot(pcm), "invalid sample");
    pcm.frames.assign(maxShotFrames + 77u, {0.5F, -0.5F});
    check(finishShot(pcm) && pcm.frames.size() == maxShotFrames && pcm.frames.back().left == 0.0F &&
          pcm.frames.back().right == 0.0F, "bound and taper both channels");
    check(pcm.category == SpeakerCategory::ShipSystems && pcm.gain == shotGain && !pcm.exclusiveVoice,
        "independent effects category");
    std::cout << "Ship speaker metadata and PCM validation failures=" << failed << '\n';
    return failed ? 1 : 0;
}
