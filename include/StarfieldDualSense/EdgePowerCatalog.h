#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <string_view>

namespace sds {
    // Persistent internal IDs, not input codes or game FormIDs.
    // Preserve the three previously published development mapping IDs.
    enum class EdgeNativeAction : std::uint32_t {
        Inventory=1, Map=2, Aim=3, Fire=4, Missions, Skills, Powers,
        DataMenu, TogglePOV, PhotoMode, UsePower,
        GyroToggle=201, GyroHold=202,
        PowerPersonalAtmosphere=101,
        PowerAntiGravityField=102,
        PowerVoidForm=103,
        PowerAlienReanimation=104,
        PowerCreateVacuum=105,
        PowerCreatorsPeace=106,
        PowerEarthbound=107,
        PowerElementalPull=108,
        PowerEternalHarvest=109,
        PowerGravityDash=110,
        PowerGravityWave=111,
        PowerGravityWell=112,
        PowerInnerDemon=113,
        PowerLifeForced=114,
        PowerMoonForm=115,
        PowerParallelSelf=116,
        PowerParticleBeam=117,
        PowerPhasedTime=118,
        PowerPrecognition=119,
        PowerReactiveShield=120,
        PowerSenseStarStuff=121,
        PowerSolarFlare=122,
        PowerSunlessSpace=123,
        PowerSupernova=124,
    };
    struct EdgePowerCatalogEntry {
        EdgeNativeAction action;
        const char* token;
        std::uint32_t spellForm;
        std::uint32_t rankPerk;
    };
    // All 24 SPEL records tagged Artifact_Power (0x001EC4E4) in
    // the user's B13 Starfield.esm scan. Each has one distinct rank
    // PERK with entry indices 0..9. Do not substitute other spell
    // forms or set perk ranks: the native player cast applies them.
    // Alphabetical display order, independent of stable action IDs.
    inline constexpr std::array<EdgePowerCatalogEntry,24> kEdgePowerCatalog{{
        {EdgeNativeAction::PowerAlienReanimation, "AlienReanimation", 0x002C538Fu, 0x0025E19Du},
        {EdgeNativeAction::PowerAntiGravityField, "AntiGravityField", 0x002BACBAu, 0x0025E19Cu},
        {EdgeNativeAction::PowerCreateVacuum, "CreateVacuum", 0x002C5390u, 0x0025E19Bu},
        {EdgeNativeAction::PowerCreatorsPeace, "CreatorsPeace", 0x002C538Du, 0x0025E19Au},
        {EdgeNativeAction::PowerEarthbound, "Earthbound", 0x002BACB5u, 0x0025E199u},
        {EdgeNativeAction::PowerElementalPull, "ElementalPull", 0x002C5391u, 0x0025E198u},
        {EdgeNativeAction::PowerEternalHarvest, "EternalHarvest", 0x002BACB4u, 0x0025E197u},
        {EdgeNativeAction::PowerGravityDash, "GravityDash", 0x002C538Cu, 0x0025E196u},
        {EdgeNativeAction::PowerGravityWave, "GravityWave", 0x002C5A62u, 0x0025E195u},
        {EdgeNativeAction::PowerGravityWell, "GravityWell", 0x002BACB7u, 0x0025E193u},
        {EdgeNativeAction::PowerInnerDemon, "InnerDemon", 0x002C5399u, 0x0025E192u},
        {EdgeNativeAction::PowerLifeForced, "LifeForced", 0x002C538Bu, 0x0025E191u},
        {EdgeNativeAction::PowerMoonForm, "MoonForm", 0x002C5A4Eu, 0x0025E190u},
        {EdgeNativeAction::PowerParallelSelf, "ParallelSelf", 0x002C5A67u, 0x0025E18Eu},
        {EdgeNativeAction::PowerParticleBeam, "ParticleBeam", 0x002C5A66u, 0x0025E18Du},
        {EdgeNativeAction::PowerPersonalAtmosphere, "PersonalAtmosphere", 0x002C5389u, 0x0025E18Cu},
        {EdgeNativeAction::PowerPhasedTime, "PhasedTime", 0x002C5A63u, 0x0025E18Bu},
        {EdgeNativeAction::PowerPrecognition, "Precognition", 0x002C538Au, 0x0025E18Fu},
        {EdgeNativeAction::PowerReactiveShield, "ReactiveShield", 0x002BACB6u, 0x0025E19Eu},
        {EdgeNativeAction::PowerSenseStarStuff, "SenseStarStuff", 0x002C5A54u, 0x0025E18Au},
        {EdgeNativeAction::PowerSolarFlare, "SolarFlare", 0x002C5A59u, 0x0025E189u},
        {EdgeNativeAction::PowerSunlessSpace, "SunlessSpace", 0x002C5388u, 0x0025E188u},
        {EdgeNativeAction::PowerSupernova, "Supernova", 0x002C5387u, 0x0025E187u},
        {EdgeNativeAction::PowerVoidForm, "VoidForm", 0x002C5A53u, 0x0025E186u},
    }};
    inline constexpr auto kEdgeSpecificPowerActions=[] {
        std::array<EdgeNativeAction,kEdgePowerCatalog.size()> out{};
        for(std::size_t i=0;i<out.size();++i) out[i]=kEdgePowerCatalog[i].action;
        return out;
    }();
    constexpr const EdgePowerCatalogEntry* edgeSpecificPower(EdgeNativeAction action) noexcept {
        for(const auto& e:kEdgePowerCatalog) if(e.action==action) return &e;
        return nullptr;
    }
    constexpr std::uint32_t edgeSpecificPowerForm(EdgeNativeAction action) noexcept {
        const auto* e=edgeSpecificPower(action);
        return e?e->spellForm:0u;
    }
    constexpr std::uint32_t edgeSpecificPowerRankPerk(EdgeNativeAction action) noexcept {
        const auto* e=edgeSpecificPower(action);
        return e?e->rankPerk:0u;
    }
    constexpr bool edgePowerCatalogValid() noexcept {
        for(std::size_t i=0;i<kEdgePowerCatalog.size();++i) {
            const auto& a=kEdgePowerCatalog[i];
            if(!a.spellForm || !a.rankPerk || !a.token || !*a.token ||
                static_cast<std::uint32_t>(a.action)<101u) return false;
            if(i && !(std::string_view(kEdgePowerCatalog[i-1].token)<a.token)) return false;
            for(std::size_t j=0;j<i;++j) {
                const auto& b=kEdgePowerCatalog[j];
                if(a.action==b.action || a.spellForm==b.spellForm ||
                    a.rankPerk==b.rankPerk || std::string_view(a.token)==b.token) return false;
            }
        }
        return true;
    }
    static_assert(edgePowerCatalogValid());
    static_assert(static_cast<std::uint32_t>(EdgeNativeAction::PowerPersonalAtmosphere)==101u);
    static_assert(static_cast<std::uint32_t>(EdgeNativeAction::PowerAntiGravityField)==102u);
    static_assert(static_cast<std::uint32_t>(EdgeNativeAction::PowerVoidForm)==103u);
    static_assert(edgeSpecificPowerForm(EdgeNativeAction::PowerPersonalAtmosphere)==0x002C5389u);
    static_assert(edgeSpecificPowerForm(EdgeNativeAction::PowerAntiGravityField)==0x002BACBAu);
    static_assert(edgeSpecificPowerForm(EdgeNativeAction::PowerVoidForm)==0x002C5A53u);
}
