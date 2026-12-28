#include <StarfieldDualSense/EdgeNativeActionMailbox.h>
#include <StarfieldDualSense/EdgeUsbNativeMerge.h>
#include <StarfieldDualSense/EdgeMappedButtonsApi.h>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace sds;
using namespace std::chrono_literals;
static void check(bool b,const char* msg){if(!b){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}}
using Event=std::pair<std::size_t,bool>;
int main(){
    constexpr auto C=kEdgePcCtrl,S=kEdgePcShift;
    for(auto path:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        EdgeNativeActionMailbox box;
        EdgeMappingSession session;
        EdgeTransitionBatch ignored;
        check(session.configure(edgePhase6Bindings(),ignored),"valid mixed profile");
        EdgePcOutput output;
        TouchState physical{};physical.dpad=8;
        std::array<bool,kEdgePcTargetCount> actual{};
        std::vector<Event> events;
        auto now=EdgeNativeActionMailbox::Clock::time_point{};
        auto generation=box.mixedGate().generation;
        auto emit=[&](std::size_t i,bool down){events.emplace_back(i,down);actual[i]=down;return true;};
        const auto mask=edgePhase3TransportBit(path);
        auto tick=[&]{auto in=box.pcInput(path,now);output.tick(in.sample,in.fresh&&!box.mixedGate().blocked,mask,emit,[&](std::size_t i){return actual[i];});};
        auto report=[&](std::uint8_t held){
            now+=1ms;const auto gate=box.mixedGate();
            if(generation!=gate.generation){session.disconnect();generation=gate.generation;}
            auto batch=session.report(held,!gate.blocked,now);
            check(box.publishMixedReport(path,physical,batch,now,gate),"accepted current generation");tick();
        };
        auto expect=[&](std::initializer_list<Event> expected,const char* msg){check(events==std::vector<Event>(expected),msg);events.clear();};
        auto controller=[&](unsigned expected){
            const auto in=box.controllerInput(path,now);unsigned bits=0;
            for(unsigned i=0;i<4;++i) if(in.sample.held[i]) bits|=1u<<i;
            check(bits==expected,"controller lane state");
            const auto bt=edgeMergeBluetoothButtons(physical,in.sample);
            const auto usb=edgeMergeUsbNativeButtons(0,in.sample,true);
            check(bt.triangle==bool(expected&1u)&&bt.l3==bool(expected&4u)&&bt.square==bool(expected&8u),"BT face/L3 merge");
            check((bt.dpad==4)==bool(expected&2u),"BT hat merge");
            unsigned native=0,api=0;constexpr unsigned apiBits[]={0x8000,2,0x40,0x4000};
            for(unsigned i=0;i<4;++i) if(expected&(1u<<i)){native|=static_cast<unsigned>(kEdgeControllerButtons[i]);api|=apiBits[i];}
            check(usb==native,"USB native merge");check(edgeMappedControllerButtonsV1(in)==api,"companion API");
        };
        report(kEdgeLeftFn);expect({},"startup gate closed");controller(0);
        box.setMixedBlocked(false);report(kEdgeLeftFn);expect({},"held startup blocked");controller(0);
        report(0);report(kEdgeLeftFn);expect({{C,true}},"mixed Ctrl Triangle");controller(1);
        report(kEdgeLeftFn|kEdgeRightFn);expect({{0,true}},"shared Ctrl and F7");controller(3);
        report(kEdgeRightFn);expect({},"shared Ctrl stays owned");controller(2);
        report(0);expect({{0,false},{C,false}},"last owner releases F7 and Ctrl");controller(0);
        report(kEdgeLeftBack);expect({{S,true}},"mixed Shift L3");controller(4);
        report(kEdgeLeftBack|kEdgeRightBack);expect({{2,true}},"shared Shift aim");controller(12);
        report(kEdgeRightBack);expect({},"Shift stays held");controller(8);
        const auto oldGate=box.mixedGate();
        const auto oldController=box.controllerInput(path,now);
        box.setMixedBlocked(true);tick();expect({{2,false},{S,false}},"Alt clears owned PC");controller(0);
        check(!box.mixedSnapshotCurrent(oldController.mixedGeneration),"old controller snapshot rejected");
        EdgeTransitionBatch stale;stale.add({EdgeTargetKind::Controller,static_cast<unsigned>(EdgeControllerButton::Square)},true);
        stale.add(kEdgePcTargets[2],true);
        check(!box.publishMixedReport(path,physical,stale,now,oldGate),"reject pre-Alt report");
        report(kEdgeRightBack);expect({},"Alt held");controller(0);
        box.setMixedBlocked(false);check(!box.mixedSnapshotCurrent(oldController.mixedGeneration),"pre-Alt controller snapshot cannot return");report(kEdgeRightBack);expect({},"held after Alt blocked");controller(0);
        report(0);report(kEdgeRightBack);expect({{S,true},{2,true}},"fresh press both outputs");controller(8);
        const auto preTap=box.mixedGate();box.setMixedBlocked(true);tick();expect({{2,false},{S,false}},"quick Alt cleanup");
        box.setMixedBlocked(false);check(!box.publishMixedReport(path,physical,stale,now,preTap),"reject report across quick Alt tap");
        report(kEdgeRightBack);expect({},"quick Alt fresh baseline");controller(0);
        report(0);actual[S]=true;output.external(S,true);report(kEdgeRightBack);expect({{2,true}},"physical Shift owned externally");controller(8);
        box.setMixedBlocked(true);tick();expect({{2,false}},"do not release physical Shift");controller(0);check(actual[S],"physical Shift still held");
        actual[S]=false;output.external(S,false);
        box.setMixedBlocked(false);report(0);report(kEdgeRightBack);expect({{S,true},{2,true}},"fresh after physical conflict");controller(8);
        physical.square=true;physical.dpad=0;
        report(kEdgeRightBack|kEdgeRightFn);expect({{C,true},{0,true}},"overlapping PC lanes");
        auto in=box.controllerInput(path,now);check(in.physical[3]&&in.dpadConflict,"physical conflicts retained");
        check(edgeMergeBluetoothButtons(physical,in.sample).dpad==0,"BT physical hat wins");
        check(edgeMergeUsbNativeButtons(0x10,in.sample,true)==0x8010,"USB physical hat wins");
        check(edgeMappedControllerButtonsV1(in)==0x4000,"API physical hat conflict");
        box.setMixedBlocked(true);tick();expect({{2,false},{0,false},{S,false},{C,false}},"cancel all lanes");
        in=box.controllerInput(path,now);check(in.physical[3]&&in.dpadConflict,"gate preserves physical snapshot");
        check(edgeMergeBluetoothButtons(physical,in.sample).square,"physical Square survives");
        check(edgeMergeUsbNativeButtons(0x8000,in.sample,true)==0x8000,"USB physical Square survives");
        physical.square=false;physical.dpad=8;
        box.setMixedBlocked(false);report(0);report(kEdgeRightBack);expect({{S,true},{2,true}},"before disconnect");controller(8);
        session.disconnect();box.cancel(path);tick();expect({{2,false},{S,false}},"disconnect PC cleanup");
        check(!box.controllerInput(path,now).fresh && !output.ownsAny(),"disconnect both paths neutral");
        report(kEdgeRightBack);expect({},"reconnect held blocked");controller(0);
        report(0);report(kEdgeRightBack);expect({{S,true},{2,true}},"after reconnect");controller(8);
        now+=501ms;tick();expect({{2,false},{S,false}},"stale PC cleanup");check(!box.controllerInput(path,now).fresh,"stale controller rejected");
        box.cancel(path);session.disconnect();report(kEdgeRightBack);expect({},"stale held blocked");controller(0);
        check(!box.pcInput(path==ConnectionType::Usb?ConnectionType::Bluetooth:ConnectionType::Usb,now).fresh,"transport isolation");
    }
    std::cout<<"PASS: mixed USB/BT mappings, shared modifiers, native merge/API, Alt generation race rejection, held rebaseline, physical ownership, reconnect and stale cleanup\n";
}
