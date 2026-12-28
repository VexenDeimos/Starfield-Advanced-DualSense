#include <StarfieldDualSense/EdgeNativeActionMailbox.h>
#include <StarfieldDualSense/Touchpad.h>
#include <vector>
#include <iostream>
#include <cstdlib>
using namespace sds;
using namespace std::chrono_literals;
static void check(bool b,const char* msg){if(!b){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}}
int main(){
    for(auto path:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        EdgeNativeActionMailbox box; EdgeCombatDispatch dispatch;
        auto t=EdgeCombatDispatch::Clock::time_point{};
        std::vector<NativeInputEmission> frames;
        bool fail=false;
        auto emit=[&](const NativeInputEmission& e){if(fail)return false;frames.push_back(e);return true;};
        auto set=[&](EdgeNativeAction a,bool down){check(box.publish(path,{{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(a)},down},t),"mailbox publish");};
        auto tick=[&](bool eligible=true,std::array<bool,2> physical={}){dispatch.tick(box.combat(path),path,eligible,physical,t,emit);t+=20ms;};
        set(EdgeNativeAction::Aim,true);check(box.takeActivity(path,true,t),"activity independent of menu");tick();
        check(frames.size()==1&&frames.back().userEvent=="SecondaryAttack"&&frames.back().value==1&&frames.back().heldDownSecs==0,"aim down");
        check(frames.back().deviceId==(path==ConnectionType::Usb?1281u:0u),"transport device");
        check(frames.back().status==0,"aim begins with neutral status");
        check(isEdgeCombatSemantic(frames.back()),"aim is semantic combat");
        check(edgeCombatDebounceIdentity(packNativeButtonDebounceState(9,0),frames.back())==0x0002000900000000ull,"aim gamepad debounce identity");
        set(EdgeNativeAction::Fire,true);tick();check(frames.size()==3&&frames.back().userEvent=="PrimaryAttack"&&frames[1].heldDownSecs>0,"simultaneous held aim fire");
        check(frames.back().status==0,"fire begins with neutral status");
        check(edgeCombatDebounceIdentity(packNativeButtonDebounceState(10,0),frames.back())==0x0002000A00000000ull,"fire gamepad debounce identity");
        NativeInputEmission menu{}; menu.userEvent="QuickInventory"; menu.idCode=73;
        check(edgeCombatDebounceIdentity(packNativeButtonDebounceState(73,0),menu)==0x0000004900000000ull,"menu metadata unchanged");
        set(EdgeNativeAction::Aim,false);tick();check(frames[3].value==0&&frames[3].idCode==9&&frames[4].idCode==10&&frames[4].value==1,"independent release");
        tick(false);check(frames.back().value==0&&frames.back().idCode==10,"context cancellation");
        auto n=frames.size();tick();check(frames.size()==n,"no resume while held");
        set(EdgeNativeAction::Fire,false);set(EdgeNativeAction::Fire,true);tick();check(frames.back().value==1,"fresh press");
        tick(true,{false,true});n=frames.size();tick(true,{false,true});check(frames.size()==n,"physical trigger takes priority");
        tick();check(frames.back().value==0,"cleanup after real trigger neutral");n=frames.size();tick();check(frames.size()==n,"no rearm while held after overlap");
        set(EdgeNativeAction::Fire,false);set(EdgeNativeAction::Fire,true);tick();box.cancel(path);fail=true;tick();fail=false;tick();check(frames.back().value==0,"failed cleanup retried");
        set(EdgeNativeAction::Aim,true);tick();dispatch.stop(emit);check(frames.back().idCode==9&&frames.back().value==0,"shutdown release");
        box.clear();tick();check(frames.back().value==0,"clear no activation");
        set(EdgeNativeAction::Aim,true);tick(true,{true,false});n=frames.size();tick();check(frames.size()==n,"physical-first blocks mapped activation");
    }
    // B7 regression: Aim follows every advancing tick on USB and BT.
    // Fire retains its 15 ms minimum interval on both transports.
    for(auto path:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        EdgeCombatDispatch dispatch;
        EdgeCombatSample sample{{true,true},{1,1}};
        auto t=EdgeCombatDispatch::Clock::time_point{};
        std::vector<NativeInputEmission> frames;
        auto emit=[&](const NativeInputEmission& e){frames.push_back(e);return true;};
        auto tick=[&]{dispatch.tick(sample,path,true,{},t,emit);};
        tick(); check(frames.size()==2,"cadence initial down");
        tick(); check(frames.size()==2,"same instant no duplicate");
        t+=8ms;tick();
        check(frames.size()==3&&frames.back().idCode==9&&frames.back().heldDownSecs>0,"aim every fast tick on both transports");
        check(frames.back().previousHeldDownSecs==0,"first aim hold previous zero");
        t+=8ms;tick();
        check(frames.size()==5,"fire unchanged at 16ms");
        check(frames.back().idCode==10,"fire cadence independent");
        check(frames[3].idCode==9&&frames[3].previousHeldDownSecs==frames[2].heldDownSecs,"aim held history continuous");
        t+=8ms;sample.held[0]=false;tick();
        check(frames.back().idCode==9&&frames.back().value==0,"release immediate even on fast tick");
        t+=8ms;tick();check(frames.back().idCode==10&&frames.back().value==1,"fire remains held after aim release");
        dispatch.stop(emit);check(frames.back().idCode==10&&frames.back().value==0,"fire cleanup");
    }
    // Integration regression: real USB/BT report parsing -> session -> mailbox
    // -> production combat gate. No ControllerManager Bluetooth snapshot.
    for(auto path:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        EdgeMappingSession session; EdgeTransitionBatch initial;
        check(session.configure(edgePhase3Bindings(),initial),"integration bindings");
        EdgeNativeActionMailbox box; EdgeCombatDispatch dispatch;
        auto t=EdgeCombatDispatch::Clock::time_point{};
        std::vector<NativeInputEmission> frames;
        auto emit=[&](const NativeInputEmission& e){frames.push_back(e);return true;};
        const auto other=path==ConnectionType::Usb?ConnectionType::Bluetooth:ConnectionType::Usb;
        auto report=[&](std::uint8_t edge,std::uint8_t l2=0,std::uint8_t r2=0,std::uint8_t buttons=0){
            std::array<std::uint8_t,78> raw{};
            const std::size_t off=path==ConnectionType::Usb?1:2;
            raw[0]=path==ConnectionType::Usb?1:0x31;
            raw[off+4]=l2;raw[off+5]=r2;raw[off+7]=8;raw[off+8]=buttons;raw[off+9]=edge;
            const auto input=path==ConnectionType::Usb?parseUsbInputReport(std::span(raw).first(64)):parseBluetoothInputReport(raw);
            check(input.has_value(),"parse real report layout");
            auto batch=session.report(raw[off+9]&kEdgeButtonMask,true,t);
            box.publishReport(path,*input,batch,t);
        };
        auto tick=[&]{const auto sample=box.combatInput(path,t);dispatch.tick(sample.sample,path,sample.fresh,sample.physical,t,emit);};
        check(!box.combatInput(path,t).fresh,"no initial report");
        report(0);tick();check(frames.empty(),"baseline no events");
        t+=20ms;report(0xC0);tick();
        check(frames.size()==2&&frames[0].idCode==9&&frames[1].idCode==10,"both live through transport-local gate");
        check(!box.combatInput(other,t).fresh,"other transport isolated");
        t+=20ms;report(0x80);tick();check(frames[2].idCode==9&&frames[2].value==0,"release aim");
        t+=20ms;report(0);tick();check(frames.back().idCode==10&&frames.back().value==0,"release fire");
        t+=20ms;report(0x40,200);auto n=frames.size();tick();check(frames.size()==n,"real analog trigger takes priority");
        t+=20ms;report(0x40);tick();check(frames.size()==n,"no resume after overlap");
        t+=20ms;report(0);tick();t+=20ms;report(0x80,0,0,8);tick();check(frames.size()==n,"real digital trigger takes priority");
        t+=20ms;report(0);tick();t+=20ms;report(0x40);tick();check(frames.back().value==1,"fresh aim press");
        t+=500ms;check(!box.combatInput(path,t).fresh,"stale report rejected");tick();check(frames.back().value==0,"stale report releases");
        auto expired=session.tick(true,t);if(expired.count)box.cancel(path);
        report(0x40);n=frames.size();tick();check(frames.size()==n,"held through stale report cannot resume");
        box.cancel(path);check(!box.combatInput(path,t).fresh,"disconnect invalidates report");
    }
    std::cout<<"PASS: USB/BT native held action planning, menu-independent activity, overlap priority, context cancellation, retry and shutdown\n";
}
