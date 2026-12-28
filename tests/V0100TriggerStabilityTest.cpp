#include <StarfieldDualSense/EffectsEngine.h>
#include <StarfieldDualSense/DualSenseReports.h>
#include <StarfieldDualSense/BluetoothDualSenseReports.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string_view>
using namespace sds;
using namespace std::chrono_literals;
void check(bool b, const char* msg) { if (!b) { std::cerr << "FAIL: " << msg << '\n'; std::exit(1); } }
GameEvent ev(GameEventType type, std::string_view name = {}, unsigned id = 0) {
    GameEvent e{}; e.type = type; e.formId = id; e.when = std::chrono::steady_clock::now();
    std::copy_n(name.begin(), (std::min)(name.size(), e.text.size()-1), e.text.begin()); return e;
}
bool neutral(const EffectState& s) { return s.output.leftTrigger == TriggerEffect{} && s.output.rightTrigger == TriggerEffect{}; }
int main() {
    using E=GameEventType;
    auto u=buildUsbOutputReport({}); auto b=buildBluetoothOutputReport({}, 1, true);
    check(u[11]==5 && u[22]==5 && (u[1]&12)==12,"USB explicit Off");
    check(b[13]==5 && b[24]==5 && (b[3]&12)==12,"BT explicit Off");
    for(unsigned i=1;i<11;++i) check(!u[11+i]&&!u[22+i]&&!b[13+i]&&!b[24+i],"all Off parameters zero");
    OutputState invalid{}; invalid.leftTrigger.mode=TriggerEffectMode::Calibrate;
    invalid.rightTrigger.mode=TriggerEffectMode::WeaponBreak;
    check(buildUsbOutputReport(invalid)==u,"invalid weapon or calibration request is explicit Off");
    invalid.leftTrigger.mode=TriggerEffectMode::PositionalResistance;
    check(buildUsbOutputReport(invalid)==u,"empty zones explicit Off");
    EffectsEngine e;
    auto now=std::chrono::steady_clock::now();
    auto armed=e.handle(ev(E::WeaponEquipped,"Maelstrom",1)).output;
    check(armed.rightTrigger!=TriggerEffect{} && armed.leftTrigger!=TriggerEffect{},"armed baseline");
    (void)e.handleRightTriggerInput(255,now);
    (void)e.handle(ev(E::WeaponFired,"WeaponFire"));
    check(neutral(e.handle(ev(E::MenuOpened,"LoadingMenu"))),"loading retires both trigger effects");
    check(neutral(e.handle(ev(E::WeaponFired,"WeaponFire"))),"late fire cannot rearm");
    check(neutral(e.handleRightTriggerInput(255,now)),"held physical R2 cannot rearm during load");
    check(neutral(e.tick(now+30s)),"expired transient cannot restore cached wall");
    check(neutral(e.handle(ev(E::MenuClosed,"LoadingMenu"))),"no stale wall after loading");
    check(e.handle(ev(E::WeaponEquipped,"Maelstrom",1)).output.rightTrigger==armed.rightTrigger,"fresh equip restores unchanged wall");
    check(neutral(e.handle(ev(E::MenuOpened,"MainMenu"))),"main menu retires both effects");
    check(neutral(e.handle(ev(E::WeaponEquipped,"Maelstrom",1))),"late main-menu equip rejected");
    check(neutral(e.tick(now+60s)),"main menu remains neutral");
    check(neutral(e.handle(ev(E::MenuClosed,"MainMenu"))),"no old-world weapon after main menu");
    (void)e.handle(ev(E::MenuOpened,"LoadingMenu"));
    check(neutral(e.handle(ev(E::WeaponEquipped,"Maelstrom",1))),"fresh loaded equip cached but muted");
    check(e.handle(ev(E::MenuClosed,"LoadingMenu")).output.rightTrigger==armed.rightTrigger,"fresh equip before load close restored");
    check(neutral(e.handle(ev(E::Shutdown))),"shutdown neutral");
    // H2: physical seat independent of menu pilot context. Reproduce the
    // actual landing log: HUD closes during loading, a fresh Maelstrom equip
    // arrives while the physical seat is still occupied, then touchdown.
    auto seat=[&](ShipTriggerSeatState mode) { auto x=ev(E::ShipTriggerSeatStateChanged); x.value=static_cast<float>(mode); return x; };
    EffectsEngine ship;
    (void)ship.handle(ev(E::WeaponEquipped,"Maelstrom",1));
    check(neutral(ship.handle(seat(ShipTriggerSeatState::SeatedStationary))),"landed physical seat blocks on-foot walls before HUD opens");
    check(neutral(ship.handle(ev(E::ShipPilotEntered))),"unverified pilot entry neutral");
    (void)ship.handle(ev(E::ShipLaunchLandingHapticsStarted,"takeoff"));
    auto cinematic=ship.state().output;
    check(cinematic.leftTrigger.mode==TriggerEffectMode::EffectEx && cinematic.rightTrigger==cinematic.leftTrigger,"takeoff unchanged while landed");
    check(ship.handle(seat(ShipTriggerSeatState::SeatedFlight)).output.leftTrigger==cinematic.leftTrigger,"airborne telemetry preserves active cinematic");
    auto flight=ship.handle(ev(E::ShipLaunchLandingHapticsStopped)).output;
    check(flight.leftTrigger!=TriggerEffect{} && flight.rightTrigger!=TriggerEffect{},"airborne stop restores ship walls");
    (void)ship.handle(ev(E::ShipEMWeaponFired));
    auto l2=ev(E::ShipL2WeaponFired); l2.value=5; (void)ship.handle(l2);
    check(neutral(ship.handle(seat(ShipTriggerSeatState::SeatedStationary))),"docking clears both ship trigger leases");
    check(neutral(ship.handle(ev(E::ShipEMWeaponFired))),"late ship R2 event blocked while docked");
    check(neutral(ship.handle(l2)),"late ship L2 event blocked while docked");
    check(neutral(ship.tick(now+1s)),"no stale EM retrigger");
    check(ship.handle(seat(ShipTriggerSeatState::SeatedFlight)).output.rightTrigger==flight.rightTrigger,"undocking restores ordinary flight wall");
    (void)ship.handle(ev(E::MenuOpened,"LoadingMenu"));
    (void)ship.handle(ev(E::ShipPilotInvalidated));
    (void)ship.handle(ev(E::MenuClosed,"LoadingMenu"));
    (void)ship.handle(ev(E::ShipPilotExited));
    check(neutral(ship.handle(ev(E::WeaponEquipped,"Maelstrom",1))),"HUD exit while physically seated cannot restore on-foot walls");
    check(neutral(ship.handle(ev(E::WeaponFired,"WeaponFire"))),"late on-foot firing blocked while seated");
    auto landing=ship.handle(ev(E::ShipLaunchLandingHapticsStarted,"landing")).output;
    check(landing.leftTrigger==cinematic.leftTrigger && landing.rightTrigger==cinematic.rightTrigger,"landing cinematic unchanged despite HUD closure");
    check(ship.handle(seat(ShipTriggerSeatState::SeatedStationary)).output.rightTrigger==landing.rightTrigger,"touchdown sample does not truncate cinematic");
    auto stop=ev(E::ShipLaunchLandingHapticsStopped,"landing"); stop.value=1;
    check(neutral(ship.handle(stop)),"confirmed touchdown neutral while still seated");
    check(neutral(ship.handleRightTriggerInput(255,now+2s)),"landed physical R2 cannot rearm");
    check(neutral(ship.handleShipLeftTriggerInput(255,now+2s)),"landed physical L2 cannot rearm");
    check(neutral(ship.tick(now+3s)),"landed neutral persists");
    check(ship.handle(seat(ShipTriggerSeatState::Unseated)).output.rightTrigger==armed.rightTrigger,"actual seat exit restores fresh cached on-foot wall");
    // Confirmed touchdown must also work even if the separate seat sample was dropped.
    EffectsEngine fallback;
    (void)fallback.handle(ev(E::ShipPilotEntered));
    (void)fallback.handle(seat(ShipTriggerSeatState::SeatedFlight));
    (void)fallback.handle(ev(E::ShipLaunchLandingHapticsStarted,"landing"));
    check(neutral(fallback.handle(stop)),"touchdown stop self-contained even without seat event");
    check(neutral(fallback.handle(ev(E::MenuOpened,"MainMenu"))),"main menu clears physical seat authority");
    (void)fallback.handle(ev(E::MenuClosed,"MainMenu"));
    check(fallback.handle(ev(E::WeaponEquipped,"Maelstrom",1)).output.rightTrigger==armed.rightTrigger,"new world not blocked by stale seat");
    std::cout<<"PASS: H2 physical seat, docking, landing HUD closure, touchdown, cinematic and exit recovery\n";
    std::cout<<"PASS: USB and BT explicit Off, invalid effects, world/menu lifecycle, late input and fresh equip recovery\n";
}
