#include <StarfieldDualSense/L2TriggerEffects.h>
#include <StarfieldDualSense/EffectsEngine.h>
#include <StarfieldDualSense/FireMarkerEventTag.h>
#include <StarfieldDualSense/L2ReloadWwise.h>
#include <utility>
#include <string_view>
#include <StarfieldDualSense/DualSenseReports.h>
#include <StarfieldDualSense/BluetoothDualSenseReports.h>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace sds;
using P = L2TriggerProfile;
void check(bool ok, const char* label) {
    if (!ok) { std::cerr << "FAIL: " << label << '\n'; std::exit(1); }
}
int main() {
    const std::array<P, 6> profiles{P::Light, P::Medium, P::Heavy, P::Extreme, P::Melee, P::ContinuousHeavy};
    // Approved R4 A/E/E/G plus smooth melee and Cutter.
    const std::array<std::array<std::uint8_t, 11>, 6> expected{{
        {{0x25,0x0c,0,3}}, {{0x25,0x24,0,3}}, {{0x25,0x24,0,3}},
        {{0x25,0x24,0,7}}, {{0x01,0,20}}, {{0x01,0,40}}
    }};
    OutputState state{};
    state.rightTrigger.mode = TriggerEffectMode::EffectEx;
    state.rightTrigger.startPosition = 73;
    state.rightTrigger.beginForce = 195;
    state.rightTrigger.middleForce = 255;
    state.rightTrigger.endForce = 175;
    state.rightTrigger.frequency = 18;
    state.lightbar = {11,22,33};
    const auto baseline = buildUsbOutputReport(state);
    for (unsigned i = 0; i < profiles.size(); ++i) {
        state.leftTrigger = makeL2TriggerEffect(profiles[i]);
        const auto usb = buildUsbOutputReport(state);
        check(std::equal(expected[i].begin(), expected[i].end(), usb.begin()+22), "final L2 golden bytes");
        for (unsigned j=0; j<usb.size(); ++j) if(j<22 || j>=33) check(usb[j]==baseline[j], "unchanged R2 and other USB fields");
        const auto bt = buildBluetoothOutputReport(state, 3, true);
        check(std::equal(usb.begin()+1, usb.end(), bt.begin()+3), "BT common payload parity");
        std::uint32_t crc=0xffffffffU;
        auto add=[&](std::uint8_t b){crc^=b; for(int j=0;j<8;++j) crc=(crc>>1)^((crc&1)?0xedb88320U:0U);};
        add(0xa2); for(unsigned j=0;j<74;++j) add(bt[j]); crc=~crc;
        for(unsigned j=0;j<4;++j) check(bt[74+j]==std::uint8_t(crc>>(8*j)), "BT CRC");
    }
    state.leftTrigger = makeL2TriggerEffect(P::None);
    check(buildUsbOutputReport(state)==baseline, "explicit off");
    check(makeL2TriggerEffect(P::Medium,0)==TriggerEffect{}, "zero strength off");
    check(makeL2TriggerEffect(P::Medium,std::numeric_limits<float>::quiet_NaN())==TriggerEffect{}, "invalid strength off");
    check(makeL2TriggerEffect(P::Medium,.5F).force==2, "global strength scaling");
    check(makeL2TriggerEffect(P::ContinuousHeavy,.5F).force==20, "smooth heavy strength scaling");
    check(makeL2TriggerEffect(P::ContinuousHeavy,0)==TriggerEffect{}, "smooth heavy zero off");
    state.leftTrigger.mode=TriggerEffectMode::PositionalResistance;
    state.leftTrigger.resistanceZones.fill(0);
    check(buildUsbOutputReport(state)==baseline, "all-zero positional mode off");
    state.leftTrigger.resistanceZones[0]=1; state.leftTrigger.resistanceZones[9]=255;
    const auto sparse=buildUsbOutputReport(state);
    check(sparse[22]==0x21 && sparse[23]==1 && sparse[24]==2 && sparse[25]==0 && sparse[26]==0 && sparse[27]==0 && sparse[28]==0x38, "sparse and clamped zones golden bytes");
    // Dedicated mechanical break: zones 2 and 3, force 4.
    state.leftTrigger = {};
    state.leftTrigger.mode = TriggerEffectMode::WeaponBreak;
    state.leftTrigger.startPosition = 2;
    state.leftTrigger.endPosition = 3;
    state.leftTrigger.force = 4;
    const auto wall = buildUsbOutputReport(state);
    check(wall[22] == 0x25 && wall[23] == 0x0c && wall[24] == 0 && wall[25] == 3, "weapon-break golden bytes");
    for (unsigned j=26; j<33; ++j) check(wall[j]==0, "unused weapon-break bytes zero");
    for (unsigned j=0; j<wall.size(); ++j) if(j<22 || j>=33) check(wall[j]==baseline[j], "weapon-break R2 isolation");
    const auto wallBt = buildBluetoothOutputReport(state, 3, true);
    check(std::equal(wall.begin()+1, wall.end(), wallBt.begin()+3), "weapon-break BT parity");
    std::uint32_t wallCrc=0xffffffffU;
    auto addWall=[&](std::uint8_t b){wallCrc^=b; for(int j=0;j<8;++j) wallCrc=(wallCrc>>1)^((wallCrc&1)?0xedb88320U:0U);};
    addWall(0xa2); for(unsigned j=0;j<74;++j) addWall(wallBt[j]); wallCrc=~wallCrc;
    for(unsigned j=0;j<4;++j) check(wallBt[74+j]==std::uint8_t(wallCrc>>(8*j)), "weapon-break BT CRC");
    state.leftTrigger.startPosition=7; state.leftTrigger.endPosition=8; state.leftTrigger.force=8;
    const auto upper=buildUsbOutputReport(state);
    check(upper[22]==0x25 && upper[23]==0x80 && upper[24]==1 && upper[25]==7, "high zone mask");
    state.leftTrigger.startPosition=1;
    check(buildUsbOutputReport(state)==baseline, "invalid start off");
    state.leftTrigger.startPosition=2; state.leftTrigger.endPosition=2;
    check(buildUsbOutputReport(state)==baseline, "invalid end off");
    state.leftTrigger.endPosition=9;
    check(buildUsbOutputReport(state)==baseline, "out-of-range end off");
    state.leftTrigger.endPosition=3; state.leftTrigger.force=0;
    check(buildUsbOutputReport(state)==baseline, "zero weapon force off");
    state.leftTrigger.force=9;
    check(buildUsbOutputReport(state)==baseline, "invalid weapon force off");
    // Real EffectsEngine event wiring, independently of R2.
    EffectsEngine engine;
    const auto event = [](GameEventType type, std::string_view name = {}) {
        GameEvent e{}; e.type = type;
        if (type == GameEventType::ShipPilotEntered || type == GameEventType::ShipPilotResumed) e.value = 1.0F;
        std::copy_n(name.begin(), std::min(name.size(), e.text.size()-1), e.text.begin());
        return e;
    };
    check(engine.state().output.leftTrigger == TriggerEffect{}, "startup neutral");
    {
        using E = GameEventType;
        using Clock = std::chrono::steady_clock;
        const auto t = Clock::now();
        auto ev = [&](E type, std::string_view name = {}, std::uint32_t id = 0,
                      std::chrono::milliseconds delay = std::chrono::milliseconds(0)) {
            auto e = event(type, name); e.formId = id; e.when = t + delay; return e;
        };
        check(isL2ReloadStartMarker("ReloadStart") && !isL2ReloadStartMarker("reloadStart") &&
              !isL2ReloadStartMarker("ReloadComplete") && !isL2ReloadStartMarker("ReloadAbort") &&
              !isL2ReloadStartMarker("CancelAbort") && !isL2ReloadStartMarker("WeaponFire") &&
              isL2ReloadExitMarker("OnReloadExit") && !isL2ReloadExitMarker("ReloadComplete"),
              "only confirmed graph lifecycle tags");
        WeaponSpeakerProfile eon{};
        eon.weaponIdentity = "Eon";
        eon.cues = {{"mag-out", WeaponSpeakerTrigger::WwisePost, 0, 0xAA2B3F43u, 2, true},
                    {"bolt-close", WeaponSpeakerTrigger::WwisePost, 0, 0x895228B0u, 2, true},
                    {"draw", WeaponSpeakerTrigger::WwisePost, 0, 0x7D5840F7u, 2, true}};
        check(findL2ReloadWwiseCue(eon, 0xAA2B3F43u, 2, 0, false) != nullptr &&
              !findL2ReloadWwiseCue(eon, 0xD7B01A91u, 2, 0, false) &&
              !findL2ReloadWwiseCue(eon, 0xAA2B3F43u, 3, 0, false) &&
              !findL2ReloadWwiseCue(eon, 0xAA2B3F43u, 2, 1, false) &&
              !findL2ReloadWwiseCue(eon, 0xAA2B3F43u, 2, 0, true) &&
              !findL2ReloadWwiseCue(eon, 0x895228B0u, 2, 0, false) &&
              !findL2ReloadWwiseCue(eon, 0x7D5840F7u, 2, 0, false),
              "exact equipped weapon player reload cue only");
        EffectsEngine reload;
        (void)reload.handle(ev(E::L2ReloadStarted));
        auto before = reload.handle(ev(E::WeaponEquipped,"Eon",101)).output;
        check(before.leftTrigger == makeL2TriggerEffect(P::Light), "no stale startup reload");
        auto muted = reload.handle(ev(E::L2ReloadStarted)).output;
        check(muted.leftTrigger == TriggerEffect{} && muted.rightTrigger == before.rightTrigger,
              "reload neutralizes only L2");
        check(reload.handle(ev(E::L2EquipmentSnapshot,"Eon",101)).output.leftTrigger == TriggerEffect{},
              "same-weapon equipment poll cannot revive L2 during reload");
        check(reload.tick(t + std::chrono::seconds(2)).output.leftTrigger == TriggerEffect{}, "reload survives tick");
        (void)reload.handle(ev(E::MenuOpened,"PauseMenu"));
        (void)reload.handle(ev(E::ReloadCompleted));
        (void)reload.handle(ev(E::L2ReloadEnded));
        check(reload.state().output.leftTrigger == TriggerEffect{}, "exit cannot override menu");
        check(reload.handle(ev(E::MenuClosed,"PauseMenu")).output.leftTrigger == before.leftTrigger,
              "completion restores approved L2 after menu closes");
        (void)reload.handle(ev(E::L2ReloadStarted));
        check(reload.handle(ev(E::ReloadCompleted)).output.leftTrigger == TriggerEffect{},
              "magazine completion does not end animation suppression");
        check(reload.handle(ev(E::L2ReloadEnded)).output.leftTrigger == before.leftTrigger,
              "native reload animation exit restores L2 immediately");
        (void)reload.handle(ev(E::L2ReloadStarted));
        (void)reload.handle(ev(E::ReloadCompleted));
        check(reload.tick(t + std::chrono::seconds(3)).output.leftTrigger == before.leftTrigger,
              "missing exit after completion recovers within bounded grace");
        (void)reload.handle(ev(E::L2ReloadStarted));
        auto changed = reload.handle(ev(E::WeaponEquipped,"Grendel",102)).output;
        check(changed.leftTrigger == makeL2TriggerEffect(P::Medium), "weapon swap cancels reload gate");
        (void)reload.handle(ev(E::L2ReloadStarted));
        check(reload.handle(ev(E::L2WeaponUnequipped,"",102)).output.leftTrigger == makeL2TriggerEffect(P::Melee),
              "unequip cancels reload gate");
        (void)reload.handle(ev(E::L2ReloadStarted));
        check(reload.state().output.leftTrigger == makeL2TriggerEffect(P::Melee), "unarmed ignores reload start");
        (void)reload.handle(ev(E::WeaponEquipped,"Eon",101));
        (void)reload.handle(ev(E::L2ReloadStarted));
        (void)reload.handle(ev(E::L2ReloadStarted,"",0,std::chrono::seconds(3)));
        check(reload.tick(t + std::chrono::seconds(12)).output.leftTrigger == before.leftTrigger,
              "missing completion recovers after bounded lease; duplicates do not extend it");
        (void)reload.handle(ev(E::L2ReloadStarted));
        check(reload.handle(ev(E::WeaponFired,"WeaponFire")).output.leftTrigger == before.leftTrigger,
              "real shot clears interrupted reload");
        (void)reload.handle(ev(E::L2ReloadStarted));
        auto cockpit = reload.handle(ev(E::ShipPilotEntered)).output;
        check(cockpit.leftTrigger == cockpit.rightTrigger && cockpit.leftTrigger != TriggerEffect{},
              "ship context owns both triggers despite previous reload");
        check(reload.handle(ev(E::L2ReloadStarted)).output.leftTrigger == cockpit.leftTrigger,
              "reload event cannot mute ship L2");
    }

    const auto snapshot = [&](std::string_view name, std::uint32_t id) {
        auto e = event(GameEventType::L2EquipmentSnapshot, name); e.formId = id; return e;
    };
    {
        EffectsEngine fresh;
        const auto initialR2 = fresh.state().output.rightTrigger;
        check(fresh.handle(snapshot("", 0)).output.leftTrigger == makeL2TriggerEffect(P::Melee), "initial unarmed smooth resistance");
        check(fresh.state().output.rightTrigger == initialR2, "initial unarmed does not change R2");
        check(fresh.handle(snapshot("Cutter", 301)).output.leftTrigger == makeL2TriggerEffect(P::ContinuousHeavy), "loaded armed save initializes L2");
        check(fresh.handle(snapshot("", 0)).output.leftTrigger == makeL2TriggerEffect(P::Melee), "snapshot clears previous weapon effect");
        check(fresh.handle(event(GameEventType::MenuOpened,"LoadingMenu")).output.leftTrigger == TriggerEffect{}, "loading neutral");
        check(fresh.handle(snapshot("Eon", 302)).output.leftTrigger == TriggerEffect{}, "ignore snapshot during loading");
        check(fresh.handle(event(GameEventType::MenuClosed,"LoadingMenu")).output.leftTrigger == TriggerEffect{}, "wait for fresh gameplay snapshot");
        check(fresh.handle(snapshot("", 0)).output.leftTrigger == makeL2TriggerEffect(P::Melee), "unarmed after load");
        (void)fresh.handle(event(GameEventType::MenuOpened,"MainMenu"));
        check(fresh.handle(snapshot("", 0)).output.leftTrigger == TriggerEffect{}, "main menu snapshot cannot arm L2");
        (void)fresh.handle(event(GameEventType::MenuClosed,"MainMenu"));
        check(fresh.handle(snapshot("Eon", 302)).output.leftTrigger == makeL2TriggerEffect(P::Light), "armed startup after main menu");
        check(fresh.state().output.rightTrigger == initialR2, "all L2 snapshots leave R2 unchanged");
        check(fresh.handle(event(GameEventType::Shutdown)).output.leftTrigger == TriggerEffect{}, "shutdown neutral after snapshots");
    }

    for (const auto& [name, p] : std::array<std::pair<std::string_view,P>,7>{{
        {"Eon",P::Light},{"Grendel",P::Medium},{"Hard Target",P::Heavy},
        {"Microgun",P::Extreme},{"Cutter",P::ContinuousHeavy},{"Arc Welder",P::Medium},{"Combat Knife",P::Melee}}}) {
        check(engine.handle(event(GameEventType::WeaponEquipped,name)).output.leftTrigger == makeL2TriggerEffect(p), "equip L2 mapping");
    }
    check(engine.handle(event(GameEventType::WeaponEquipped,"Unarmed")).output.leftTrigger == makeL2TriggerEffect(P::Melee), "explicit unarmed identity");
    const auto equipWithId = [&](std::string_view name, std::uint32_t id) {
        auto e = event(GameEventType::WeaponEquipped, name); e.formId = id; return e;
    };
    const auto unequipWithId = [&](std::uint32_t id) {
        auto e = event(GameEventType::L2WeaponUnequipped); e.formId = id; return e;
    };
    for (const auto& [name, profile] : std::array<std::pair<std::string_view,P>,4>{{
        {"Eon",P::Light},{"Cutter",P::ContinuousHeavy},
        {"Microgun",P::Extreme},{"Combat Knife",P::Melee}}}) {
        const auto armed = engine.handle(equipWithId(name, 100)).output;
        check(armed.leftTrigger == makeL2TriggerEffect(profile), "armed before unequip");
        check(engine.handle(unequipWithId(999)).output.leftTrigger == armed.leftTrigger, "unrelated unequip ignored");
        const auto unarmed = engine.handle(unequipWithId(100)).output;
        check(unarmed.leftTrigger == makeL2TriggerEffect(P::Melee), "unequip resets L2 to melee");
        check(unarmed.rightTrigger == armed.rightTrigger, "unequip leaves R2 unchanged");
        check(engine.tick(std::chrono::steady_clock::now()).output.leftTrigger == unarmed.leftTrigger, "unarmed effect persists");
    }
    (void)engine.handle(equipWithId("Cutter", 100));
    (void)engine.handle(equipWithId("Eon", 200));
    check(engine.handle(unequipWithId(100)).output.leftTrigger == makeL2TriggerEffect(P::Light), "old weapon unequip after new equip ignored");
    (void)engine.handle(event(GameEventType::MenuOpened,"InventoryMenu"));
    check(engine.handle(unequipWithId(200)).output.leftTrigger == TriggerEffect{}, "unequip in inventory stays neutral");
    check(engine.handle(event(GameEventType::MenuClosed,"InventoryMenu")).output.leftTrigger == makeL2TriggerEffect(P::Melee), "unarmed restored after inventory");
    check(engine.handle(equipWithId("Microgun", 300)).output.leftTrigger == makeL2TriggerEffect(P::Extreme), "reequip after unarmed");
    auto out=engine.handle(event(GameEventType::WeaponEquipped,"Eon")).output;
    const auto r2=out.rightTrigger;
    check(engine.handle(event(GameEventType::MenuOpened,"PauseMenu")).output.leftTrigger == TriggerEffect{}, "menu neutral");
    check(engine.state().output.rightTrigger == r2, "L2 menu gate leaves R2 alone");
    (void)engine.handle(event(GameEventType::MenuOpened,"DataMenu"));
    check(engine.handle(event(GameEventType::MenuClosed,"PauseMenu")).output.leftTrigger == TriggerEffect{}, "nested menu neutral");
    check(engine.handle(event(GameEventType::MenuClosed,"DataMenu")).output.leftTrigger == makeL2TriggerEffect(P::Light), "menu restore");
    check(engine.handle(event(GameEventType::GamePaused)).output.leftTrigger == TriggerEffect{}, "pause neutral");
    check(engine.handle(event(GameEventType::GameUnpaused)).output.leftTrigger == makeL2TriggerEffect(P::Light), "unpause restore");
    check(engine.handleRightTriggerInput(255, std::chrono::steady_clock::now()).output.leftTrigger == makeL2TriggerEffect(P::Light), "R2 pull preserves L2");
    check(engine.tick(std::chrono::steady_clock::now()).output.leftTrigger == makeL2TriggerEffect(P::Light), "tick preserves L2");
    const auto loaded=configureCustomWeaponProfiles(true,R"toml(
[[CustomWeapons]]
EditorID = "SADFinalTest"
L2TriggerProfile = "None"
)toml");
    check(loaded.l2Loaded==1,"L2-only alias loaded");
    auto custom=event(GameEventType::WeaponEquipped,"Eon");
    const std::string_view raw="SADFinalTest|Eon";
    std::copy(raw.begin(),raw.end(),custom.l2Identity.begin());
    check(engine.handle(custom).output.leftTrigger == TriggerEffect{}, "raw L2-only override");
    check(engine.equippedWeaponProfile() && engine.equippedWeaponProfile()->name=="Eon", "raw L2 override leaves R2 profile alone");
    (void)configureCustomWeaponProfiles(true,{});
    check(engine.handle(event(GameEventType::Shutdown)).output.leftTrigger == TriggerEffect{}, "shutdown neutral");
    std::cout << "PASS: approved L2 effects, gameplay wiring, USB/BT payload and CRC, R2 isolation\n";
}
