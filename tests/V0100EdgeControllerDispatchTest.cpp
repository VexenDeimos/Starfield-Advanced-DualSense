#include <StarfieldDualSense/EdgeMappedButtonsApi.h>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace sds;
using namespace std::chrono_literals;
static void check(bool b,const char* msg) {if(!b){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}}
int main(){
    const auto usb=ConnectionType::Usb,bt=ConnectionType::Bluetooth;
    for(auto path:{usb,bt}) {
        EdgeNativeActionMailbox box; EdgeMappingSession session; EdgeTransitionBatch out;
        check(session.configure(edgePhase4Bindings(),out),"valid controller profile");
        auto t=EdgeMappingSession::Clock::time_point{};
        TouchState physical{};
        auto report=[&](std::uint8_t mask,bool focus=true){
            auto b=session.report(mask,focus,t);
            if(focus) box.publishReport(path,physical,b,t);else box.cancel(path);
            return box.controllerInput(path,t);
        };
        check(!report(0).sample.held[0],"baseline");t+=1ms;
        auto in=report(0xF0);check(in.fresh,"fresh");
        for(std::size_t i=0;i<kEdgeControllerCount;++i)check(in.sample.held[i]==(i<4),"exact four held");
        check(edgeMappedControllerButtonsV1(in)==0xC042,"V1 all four XInput bits");
        check(edgeMappedControllerButtonsV1(box.controllerInput(path==usb?bt:usb,t))==0,"V1 wrong transport neutral");
        check(box.takeActivity(path,true,t),"independent presentation activity");
        check(!box.take(path,true,t),"no semantic menu request");
        check(!box.combat(path).held[0]&&!box.combat(path).held[1],"no combat alias");
        check(!box.controllerInput(path==usb?bt:usb,t).fresh,"transport isolation");
        const auto old=in.sample.serial;
        t+=1ms;in=report(0xF0);check(in.sample.serial==old,"hold doesn't retrigger");
        t+=1ms;in=report(0xD0);check(!in.sample.held[1]&&in.sample.held[0]&&in.sample.held[2]&&in.sample.held[3],"independent release");
        t+=1ms;physical.dpad=0;physical.triangle=true;in=report(0xF0);
        check(in.dpadConflict&&!in.physical[1]&&in.physical[0],"opposite hat vs same button distinction");
        check(edgeMappedControllerButtonsV1(in)==0xC040,"V1 conflicting Dpad excluded");
        check(edgeMappedControllerButtonsV1(box.controllerInput(path,t+500ms))==0,"V1 stale neutral");
        check(in.sample.serial[1]!=old[1],"fresh press serial");
        check(!box.controllerInput(path,t+500ms).fresh,"stale deadline");
        t+=1ms;report(0xF0,false);check(!box.controllerInput(path,t).fresh,"focus cancellation");
        t+=1ms;in=report(0xF0);for(bool held:in.sample.held)check(!held,"held at focus gain suppressed");
        t+=1ms;report(0);t+=1ms;in=report(0x40);check(in.sample.held[2],"fresh press after focus");
        check(edgeMappedControllerButtonsV1(in)==0x40,"V1 L3 only");
        box.cancel(path);check(!box.controllerInput(path,t).sample.held[2],"disconnect cancels");
        check(edgeMappedControllerButtonsV1(box.controllerInput(path,t))==0,"V1 disconnect neutral");
        check(!box.publish(path,{{EdgeTargetKind::Controller,123456},true},t),"unsupported controller target rejected");
    }
    EdgeControllerSample all{{true,true,true,true},{1,2,3,4}};
    TouchState p{};p.l2=91;p.r2=132;p.leftX=42;p.cross=true;p.click=true;
    auto merged=edgeMergeBluetoothButtons(p,all);
    check(merged.triangle&&merged.square&&merged.l3&&merged.dpad==4,"BT all mapped buttons merged");
    auto expected=p;expected.triangle=expected.square=expected.l3=true;expected.dpad=4;
    check(merged==expected,"BT unrelated fields preserved");
    check(!p.triangle&&!p.square&&!p.l3&&p.dpad==8,"BT original report unchanged");
    p.dpad=0;check(edgeMergeBluetoothButtons(p,all).dpad==0,"BT physical opposite hat wins");
    p.dpad=3;check(edgeMergeBluetoothButtons(p,all).dpad==3,"BT physical diagonal remains");
    p.square=true;p.l3=true;EdgeControllerSample none{};
    check(edgeMergeBluetoothButtons(p,none)==p,"BT mapped release retains physical ownership");
    check(edgeMergeBluetoothButtons(p,all).square&&edgeMergeBluetoothButtons(p,none).square,"BT shared square no false release");
    // USB physical, context-resolved raw frames and captured identity.
    EdgeUsbControllerDispatch d; auto t=EdgeUsbControllerDispatch::Clock::time_point{};
    struct Recorded {NativeInputEmission e;bool boundary;};std::vector<Recorded> out;
    bool fail=false;auto emit=[&](const NativeInputEmission&e,bool edge){if(fail)return false;out.push_back({e,edge});return true;};
    auto tick=[&](const EdgeControllerSample& sample,bool eligible=true,EdgeControllerPhysical physical={},bool conflict=false,std::optional<std::uint32_t> device=1795){d.tick(sample,eligible,physical,conflict,device,t,emit);t+=4ms;};
    tick(all);check(out.size()==4,"USB four independent down frames");
    for(std::size_t i=0;i<4;++i){auto e=out[i].e;check(e.idCode==static_cast<int>(kEdgeControllerButtons[i])&&e.deviceType==2&&e.deviceId==1795&&e.userEvent.empty()&&e.status==0&&e.value==1&&out[i].boundary,"raw gamepad identity and metadata");}
    tick(all);check(out.size()==8&&out[4].e.heldDownSecs>0&&!out[4].boundary,"USB held updates below 15ms");
    auto single=all;single.held[1]=false;tick(single);check(out.size()==12&&out[9].e.value==0&&out[9].e.idCode==0x40,"USB independent Dpad up");
    // Opposite hat cancels synthetic down immediately, same-button overlap defers up.
    single.held[1]=true;single.serial[1]=5;tick(single);tick(single,true,{},true);
    check(out[out.size()-3].e.idCode==0x40&&out[out.size()-3].e.value==0,"opposite physical direction releases mapped Down");
    auto n=out.size();tick(single,true,{true,false,false,false});
    for(std::size_t i=n;i<out.size();++i)check(out[i].e.idCode!=0x1000,"physical same button takes priority without synthetic up");
    n=out.size();tick(single);check(out[n].e.idCode==0x1000&&out[n].e.value==0,"deferred cleanup once physical neutral");
    n=out.size();tick(single);for(std::size_t i=n;i<out.size();++i)check(out[i].e.idCode!=0x1000&&out[i].e.idCode!=0x40,"blocked mapping cannot rearm automatically");
    // Failed release must be retried on the following tick.
    fail=true;tick(none,false);n=out.size();fail=false;tick(none,false);check(out.size()==n+2,"release retry for remaining L3/Square");
    n=out.size();tick(none,false);check(out.size()==n,"no duplicate cleanup");
    EdgeUsbControllerDispatch missing;missing.tick(all,true,{},false,std::nullopt,t,emit);n=out.size();missing.tick(all,true,{},false,1795,t+1ms,emit);check(out.size()==n,"missing device requires fresh press");
    auto fresh=all;fresh.serial={11,12,13,14};missing.tick(fresh,true,{},false,1795,t+2ms,emit);check(out.size()==n+4,"new press after device learned");
    missing.stop({},emit);check(out.size()==n+8,"USB shutdown releases active targets");
    std::cout<<"PASS: Phase 4 bindings, mailbox, focus/stale cancellation, BT physical merge, USB raw event identity, cadence, conflicts and cleanup\n";
}
