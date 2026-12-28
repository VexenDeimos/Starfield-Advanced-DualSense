#include <StarfieldDualSense/EdgeNativeActionMailbox.h>
#include <StarfieldDualSense/NativeInputInjection.h>
#include <StarfieldDualSense/EdgeUsbNativeMerge.h>
#include <cstdlib>
#include <iostream>
using namespace sds;
using namespace std::chrono_literals;
static void check(bool value,const char* msg) {if(!value){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}}
int main(){
    EdgeMappingSession session; EdgeTransitionBatch out;
    check(session.configure(edgePhase3Bindings(),out),"configuration");
    EdgeNativeActionMailbox box;
    auto t=EdgeNativeActionMailbox::Clock::time_point{};
    auto report=[&](std::uint8_t mask,ConnectionType path,auto when){
        auto batch=session.report(mask,true,when);
        for(auto& event:batch) (void)box.publish(path,event,when);
        return batch.count;
    };
    const auto usb=ConnectionType::Usb, bt=ConnectionType::Bluetooth;
    check(report(0,usb,t)==0,"baseline");
    check(report(0x10,usb,t+1ms)==1,"inventory press");
    auto r=box.take(usb,true,t+2ms); check(r&&r->action==EdgeNativeAction::Inventory,"inventory dispatch");
    check(report(0x10,usb,t+3ms)==0,"hold no duplicate");
    check(!box.take(usb,true,t+4ms),"no repeat");
    report(0,usb,t+5ms); check(!box.take(usb,true,t+6ms),"release no action");
    report(0x20,usb,t+7ms); r=box.take(usb,true,t+8ms);check(r&&r->action==EdgeNativeAction::Map,"map dispatch");
    report(0xC0,usb,t+9ms);check(!box.take(usb,true,t+10ms),"combat not queued as menu");
    auto combat=box.combat(usb); check(combat.held[0]&&combat.held[1],"combat held state");
    check(box.takeActivity(usb,true,t+10ms),"combat activity independent of menu eligibility");
    report(0,usb,t+11ms);report(0x10,usb,t+12ms);box.cancel(usb);check(!box.take(usb,true,t+13ms),"disconnect/focus cancellation");
    report(0,usb,t+14ms);report(0x10,usb,t+15ms);check(!box.take(usb,false,t+16ms),"context gate");check(!box.take(usb,true,t+17ms),"no deferred activation");
    report(0,usb,t+18ms);report(0x10,usb,t+19ms);check(!box.take(bt,true,t+20ms),"transport mismatch");
    report(0,usb,t+21ms);report(0x10,usb,t+22ms);check(!box.take(usb,true,t+272ms),"expired request");
    report(0,bt,t+273ms);report(0x30,bt,t+274ms);r=box.take(bt,true,t+275ms);check(r&&r->action==EdgeNativeAction::Map,"latest press wins");
    report(0,bt,t+276ms);report(0x10,bt,t+277ms);box.cancel(usb);r=box.take(bt,true,t+278ms);check(r&&r->action==EdgeNativeAction::Inventory,"inactive transport cannot clear active request");
    report(0,bt,t+279ms);report(0x20,bt,t+280ms);box.clear();check(!box.take(bt,true,t+281ms),"shutdown clear");
    check(edgePhase3MenuAction(EdgeNativeAction::Inventory)==InputAction::OpenInventory,"semantic identity inventory");
    check(edgePhase3MenuAction(EdgeNativeAction::Map)==InputAction::OpenMap,"semantic identity map");
    check(!edgePhase3MenuAction(EdgeNativeAction::Aim)&&!edgePhase3MenuAction(EdgeNativeAction::Fire),"combat not a menu pulse");
    for(auto target:kEdgeNativeActions) {
        if(const auto action=edgePhase3MenuAction(target)) {
            const auto* def=nativeInputDefinitionForAction(*action);
            check(def && def->deviceType==2 && !def->userEvent.empty(),"expanded verified native menu definition");
            EdgeNativeActionMailbox expanded;
            for(auto transport:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
                check(expanded.publish(transport,{{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(target)},true},t),"expanded native request accepted");
                auto request=expanded.take(transport,true,t);
                check(request && request->action==target,"expanded native request delivered");
            }
        }
    }
    for (auto target: {EdgeNativeAction::Inventory,EdgeNativeAction::Map}) {
        const auto action=*edgePhase3MenuAction(target);
        const auto* def=nativeInputDefinitionForAction(action);
        check(def && def->deviceType==2 && def->userEvent==(target==EdgeNativeAction::Inventory?"QuickInventory":"QuickMap"),"verified native menu definition");
        NativeInputSequencer seq; check(seq.enqueue(action),"native pulse enqueue");
        for (int i=0;i<5;++i) {
            auto frame=seq.poll(t+15ms*i);
            check(frame && frame->deviceType==2 && frame->userEvent==def->userEvent,"gamepad semantic frame");
            check(frame->edge==(i==4?NativeInputEdge::Release:NativeInputEdge::Press),"native pulse edge order");
        }
        check(!seq.active(),"native pulse finished");
    }
    // B6: resolved event was observed but failed to cast. Use the native
    // controller state merge, preserving separate logical shoulder ownership.
    check(!edgePhase3MenuAction(EdgeNativeAction::UsePower),"no late semantic request");
    check(!nativeInputDefinitionForAction(InputAction::UsePower),"failed pulse retired");
    for(auto path:{usb,bt}) {
        EdgeNativeActionMailbox powerBox;
        EdgeMappingSession powerSession;
        EdgeBindings powerBindings{};
        const EdgeTarget power{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(EdgeNativeAction::UsePower)};
        const EdgeTarget l1{EdgeTargetKind::Controller,static_cast<std::uint32_t>(EdgeControllerButton::L1)};
        const EdgeTarget r1{EdgeTargetKind::Controller,static_cast<std::uint32_t>(EdgeControllerButton::R1)};
        powerBindings[0]={{power,kEdgePcTargets[kEdgePcCtrl]},2};
        powerBindings[1]={{l1},1};powerBindings[2]={{r1},1};powerBindings[3]={{power},1};
        EdgeTransitionBatch initial;
        check(powerSession.configure(powerBindings,initial),"power session configuration");
        powerBox.setMixedBlocked(false); auto powerGate=powerBox.mixedGate();
        const auto li=*edgeControllerIndex(l1.code),ri=*edgeControllerIndex(r1.code);
        const auto other=path==usb?bt:usb;
        auto powerReport=[&](std::uint8_t mask,auto now){
            check(powerBox.publishMixedReport(path,TouchState{},powerSession.report(mask,true,now),now,powerGate,9),"power HID report");
        };
        auto shoulders=[&](bool l,bool r,auto now){
            auto in=powerBox.controllerInput(path,now);
            check(in.sample.held[li]==l && in.sample.held[ri]==r,"shoulder ownership");
            auto otherIn=powerBox.controllerInput(other,now);
            check(!otherIn.sample.held[li] && !otherIn.sample.held[ri],"no cross-transport power");
            if(path==bt) {auto merged=edgeMergeBluetoothButtons({},in.sample);check(merged.l1==l && merged.r1==r,"BT game-facing merge");}
            else {auto merged=edgeMergeUsbNativeButtons(0,in.sample,true);check(merged==((l?0x0400u:0u)|(r?0x0800u:0u)),"USB game-facing merge");check((edgeMergeUsbNativeButtons(0x0800,in.sample,true)&0x0800)!=0,"physical R1 preserved");}
        };
        powerBox.setPowerContext(path,true,true);
        powerReport(0,t);powerReport(kEdgeLeftFn,t+1ms);shoulders(true,true,t+2ms);
        check(!powerBox.take(path,true,t+2ms),"no direct power queue");
        check(powerBox.takeActivity(path,true,t+2ms),"power presentation activity");
        check(powerBox.takeNativePresentation(path,true,powerGate.generation,9,t+2ms)==(path==usb),"USB power glyph request");
        check(powerBox.pcInput(path,t+2ms).sample.held[kEdgePcCtrl],"mixed PC lane remains independent");
        const auto serial=powerBox.controllerInput(path,t+2ms).sample.serial[li];
        powerReport(kEdgeLeftFn,t+100ms);shoulders(true,true,t+101ms);
        check(powerBox.controllerInput(path,t+101ms).sample.serial[li]==serial,"held no repeated acquisition");
        powerReport(kEdgeLeftFn|kEdgeRightFn,t+102ms);
        powerReport(kEdgeRightFn,t+103ms);shoulders(true,false,t+104ms);
        powerReport(kEdgeRightFn|kEdgeLeftFn,t+105ms);shoulders(true,true,t+106ms);
        powerReport(kEdgeLeftFn,t+107ms);shoulders(true,true,t+108ms);
        powerReport(kEdgeLeftFn|kEdgeRightBack,t+109ms);
        powerReport(kEdgeRightBack,t+110ms);shoulders(true,true,t+111ms);
        powerReport(0,t+112ms);shoulders(false,false,t+113ms);
        powerBox.setPowerContext(path,false,false);
        powerReport(kEdgeLeftFn,t+114ms);shoulders(false,false,t+115ms);
        powerBox.setPowerContext(path,true,true);powerReport(kEdgeLeftFn,t+116ms);shoulders(false,false,t+117ms);
        powerReport(0,t+118ms);powerReport(kEdgeLeftFn,t+119ms);shoulders(true,true,t+120ms);
        powerBox.setPowerContext(path,false,false);shoulders(false,false,t+121ms);
        powerBox.setPowerContext(path,true,true);powerReport(kEdgeLeftFn,t+122ms);shoulders(false,false,t+123ms);
        powerReport(0,t+124ms);powerReport(kEdgeLeftFn,t+125ms);shoulders(true,true,t+126ms);
        shoulders(false,false,t+626ms); // stale snapshot contributes no power
        powerBox.setMixedBlocked(true);shoulders(false,false,t+127ms);
        powerBox.setMixedBlocked(false);powerGate=powerBox.mixedGate();powerSession.disconnect();
        powerBox.setPowerContext(path,true,true);powerReport(0,t+128ms);powerReport(kEdgeLeftFn,t+129ms);shoulders(true,true,t+130ms);
        powerBox.cancel(path);shoulders(false,false,t+131ms);
        powerBox.setPowerContext(path,true,true);powerSession.disconnect();powerReport(0,t+132ms);powerReport(kEdgeLeftFn,t+133ms);
        check(powerBox.requestBindings(powerBindings),"live remap requests cancel power");shoulders(false,false,t+134ms);

        // B7: an isolated UsePower assignment restores presentation in a
        // visible menu without any cast, shoulder output, or deferred input.
        EdgeNativeActionMailbox menuBox; EdgeMappingSession menuSession;
        EdgeBindings menuBindings{}; menuBindings[3]={{power},1};
        check(menuSession.configure(menuBindings,initial),"menu power configuration");
        menuBox.setMixedBlocked(false); auto menuGate=menuBox.mixedGate();
        auto menuReport=[&](std::uint8_t mask,auto now,std::uint64_t epoch=9){
            check(menuBox.publishMixedReport(path,TouchState{},menuSession.report(mask,true,now),now,menuGate,epoch),"menu power report");
        };
        auto neutral=[&](auto now){
            auto in=menuBox.controllerInput(path,now);
            check(!in.sample.held[li] && !in.sample.held[ri],"no menu shoulder output");
            check(!menuBox.take(path,true,now),"no menu semantic cast");
        };
        menuBox.setPowerContext(path,false,true);
        menuReport(0,t);menuReport(kEdgeRightBack,t+1ms);neutral(t+2ms);
        check(menuBox.takeActivity(path,true,t+2ms),"menu power presentation activity");
        check(menuBox.takeNativePresentation(path,true,menuGate.generation,9,t+2ms)==(path==usb),"menu USB one-shot");
        check(!menuBox.takeActivity(path,true,t+3ms),"no repeated menu presentation");
        check(!menuBox.takeNativePresentation(path,true,menuGate.generation,9,t+3ms),"no repeated USB request");
        menuBox.setPowerContext(path,true,true);
        menuReport(kEdgeRightBack,t+4ms);neutral(t+5ms);
        menuReport(0,t+6ms);menuReport(kEdgeRightBack,t+7ms);
        auto in=menuBox.controllerInput(path,t+8ms);
        check(in.sample.held[li] && in.sample.held[ri],"fresh gameplay press casts normally");
        menuBox.setPowerContext(path,false,true);neutral(t+9ms);
        menuReport(0,t+10ms);menuBox.takeActivity(path,true,t+10ms);
        menuBox.takeNativePresentation(path,true,menuGate.generation,9,t+10ms);
        menuReport(kEdgeRightBack,t+11ms);neutral(t+12ms);
        check(!menuBox.takeNativePresentation(path,true,menuGate.generation,10,t+12ms),"external epoch veto");
        menuBox.takeActivity(path,true,t+12ms);
        menuReport(0,t+13ms);menuBox.setPowerContext(path,false,false);
        menuReport(kEdgeRightBack,t+14ms);neutral(t+15ms);
        check(!menuBox.takeActivity(path,true,t+15ms),"unsafe context no presentation");
        check(!menuBox.takeNativePresentation(path,true,menuGate.generation,9,t+15ms),"unsafe context no selector request");
        menuReport(0,t+16ms);menuBox.setPowerContext(path,false,true);
        menuReport(kEdgeRightBack,t+17ms);menuBox.setMixedBlocked(true);neutral(t+18ms);
        check(!menuBox.takeActivity(path,true,t+18ms),"cancellation removes menu activity");
        check(!menuBox.takeNativePresentation(path,true,menuGate.generation,9,t+18ms),"cancellation removes menu request");
    }
    // Actual report route: independent one-shot USB semantic presentation.
    // B10: exact USB merge ticket is the only authority to substitute.
    {
        EdgeNativeActionMailbox trial;EdgeMappingSession session;EdgeBindings bindings{};EdgeTransitionBatch initial{};
        bindings[3]={{EdgeTarget{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(EdgeNativeAction::PowerVoidForm)}},1};
        check(session.configure(bindings,initial),"trial mapping");trial.setMixedBlocked(false);auto gate=trial.mixedGate();
        auto reportTrial=[&](std::uint8_t mask,auto now){check(trial.publishMixedReport(usb,TouchState{},session.report(mask,true,now),now,gate,9),"trial report");};
        edgeSpecificPowerReady.store(false);trial.setPowerContext(usb,true,true);reportTrial(0,t);reportTrial(kEdgeRightBack,t+1ms);
        check(!trial.controllerInput(usb,t+2ms).specificSerial,"failed hook cannot arm");
        reportTrial(0,t+3ms);edgeSpecificPowerReady.store(true);reportTrial(kEdgeRightBack,t+4ms);
        auto in=trial.controllerInput(usb,t+5ms);check(in.specificSerial && !in.sample.held[9] && !in.sample.held[10],"trial isolated from ordinary shoulder sample");
        check(!trial.claimSpecificPower(1281,t+5ms),"report alone is not cast authority");
        check(trial.markSpecificPowerMerged(in.specificSerial,in.mixedGeneration,1281,t+5ms),"exact native merge arms ticket");
        check(!trial.claimSpecificPower(1282,t+5ms),"other device cannot claim");
        // Game handler executes on value=0, after HID release and neutral merge.
        reportTrial(kEdgeRightBack,t+100ms);
        check(trial.markSpecificPowerMerged(in.specificSerial,in.mixedGeneration,1281,t+101ms),"held chord refreshed");
        reportTrial(kEdgeRightBack,t+300ms);
        check(trial.markSpecificPowerMerged(in.specificSerial,in.mixedGeneration,1281,t+301ms),"long hold does not create premature release");
        reportTrial(0,t+302ms);
        check(!trial.controllerInput(usb,t+303ms).specificSerial,"released chord neutral");
        trial.noteUsbOrdinaryPowerState(1281,0);
        auto claim=trial.claimSpecificPower(1281,t+310ms);check(claim && claim->allowed && claim->action==EdgeNativeAction::PowerVoidForm,"genuine release one-shot claim");
        check(trial.specificClaimCurrent(*claim,t+311ms),"release claim remains current during ownership lookup");
        auto repeated=trial.claimSpecificPower(1281,t+312ms);check(repeated && !repeated->allowed,"repeat rejected, no fallback");
        trial.noteUsbOrdinaryPowerState(1281,0xC00);
        check(!trial.claimSpecificPower(1281,t+313ms),"fresh ordinary chord passes through");
        reportTrial(kEdgeRightBack,t+320ms);in=trial.controllerInput(usb,t+321ms);check(trial.markSpecificPowerMerged(in.specificSerial,in.mixedGeneration,1281,t+321ms),"fresh press ticket");
        reportTrial(0,t+322ms);trial.noteUsbOrdinaryPowerState(1281,0);
        trial.setPowerContext(usb,false,true);trial.setPowerContext(usb,true,true);
        auto cancelled=trial.claimSpecificPower(1281,t+323ms);check(cancelled && !cancelled->allowed,"menu cancels released ticket permanently");
        check(!trial.controllerInput(usb,t+324ms).specificSerial,"no deferred cast");
        trial.noteUsbOrdinaryPowerState(1281,0xC00);
        reportTrial(kEdgeRightBack,t+330ms);in=trial.controllerInput(usb,t+331ms);check(trial.markSpecificPowerMerged(in.specificSerial,in.mixedGeneration,1281,t+331ms),"second ticket");
        reportTrial(0,t+332ms);trial.noteUsbOrdinaryPowerState(1281,0);
        trial.setMixedBlocked(true);cancelled=trial.claimSpecificPower(1281,t+333ms);check(cancelled && !cancelled->allowed,"gate tombstone after release");
        // BT must require its own producer ticket; a HID report alone is not authority.
        EdgeNativeActionMailbox other;EdgeMappingSession otherSession;
        check(otherSession.configure(bindings,initial),"BT trial configuration");other.setMixedBlocked(false);auto otherGate=other.mixedGate();
        other.setPowerContext(bt,true,true);
        check(other.publishMixedReport(bt,TouchState{},otherSession.report(0,true,t),t,otherGate,9),"BT baseline");
        check(other.publishMixedReport(bt,TouchState{},otherSession.report(kEdgeRightBack,true,t+1ms),t+1ms,otherGate,9),"BT power press");
        auto bi=other.controllerInput(bt,t+2ms);
        check(bi.specificSerial && !bi.sample.held[9] && other.takeActivity(bt,true,t+2ms),"BT specific request separate from ordinary shoulders");
        check(!other.claimSpecificPower(0,t+2ms,bt),"BT report alone cannot cast");
        check(!other.markSpecificPowerMerged(bi.specificSerial,bi.mixedGeneration,1281,t+2ms,bt),"BT rejects nonzero identity");
        check(!other.markSpecificPowerMerged(bi.specificSerial,bi.mixedGeneration,0,t+2ms,usb),"USB rejects zero identity");
        check(other.markSpecificPowerMerged(bi.specificSerial,bi.mixedGeneration,0,t+2ms,bt),"BT producer arms zero-ID ticket");
        check(!other.claimSpecificPower(1281,t+2ms,usb),"BT ticket not visible to USB");
        check(other.publishMixedReport(bt,TouchState{},otherSession.report(0,true,t+3ms),t+3ms,otherGate,9),"BT release report");
        other.notePowerState(bt,0,0);
        auto bc=other.claimSpecificPower(0,t+4ms,bt);
        check(bc && bc->allowed && bc->transport==bt && bc->action==EdgeNativeAction::PowerVoidForm,"BT release selects correct power");
        check(other.specificClaimCurrent(*bc,t+5ms),"BT feedback claim current");
        other.setPowerContext(usb,true,true);
        check(!other.specificClaimCurrent(*bc,t+6ms),"transport handoff revokes BT claim");
        EdgeNativeActionMailbox conflicts;EdgeMappingSession conflictSession;
        check(conflictSession.configure(bindings,initial),"conflict session");conflicts.setMixedBlocked(false);auto cg=conflicts.mixedGate();conflicts.setPowerContext(usb,true,true);
        auto conflictReport=[&](std::uint8_t mask,TouchState state,auto now){check(conflicts.publishMixedReport(usb,state,conflictSession.report(mask,true,now),now,cg,9),"conflict report");};
        conflictReport(0,TouchState{},t);conflictReport(kEdgeRightBack,TouchState{},t+1ms);auto ci=conflicts.controllerInput(usb,t+2ms);
        check(conflicts.markSpecificPowerMerged(ci.specificSerial,ci.mixedGeneration,1281,t+2ms),"conflict ticket");
        TouchState physical{};physical.l1=true;conflictReport(kEdgeRightBack,physical,t+3ms);conflictReport(kEdgeRightBack,TouchState{},t+4ms);
        auto veto=conflicts.claimSpecificPower(1281,t+5ms);check(veto && !veto->allowed && !conflicts.controllerInput(usb,t+5ms).specificSerial,"physical conflict cancels until fresh press");
        conflicts.noteUsbOrdinaryPowerState(1281,0);conflicts.noteUsbOrdinaryPowerState(1281,0xC00);
        conflictReport(0,TouchState{},t+6ms);conflictReport(kEdgeRightBack,TouchState{},t+7ms);ci=conflicts.controllerInput(usb,t+8ms);
        check(conflicts.markSpecificPowerMerged(ci.specificSerial,ci.mixedGeneration,1281,t+8ms),"expiry ticket");
        conflictReport(0,TouchState{},t+9ms);conflicts.noteUsbOrdinaryPowerState(1281,0);
        auto stale=conflicts.claimSpecificPower(1281,t+259ms);check(stale && !stale->allowed,"expired ticket fails closed");
        // A released authorization must survive a genuine neutral poll, but
        // cannot survive disconnect, a stale report gap, or physical conflict.
        auto resetTrial=[&](auto base){
            conflicts.clear(); conflictSession.disconnect(); conflicts.setPowerContext(usb,true,true);
            conflictReport(0,TouchState{},base);conflictReport(kEdgeRightBack,TouchState{},base+1ms);
            auto input=conflicts.controllerInput(usb,base+2ms);
            check(conflicts.markSpecificPowerMerged(input.specificSerial,input.mixedGeneration,1281,base+2ms),"fresh release test ticket");
        };
        resetTrial(t+300ms);conflictReport(0,TouchState{},t+303ms);
        auto early=conflicts.claimSpecificPower(1281,t+304ms);check(early&&!early->allowed,"no claim before neutral native poll");
        resetTrial(t+400ms);conflictReport(0,TouchState{},t+403ms);conflicts.noteUsbOrdinaryPowerState(1281,0);
        conflicts.cancel(usb);conflicts.setPowerContext(usb,true,true);conflictReport(0,TouchState{},t+404ms);
        auto disconnected=conflicts.claimSpecificPower(1281,t+405ms);check(disconnected&&!disconnected->allowed,"disconnect revokes released ticket");
        resetTrial(t+500ms);conflictReport(0,TouchState{},t+503ms);conflicts.noteUsbOrdinaryPowerState(1281,0);
        conflictReport(0,physical,t+504ms);conflictReport(0,TouchState{},t+505ms);
        auto physicalVeto=conflicts.claimSpecificPower(1281,t+506ms);check(physicalVeto&&!physicalVeto->allowed,"physical conflict after release revokes ticket");
        resetTrial(t+600ms);conflictReport(0,TouchState{},t+1103ms);conflicts.noteUsbOrdinaryPowerState(1281,0);
        auto gap=conflicts.claimSpecificPower(1281,t+1104ms);check(gap&&!gap->allowed,"stale synthetic up is not genuine release");
        resetTrial(t+1200ms);conflictReport(0,TouchState{},t+1203ms);conflicts.noteUsbOrdinaryPowerState(1281,0);
        conflictReport(kEdgeRightBack,TouchState{},t+1204ms);
        check(!conflicts.controllerInput(usb,t+1205ms).specificSerial,"new press cannot overwrite pending release");
        auto pending=conflicts.claimSpecificPower(1281,t+1206ms);check(pending&&pending->allowed,"pending genuine release preserved");
        conflicts.setPowerContext(usb,false,true);check(!conflicts.specificClaimCurrent(*pending,t+1207ms),"context recheck revokes in-flight claim");
        edgeSpecificPowerReady.store(false);
    }
    // B14: test real report ordering and native neutral/claim handshake,
    // including a mixed ordinary UsePower assignment. No delayed promotion.
    for(auto testPath:{usb,bt}) {
        struct Fixture {
            EdgeNativeActionMailbox box;
            EdgeMappingSession session;
            EdgeNativeActionMailbox::MixedGate gate;
            EdgeNativeActionMailbox::Clock::time_point t=EdgeNativeActionMailbox::Clock::now();
            EdgeBindings bindings{};
            ConnectionType path;
            unsigned device;
            Fixture(ConnectionType p,bool shared=false):path(p),device(p==ConnectionType::Usb?1281u:0u) {
                auto native=[](EdgeNativeAction a){return EdgeTarget{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(a)};};
                bindings[0]={{native(EdgeNativeAction::PowerVoidForm)},1};
                bindings[1]={{native(shared?EdgeNativeAction::PowerVoidForm:EdgeNativeAction::PowerAntiGravityField),kEdgePcTargets[kEdgePcCtrl]},2};
                bindings[2]={{native(EdgeNativeAction::UsePower)},1};
                bindings[3]={{native(EdgeNativeAction::PowerPersonalAtmosphere)},1};
                EdgeTransitionBatch initial;
                check(session.configure(bindings,initial),"B14 configuration");
                edgeSpecificPowerReady.store(true);
                box.setMixedBlocked(false);gate=box.mixedGate();
                box.setPowerContext(path,true,true);report(0,0);
            }
            void report(std::uint8_t mask,int ms,TouchState physical={}) {
                auto now=t+std::chrono::milliseconds(ms);
                check(box.publishMixedReport(path,physical,session.report(mask,true,now),now,gate,9),"B14 report");
            }
            auto input(int ms) {return box.controllerInput(path,t+std::chrono::milliseconds(ms));}
            void merge(int ms) {auto in=input(ms);check(in.specificSerial && box.markSpecificPowerMerged(in.specificSerial,in.mixedGeneration,device,t+std::chrono::milliseconds(ms),path),"B14 native merge");}
            void neutral() {box.notePowerState(path,device,0);}
            auto claim(int ms) {return box.claimSpecificPower(device,t+std::chrono::milliseconds(ms),path);}
            void expectClaim(EdgeNativeAction action,int ms) {auto c=claim(ms);check(c&&c->allowed&&c->action==action,"B14 exact first-press selection");}
            void expectIdle(int ms) {auto in=input(ms);check(!in.specificSerial&&!in.sample.held[9]&&!in.sample.held[10],"B14 no queued power or shoulder ownership");}
        };
        constexpr auto a=kEdgeLeftFn,b=kEdgeRightFn,u=kEdgeLeftBack,d=kEdgeRightBack;
        const auto ignoredBefore=edgePowerArbitrationIgnored.load();
        {
            Fixture f(testPath);f.report(a|b,1);f.merge(2);
            check(f.box.pcInput(testPath,f.t+2ms).sample.held[kEdgePcCtrl],"B14 ignored power leaves mixed PC target independent");
            f.report(b,3);f.expectIdle(4);f.neutral();f.expectClaim(EdgeNativeAction::PowerVoidForm,5);
            f.report(b,300);f.expectIdle(301);f.report(0,302);f.report(b,303);f.merge(304);
            f.report(0,305);f.neutral();f.expectClaim(EdgeNativeAction::PowerAntiGravityField,306);
        }
        {
            Fixture f(testPath);f.report(b,1);f.merge(2);f.report(a|b,3);f.report(b,4);f.merge(5);
            f.report(0,6);f.neutral();f.expectClaim(EdgeNativeAction::PowerAntiGravityField,7);
            auto again=f.claim(8);check(again&&!again->allowed,"B14 duplicate callback does not fall back");
        }
        {
            Fixture f(testPath);f.report(a,1);f.merge(2);f.report(b,3);f.expectIdle(4);f.neutral();
            f.expectClaim(EdgeNativeAction::PowerVoidForm,5);f.report(b,300);f.expectIdle(301);
        }
        {
            Fixture f(testPath);f.report(a,1);f.report(b,2);f.expectIdle(3);
            check(!f.claim(3),"B14 no cast authority if first chord never reached native poll");
            f.report(0,4);f.report(b,5);f.merge(6);f.report(0,7);f.neutral();
            f.expectClaim(EdgeNativeAction::PowerAntiGravityField,8);
        }
        {
            Fixture f(testPath);f.report(a,1);f.merge(2);f.report(0,3);f.neutral();
            f.report(u,4);f.expectIdle(5);f.expectClaim(EdgeNativeAction::PowerVoidForm,6);
            f.report(0,7);f.report(d,8);f.expectIdle(9);f.report(0,10);
            f.report(u,11);f.expectIdle(12);f.report(0,13); // claimed ticket retains its feedback lease
            f.report(u,254);auto in=f.input(255);check(in.sample.held[9]&&in.sample.held[10]&&!in.specificSerial,"B14 ordinary mapped power after lease");
            f.box.notePowerState(testPath,f.device,0xC00);check(!f.claim(256),"B14 ordinary native chord passes through after neutral");
            f.report(0,257);f.expectIdle(258);
        }
        {
            Fixture f(testPath);f.report(u,1);auto in=f.input(2);check(in.sample.held[9]&&in.sample.held[10],"B14 ordinary mapped chord first");
            f.report(a|u,3);f.report(a,4);f.expectIdle(5);
            check(f.input(5).specificTicketPresent,"B14 ordinary release requests native neutral observation");
            f.report(0,6);f.report(d,7);f.expectIdle(8);f.report(0,9);
            f.report(b,255);f.expectIdle(256); // no native neutral yet, even though lease expired
            f.neutral();f.report(b,257);f.expectIdle(258);f.report(0,259);
            f.report(b,260);f.merge(261);f.report(0,262);f.neutral();f.expectClaim(EdgeNativeAction::PowerAntiGravityField,263);
        }
        {
            Fixture f(testPath);f.report(a,1);f.merge(2);f.report(a|u,3);f.merge(4);
            f.report(u,5);f.expectIdle(6);f.neutral();f.expectClaim(EdgeNativeAction::PowerVoidForm,7);
            f.report(u,300);f.expectIdle(301); // never promote held ordinary loser
            f.report(0,302);f.report(u,303);check(f.input(304).sample.held[9],"B14 fresh ordinary press accepted");
        }
        {
            Fixture f(testPath);f.report(a,1);f.merge(2);f.report(0,3); // pending native neutral
            f.report(b,300);f.expectIdle(301);f.neutral();f.report(b,302);f.expectIdle(303);
            f.report(0,304);f.report(b,305);f.merge(306);f.report(0,307);f.neutral();
            f.expectClaim(EdgeNativeAction::PowerAntiGravityField,308);
        }
        {
            Fixture f(testPath);f.report(a|u,1);f.merge(2);f.report(0,3);f.neutral();
            f.expectClaim(EdgeNativeAction::PowerVoidForm,4); // same-report tie, slot order
        }
        {
            Fixture f(testPath,true);f.report(a|b,1);f.merge(2);f.report(b,3);f.merge(4);
            f.report(0,5);f.neutral();f.expectClaim(EdgeNativeAction::PowerVoidForm,6);
            auto again=f.claim(7);check(again&&!again->allowed,"B14 shared target coalesced, one cast");
        }
        {
            Fixture f(testPath);f.report(a,1);f.merge(2);f.report(a|b,3);
            f.box.setPowerContext(testPath,false,true);f.expectIdle(4);f.neutral();
            auto cancelled=f.claim(5);check(cancelled&&!cancelled->allowed,"B14 menu invalidates active request");
            f.report(u,6);check(f.box.takeActivity(testPath,true,f.t+7ms),"B14 safe-menu UsePower presentation survives cancellation");
            f.box.setPowerContext(testPath,true,true);f.report(u,8);f.expectIdle(9);
            f.report(0,10);f.report(d,11);f.merge(12);f.report(0,13);f.neutral();
            f.expectClaim(EdgeNativeAction::PowerPersonalAtmosphere,14);
        }
        {
            Fixture f(testPath);f.report(a,1);f.merge(2);f.report(a|b,3);f.box.cancel(testPath);f.session.disconnect();
            f.box.setPowerContext(testPath,true,true);f.report(0,4);if(testPath==usb) f.device=1282;f.neutral();
            f.report(d,5);f.merge(6);f.report(0,7);f.neutral();f.expectClaim(EdgeNativeAction::PowerPersonalAtmosphere,8);
        }
        {
            Fixture f(testPath);f.report(a,1);f.merge(2);
            f.box.cancelPowerTicket(testPath); // failed/partial producer publish
            f.expectIdle(3);f.report(0,4);f.neutral();
            auto failed=f.claim(5);check(failed&&!failed->allowed,"B15 failed producer cannot select or fall back");
            f.report(b,6);f.merge(7);f.report(0,8);f.neutral();
            f.expectClaim(EdgeNativeAction::PowerAntiGravityField,9);
        }
        check(edgePowerArbitrationIgnored.load()>ignoredBefore,"B14 suppression counter records ignored requests");
        edgeSpecificPowerReady.store(false);
        std::cout<<"PASS: B15 transport power arbitration, same-report handoff, native drain, no promotion, ordinary/specific crossover, shared target, lifecycle\n";
    }
    EdgeNativeActionMailbox glyph;
    glyph.setMixedBlocked(false);
    auto gate=glyph.mixedGate();
    TouchState input{};
    EdgeTransitionBatch native{};
    native.add({EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(EdgeNativeAction::Missions)},true);
    auto send=[&](auto when,auto epoch,ConnectionType path=ConnectionType::Usb) {
        check(glyph.publishMixedReport(path,input,native,when,gate,epoch),"native glyph report");
    };
    send(t,7);
    check(glyph.takeNativePresentation(usb,true,gate.generation,7,t+1ms),"fresh native USB press");
    check(!glyph.takeNativePresentation(usb,true,gate.generation,7,t+2ms),"one shot consumed");
    send(t+3ms,7);
    check(!glyph.takeNativePresentation(usb,true,gate.generation,8,t+4ms),"new external input veto");
    check(!glyph.takeNativePresentation(usb,true,gate.generation,7,t+5ms),"no retry after veto");
    send(t+6ms,8);
    check(!glyph.takeNativePresentation(usb,false,gate.generation,8,t+7ms),"context veto");
    send(t+8ms,8);
    check(!glyph.takeNativePresentation(usb,true,gate.generation,8,t+259ms),"expired request");
    send(t+260ms,8); glyph.cancel(usb);
    check(!glyph.takeNativePresentation(usb,true,gate.generation,8,t+261ms),"disconnect clears request");
    send(t+262ms,8); glyph.setMixedBlocked(true); glyph.setMixedBlocked(false); gate=glyph.mixedGate();
    check(!glyph.takeNativePresentation(usb,true,gate.generation,8,t+263ms),"generation reset clears request");
    send(t+264ms,8,bt);
    check(!glyph.takeNativePresentation(bt,true,gate.generation,8,t+265ms),"BT unchanged");
    check(!glyph.takeNativePresentation(usb,true,gate.generation,8,t+265ms),"no cross-transport request");
    std::cout<<"PASS: native menu mapping, press-only dispatch, combat/menu isolation, expiry, focus/context/transport gating, cancellation\n";
}
