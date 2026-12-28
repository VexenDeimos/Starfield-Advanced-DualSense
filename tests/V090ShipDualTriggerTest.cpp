#include <StarfieldDualSense/EffectsEngine.h>
#include <StarfieldDualSense/ShipDualTriggerRouter.h>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <string_view>
using namespace std::chrono_literals;
using S=sds::ShipTriggerSide; using F=sds::ShipTriggerFamily; using E=sds::GameEventType;
int failures=0;
void check(bool ok,const char* name){std::cout<<(ok?"PASS ":"FAIL ")<<name<<'\n'; if(!ok)++failures;}
int main(){
    const auto t=std::chrono::steady_clock::time_point{100s};
    sds::ShipDualTriggerRouter r;
    check(r.shot(1,10,F::Ballistic,t)==S::None,"no pilot authority");
    r.setPilot(true);
    r.input(S::Left,true,t);
    check(r.shot(1,10,F::Ballistic,t+1ms)==S::Left,"learn left from isolated fire");
    check(r.shot(1,10,F::Ballistic,t+2ms)==S::None,"duplicate suppressed");
    r.input(S::Left,false,t+50ms);
    r.input(S::Right,true,t+250ms);
    check(r.shot(2,20,F::Laser,t+260ms)==S::Right,"learn right independently");
    r.input(S::Left,true,t+300ms);
    check(r.shot(1,10,F::Ballistic,t+310ms)==S::Left,"known left while both held");
    check(r.shot(2,20,F::Laser,t+310ms)==S::Right,"known right same instant");
    check(r.shot(3,30,F::EM,t+320ms)==S::None,"unknown simultaneous shot suppressed");
    r.input(S::Left,false,t+400ms);
    check(r.shot(1,10,F::Ballistic,t+410ms)==S::None,"late left never routes right");
    check(r.shot(3,30,F::EM,t+410ms)==S::None,"unknown release tail suppressed");
    check(r.shot(2,20,F::Laser,t+410ms)==S::Right,"right continues alone");
    r.setMenu(true); check(r.shot(2,20,F::Laser,t+500ms)==S::None,"menu blocks");
    r.setMenu(false); check(r.shot(2,20,F::Laser,t+600ms)==S::None,"fresh input required");
    r.setPilot(false); r.setPilot(true); r.input(S::Right,true,t+700ms);
    check(r.shot(1,10,F::Ballistic,t+710ms)==S::Right,"new pilot learns new assignment");
    r.setPilot(true); r.input(S::Other,true,t+800ms);
    check(r.shot(8,80,F::Missile,t+801ms)==S::None,"third group not a trigger");
    r.input(S::Left,true,t+802ms);
    check(r.shot(9,90,F::EM,t+803ms)==S::None,"third group prevents ambiguous learning");
    r.setCinematic(true); check(r.shot(9,90,F::EM,t+900ms)==S::None,"cinematic blocks");
    r.setCinematic(false); r.setPilot(true); r.input(S::Left,true,t+1s); r.disconnect();
    check(r.shot(1,10,F::Ballistic,t+1010ms)==S::None,"disconnect clears input");
    r.setPilot(true);
    r.physical(S::Left,255,t+2s);
    check(r.shot(11,110,F::Ballistic,t+2001ms)==S::None,"raw HID alone never authorizes fire");
    r.input(S::Left,true,t+2002ms);
    check(r.shot(11,110,F::Ballistic,t+2003ms)==S::Left,"native action supplies authority");
    r.physical(S::Left,0,t+2050ms);
    check(r.shot(11,110,F::Ballistic,t+2051ms)==S::None,"physical release revokes missing native release");
    r.input(S::Right,true,t+2300ms);
    check(r.shot(11,111,F::Ballistic,t+2301ms)==S::Right,"same family and event distinct weapon object");
    r.input(S::Left,true,t+2350ms);
    check(r.shot(11,110,F::Ballistic,t+2351ms)==S::Left && r.shot(11,111,F::Ballistic,t+2351ms)==S::Right,"same-family weapons remain independent");
    r.setMenu(true,true); r.setMenu(false);
    r.input(S::Right,true,t+2500ms);
    check(r.shot(11,110,F::Ballistic,t+2501ms)==S::Right,"DataMenu invalidates previous assignment");
    // Bluetooth can deliver a delayed positive native sample after HID release.
    // A second idle sample must revoke it without extending the 180 ms guard.
    check(r.nativeDown(S::Other,3.0F/255.0F,true),"BT third weapon group unchanged");
    check(r.nativeDown(S::Left,3.0F/255.0F,false),"USB small positive input unchanged");
    for (auto stale : {S::Left,S::Right}) {
        check(!r.nativeDown(stale,3.0F/255.0F,true) && !r.nativeDown(stale,12.0F/255.0F,true),
            "BT low analog tail stays released");
        check(r.nativeDown(stale,13.0F/255.0F,true),"BT early genuine native pull stays eligible");
        const auto fresh = stale == S::Left ? S::Right : S::Left;
        r.setPilot(true);
        r.physical(stale,255,t,true);
        check(r.shot(20,200,F::Laser,t+1ms)==S::None,"BT HID alone cannot authorize a shot");
        r.input(stale,true,t+2ms);
        check(r.shot(20,200,F::Laser,t+3ms)==stale,"BT first resolved isolated shot");
        r.physical(stale,0,t+20ms,true);
        r.input(stale,true,t+22ms);
        r.physical(stale,12,t+23ms,true);
        r.physical(fresh,255,t+30ms,true);
        r.input(fresh,true,t+31ms);
        check(r.shot(20,200,F::Laser,t+50ms)==S::None,"BT stale post cannot fire on the opposite side");
        check(r.shot(21,201,F::Ballistic,t+202ms)==S::None,"BT late callback retains release guard");
        r.physical(stale,0,t+203ms,true);
        check(r.shot(21,201,F::Ballistic,t+203ms)==fresh,"BT idle reports let opposite side learn after guard");
        r.physical(stale,255,t+250ms,true);
        r.input(stale,true,t+251ms);
        r.physical(stale,0,t+249ms,true);
        check(r.shot(20,200,F::Laser,t+253ms)==stale,"BT old idle sample cannot revoke a new press");
        check(r.shot(21,201,F::Ballistic,t+253ms)==fresh,"BT known simultaneous weapons remain independent");
        check(r.shot(22,202,F::EM,t+254ms)==S::None,"BT unknown simultaneous shot stays blocked");
    }
    r.setPilot(true);
    r.input(S::Left,true,t);
    r.physical(S::Left,0,t+1ms);
    check(r.shot(23,203,F::Particle,t+2ms)==S::Left,"USB keeps existing edge-based HID release");
    sds::EffectsEngine e;
    auto send=[&](E type, auto when, float value=0.0F, std::string_view menu={}){
        sds::GameEvent ev{};ev.type=type;ev.when=when;ev.value=(type==E::ShipPilotEntered || type==E::ShipPilotResumed) ? 1.0F : value;
        std::copy_n(menu.begin(),std::min(menu.size(),ev.text.size()-1),ev.text.begin());
        return e.handle(ev).output;
    };
    auto base=send(E::ShipPilotEntered,t);
    check(base.leftTrigger==base.rightTrigger && base.leftTrigger.mode!=sds::TriggerEffectMode::Off,"both cockpit walls armed");
    auto right=send(E::ShipLaserWeaponFired,t+1ms).rightTrigger;
    auto both=send(E::ShipL2WeaponFired,t+2ms,1);
    check(both.rightTrigger==right && both.leftTrigger.mode==sds::TriggerEffectMode::EffectEx,"left ballistic with right laser");
    auto expired=e.tick(t+48ms).output;
    check(expired.rightTrigger==right && expired.leftTrigger.mode==sds::TriggerEffectMode::ContinuousResistance,"independent L2 expiry");
    auto l=send(E::ShipL2WeaponFired,t+50ms,2).leftTrigger;
    auto rr=send(E::ShipMissileWeaponFired,t+51ms);
    check(rr.leftTrigger==l && rr.rightTrigger.mode==sds::TriggerEffectMode::EffectEx,"right missile with left laser");
    (void)e.handleShipLeftTriggerInput(200,t+51ms);
    auto released=e.handleShipLeftTriggerInput(0,t+52ms).output;
    check(released.rightTrigger==rr.rightTrigger && released.leftTrigger==base.leftTrigger,"left release leaves right recoil");
    const E families[]{E::ShipBallisticWeaponFired,E::ShipLaserWeaponFired,E::ShipParticleWeaponFired,E::ShipMissileWeaponFired,E::ShipEMWeaponFired};
    for(unsigned i=0;i<5;++i){
        (void)send(E::ShipPilotEntered,t+1s+i*1s);
        auto a=send(families[i],t+1s+i*1s+1ms);
        auto b=send(E::ShipL2WeaponFired,t+1s+i*1s+2ms,static_cast<float>(i+1));
        check(a.rightTrigger==b.leftTrigger && a.rightTrigger==b.rightTrigger,"existing profile reused exactly");
    }
    auto muted=send(E::MenuOpened,t+7s,0,"PauseMenu");
    check(muted.leftTrigger.mode==sds::TriggerEffectMode::Off && muted.rightTrigger.mode==sds::TriggerEffectMode::Off,"both neutral in menu");
    (void)send(E::MenuClosed,t+8s,0,"PauseMenu");
    auto cinema=send(E::ShipLaunchLandingHapticsStarted,t+9s);
    auto ignored=send(E::ShipL2WeaponFired,t+9010ms,1);
    check(cinema.leftTrigger==ignored.leftTrigger && cinema.rightTrigger==ignored.rightTrigger,"cinematic keeps both triggers");
    auto restored=send(E::ShipLaunchLandingHapticsStopped,t+10s);
    check(restored.leftTrigger==base.leftTrigger,"cinematic restores cockpit L2 wall");
    return failures?1:0;
}
