#include <StarfieldDualSense/Config.h>
#include <StarfieldDualSense/EdgePcPresentationFrame.h>
#include <StarfieldDualSense/EdgeMappedButtonsApi.h>
#include <StarfieldDualSense/EdgeUsbNativeMerge.h>
#include <StarfieldDualSense/SettingsService.h>
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <vector>
using namespace sds;
using namespace std::chrono_literals;
static void check(bool ok,const char* what) {if(!ok){std::cerr<<"FAIL "<<what<<'\n';std::exit(1);} }
int main(){
    constexpr std::string_view profile=R"(EdgeMappingsEnabled = true
EdgeLeftFn = "Keyboard.LeftCtrl+Keyboard.Tab"
EdgeRightFn = "Keyboard.LeftCtrl+Keyboard.F7+Controller.DpadDown"
EdgeLeftBack = "Keyboard.LeftShift+Mouse.MouseRight"
EdgeRightBack = "Keyboard.LeftShift+Mouse.MouseRight+Controller.Square"
)";
    auto c=loadConfig(profile);
    check(c.edgeMappings.enabled && !c.edgeMappings.invalidMask,"valid profile");
    check(c.edgeMappings.effectiveBindings()==edgePhase7Bindings(),"exact B6 equivalence");
    check(loadConfig("").edgeMappings.effectiveBindings()==EdgeBindings{},"missing keys inert");
    check(loadConfig("EdgeLeftFn=\"Native.Inventory\"").edgeMappings.effectiveBindings()==EdgeBindings{},"missing enable inert");
    check(loadConfig("EdgeMappingsEnabled=false\nEdgeLeftFn=\"Native.Inventory\"").edgeMappings.effectiveBindings()==EdgeBindings{},"disabled inert");
    auto bad=loadConfig("EdgeMappingsEnabled=true\nEdgeLeftFn=\"Keyboard.Tab+Keyboard.Nope\"\nEdgeRightFn=\"Controller.Square\"\nEdgeLeftBack=\"Native.Aim+Native.Fire\"\nEdgeRightBack=\"Keyboard.F7+Keyboard.F7\"");
    check(bad.edgeMappings.invalidMask==13 && bad.edgeMappings.bindings[1].count==1,"invalid binding isolated");
    check(bad.edgeMappings.bindings[0].count==0 && bad.edgeMappings.bindings[2].count==0 && bad.edgeMappings.bindings[3].count==0,"no partial output");
    check(loadConfig("EdgeMappingsEnabled=true\nEdgeMappingsEnabled=true\nEdgeLeftFn=\"Native.Aim\"").edgeMappings.effectiveBindings()==EdgeBindings{},"duplicate master fail closed");
    check(loadConfig("EdgeMappingsEnabled=1\nEdgeLeftFn=\"Native.Aim\"").edgeMappings.invalidMask==16,"bad master rejected");
    check(loadConfig("EdgeLeftFn=\"Native.Aim\"\nEdgeLeftFn=\"Native.Fire\"").edgeMappings.invalidMask==1,"duplicate mapping rejected");
    check(loadConfig("[[CustomWeapons]]\nEdgeMappingsEnabled=true\nEdgeLeftFn=\"Native.Fire\"").edgeMappings.effectiveBindings()==EdgeBindings{},"ignore nested keys");
    check(loadConfig("\xEF\xBB\xBF" "EdgeMappingsEnabled = true\r\nEdgeLeftFn = 'Controller.L3' # comment\r\n").edgeMappings.bindings[0].count==1,"BOM CRLF quotes and comments");
    for(auto invalid:{"\"Keyboard.Tab+\"","\"+Keyboard.Tab\"","\"Keyboard.Tab++Mouse.MouseLeft\"","\"Keyboard.Tab+Keyboard.F7+Keyboard.LeftCtrl+Keyboard.LeftShift\"","\"Controller.Create\"","\"Keyboard.MouseRight\"","\"Native.Fire+Native.Aim\"","Keyboard.Tab","\"Keyboard.Tab'"}) check(!edgeParseBinding(invalid),"reject malformed or unsupported target");
    for(auto blank:{"\"None\"","\"\"","'None'"}) check(edgeParseBinding(blank)==EdgeBinding{},"unassigned");
    for(auto name:{"Keyboard.F7","Keyboard.Tab","Keyboard.LeftCtrl","Keyboard.LeftShift","Mouse.MouseRight","Mouse.MouseLeft","Controller.Triangle","Controller.DpadDown","Controller.L3","Controller.Square","Native.Inventory","Native.Map","Native.Aim","Native.Fire"}) check(edgeParseTarget(name).has_value(),"catalog target");
    // All catalog names resolve to unique targets and all configured targets
    // have a distinct raw-press evidence slot, including high indices.
    for(std::size_t i=0;i<kEdgePcTargetCount;++i) {
        const auto target=kEdgePcTargets[i];
        const auto prefix=target.kind==EdgeTargetKind::Keyboard?"Keyboard.":"Mouse.";
        check(edgeParseTarget(std::string(prefix)+kEdgePcNames[i])==target,"PC catalog roundtrip");
        check(edgePcIndex(target)==i,"unique PC lane");
        EdgePcOutput ledger;EdgePcSample sample{};std::array<bool,kEdgePcTargetCount> state{};
        auto emit=[&](std::size_t n,bool down){check(n==i,"exact output lane");state[n]=down;return true;};
        auto physical=[&](std::size_t n){return state[n];};
        ledger.tick(sample,true,1,emit,physical);
        sample.held[i]=true;sample.serial[i]=1;
        ledger.tick(sample,true,1,emit,physical);check(state[i] && ledger.owns(i),"expanded PC output down");
        ledger.tick(sample,false,1,emit,physical);check(!state[i]&&!ledger.ownsAny(),"expanded PC output cancel");
    }
    check(!edgeParseTarget("Keyboard.LeftAlt")&&!edgeParseTarget("Keyboard.LeftWin"),"system guards reserved");
    check(!edgeParseBinding("\"Controller.DpadLeft+Controller.DpadRight\""),"conflicting hat chord rejected");
    for(std::size_t i=0;i<kEdgeControllerCount;++i) {
        const auto code=static_cast<std::uint32_t>(kEdgeControllerButtons[i]);
        check(edgeParseTarget(std::string("Controller.")+edgeControllerName(code))==EdgeTarget{EdgeTargetKind::Controller,code},"controller roundtrip");
        EdgeControllerSample sample{};sample.held[i]=true;
        check(edgeMergeUsbNativeButtons(0,sample,true)==code,"native bit");
        const auto merged=edgeMergeBluetoothButtons(TouchState{},sample);
        check(edgePhysicalConflicts(merged)[i],"BT digital target");
        EdgeNativeActionMailbox::ControllerInput in{};in.fresh=true;in.sample=sample;
        check(edgeMappedControllerButtonsV1(in)==kEdgeControllerXInput[i],"V1 digital target");
        if(edgeControllerDpad(i)) {
            TouchState physical{};physical.dpad=1;
            check(edgeMergeBluetoothButtons(physical,sample).dpad==1,"physical hat wins");
            check((edgeMergeUsbNativeButtons(0x30,sample,true)&0xF0)==0x30,"USB physical hat wins");
        }
    }
    EdgeControllerSample hats{};hats.held[1]=hats.held[6]=true;
    check(edgeMergeUsbNativeButtons(0,hats,true)==0x40 && edgeMergeBluetoothButtons(TouchState{},hats).dpad==4,"deterministic synthetic hat arbitration");
    for(auto action:kEdgeNativeActions) {
        check(edgeParseTarget(std::string("Native.")+edgeNativeActionName(action))==EdgeTarget{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(action)},"native catalog roundtrip");
        if(action==EdgeNativeAction::Aim || action==EdgeNativeAction::Fire || action==EdgeNativeAction::UsePower) check(!edgePhase3MenuAction(action),"held action not a menu pulse");
        else check(edgePhase3MenuAction(action).has_value(),"native action routes");
    }
    const auto powerBinding=edgeParseBinding("\"Native.UsePower+Keyboard.RightCtrl\"");
    check(powerBinding && edgeBindingText(*powerBinding)=="Native.UsePower+Keyboard.RightCtrl","power mixed canonical roundtrip");
    check(!edgeParseBinding("\"Native.UsePower+Native.Powers\""),"two native actions rejected");
    check(!edgeParseBinding("\"Native.UsePower+Native.UsePower\""),"duplicate power rejected");
    for(auto a:kEdgeSpecificPowerActions) {
        const auto name=std::string("Power.")+edgeNativeActionName(a);
        const auto b=edgeParseBinding("\""+name+"\"");
        check(b && edgeBindingText(*b)==name && !edgePhase3MenuAction(a),"specific power catalog roundtrip");
        check(!edgeParseBinding("\""+name+"+Native.UsePower\""),"native/power conflict");
    }
    check(!edgeParseBinding("\"Power.Unknown\""),"unknown power rejected");
    EdgeBindings maxProfile{};
    for(std::size_t i=0;i<4;++i) {
        maxProfile[i].count=3;
        for(std::size_t j=0;j<3;++j) maxProfile[i].targets[j]=kEdgePcTargets[kEdgePcTargetCount-12+i*3+j];
    }
    const auto slots=edgePcPressSlots(maxProfile);
    std::array<std::uint64_t,kEdgePcTargetCount> serial{};EdgePcPresentationPresses presses;
    std::uint32_t evidence=0;
    for(std::size_t i=kEdgePcTargetCount-12;i<kEdgePcTargetCount;++i) {
        const auto bit=EdgePcPresentationFrame::pressBit(slots[i]);
        check(bit && !(evidence&bit),"12 distinct expanded evidence slots");evidence|=bit;serial[i]=i+1;
        check(presses.take(bit,serial,true,slots),"expanded fresh raw press");
        check(!presses.take(bit,serial,true,slots),"expanded repeats cannot restore");
    }
    check(!EdgePcPresentationFrame::pressBit(kEdgePcNoPressSlot),"unassigned lane cannot restore");
    check(!presses.take(evidence,serial,true,slots),"all evidence consumed");
    // Right-side modifier must precede extended key and release after it.
    const auto rightCtrl=*edgePcIndex(*edgeParseTarget("Keyboard.RightCtrl"));
    const auto arrow=*edgePcIndex(*edgeParseTarget("Keyboard.Up"));
    EdgePcOutput chord;EdgePcSample cs{};std::vector<std::pair<std::size_t,bool>> events;
    auto emit=[&](std::size_t i,bool down){events.emplace_back(i,down);return true;};
    auto notDown=[](std::size_t){return false;};
    chord.tick(cs,true,1,emit,notDown);cs.held[rightCtrl]=cs.held[arrow]=true;cs.serial[rightCtrl]=1;cs.serial[arrow]=2;
    chord.tick(cs,true,1,emit,notDown);chord.tick({},false,1,emit,notDown);
    check(events==std::vector<std::pair<std::size_t,bool>>{{rightCtrl,true},{arrow,true},{arrow,false},{rightCtrl,false}},"expanded modifier ordering");
    // Actual shared ownership route for configured bindings, both transports.
    for(auto t:{ConnectionType::Usb,ConnectionType::Bluetooth}){
        EdgeMappingSession session; EdgeTransitionBatch ignored; EdgeNativeActionMailbox box; TouchState input{};input.dpad=8;
        check(session.configure(c.edgeMappings.effectiveBindings(),ignored),"configure startup profile");
        box.setMixedBlocked(false);auto now=EdgeNativeActionMailbox::Clock::time_point{};
        auto report=[&](uint8_t buttons){now+=1ms;auto gate=box.mixedGate();auto batch=session.report(buttons,!gate.blocked,now);check(box.publishMixedReport(t,input,batch,now,gate),"publish mapping");};
        report(0);report(kEdgeLeftFn);check(box.pcInput(t,now).sample.held[kEdgePcCtrl],"configured Ctrl down");
        report(kEdgeLeftFn|kEdgeRightFn);check(box.controllerInput(t,now).sample.held[1],"configured DpadDown");
        report(kEdgeRightFn);check(box.pcInput(t,now).sample.held[kEdgePcCtrl],"shared Ctrl stays down");
        report(0);check(!box.pcInput(t,now).sample.held[kEdgePcCtrl],"configured release");
        auto native=loadConfig("EdgeMappingsEnabled=true\nEdgeLeftFn=\"Native.Inventory\"\nEdgeRightFn=\"Native.Map\"\nEdgeLeftBack=\"Native.Aim\"\nEdgeRightBack=\"Native.Fire\"");
        check(session.configure(native.edgeMappings.effectiveBindings(),ignored),"native config");
        report(0);report(kEdgeLeftFn);auto request=box.take(t,true,now);check(request && request->action==EdgeNativeAction::Inventory,"native inventory");
        report(0);report(kEdgeRightFn);request=box.take(t,true,now);check(request && request->action==EdgeNativeAction::Map,"native map");
        report(0);report(kEdgeLeftBack);check(box.combatInput(t,now).sample.held[0],"native aim");
        report(kEdgeLeftBack|kEdgeRightBack);check(box.combatInput(t,now).sample.held[1],"native fire");
        box.setMixedBlocked(true);check(!box.combatInput(t,now).sample.held[0] && !box.combatInput(t,now).sample.held[1],"gate cancels native hold");
    }
    // Mixed semantic configuration uses the same validated ownership engine,
    // coherent HID mailbox, PC ledger and game-thread combat dispatcher.
    constexpr std::string_view mixedProfile=R"(EdgeMappingsEnabled = true
EdgeLeftFn = "Native.DataMenu+Keyboard.RightCtrl"
EdgeRightFn = "Mouse.MouseX1+Native.PhotoMode"
EdgeLeftBack = "Native.Aim+Keyboard.RightCtrl+Mouse.MouseX2"
EdgeRightBack = "Controller.L3+Native.Aim+Keyboard.RightCtrl"
)";
    const auto mixed=loadConfig(mixedProfile).edgeMappings;
    check(mixed.enabled && !mixed.invalidMask,"mixed native startup profile");
    check(mixed.bindings[0].count==2 && mixed.bindings[1].count==2 && mixed.bindings[2].count==3 && mixed.bindings[3].count==3,"mixed target counts");
    for(auto action:kEdgeNativeActions) {
        auto name=std::string("Native.")+edgeNativeActionName(action);
        for(const auto& chord:{"\""+name+"+Keyboard.RightCtrl+Mouse.MouseX2\"", "\"Controller.L3+"+name+"+Keyboard.RightCtrl\""}) {
            const auto binding=edgeParseBinding(chord);
            check(binding && binding->count==3,"every native action supports mixed target types");
        }
    }
    for(auto invalid:{"\"Native.Aim+Native.Fire\"","\"Native.Map+Native.Missions+Keyboard.Tab\"","\"Native.Aim+Native.Aim\"","\"Native.Aim+Keyboard.Tab+Keyboard.Tab\"","\"Native.Aim+Controller.DpadUp+Controller.DpadDown\"","\"Native.Aim+Keyboard.Tab+Mouse.MouseX2+Controller.L3\""})
        check(!edgeParseBinding(invalid),"mixed invalid chord rejected entirely");
    const auto invalidMixed=loadConfig(R"(EdgeMappingsEnabled=true
EdgeLeftFn="Native.Missions+Native.Map"
EdgeRightFn="Keyboard.NoSuchKey+Controller.Cross"
EdgeLeftBack="None"
EdgeRightBack="Native.TogglePOV"
)").edgeMappings;
    check(invalidMixed.invalidMask==3 && invalidMixed.effectiveBindings()[0].count==0 && invalidMixed.effectiveBindings()[1].count==0 && invalidMixed.effectiveBindings()[2].count==0 && invalidMixed.effectiveBindings()[3].count==1,"invalid mixed binding isolated");
    auto disabled=mixed;disabled.enabled=false;
    check(disabled.effectiveBindings()==EdgeBindings{},"disabled mixed profile inert");
    for(auto transport:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        EdgeMappingSession session;EdgeNativeActionMailbox box;EdgeTransitionBatch ignored;
        EdgePcOutput output;EdgeCombatDispatch combat;
        TouchState physical{};physical.dpad=8;
        const auto ctrl=*edgePcIndex(*edgeParseTarget("Keyboard.RightCtrl"));
        const auto x1=*edgePcIndex(*edgeParseTarget("Mouse.MouseX1"));
        const auto x2=*edgePcIndex(*edgeParseTarget("Mouse.MouseX2"));
        const auto l3=*edgeControllerIndex(static_cast<unsigned>(EdgeControllerButton::L3));
        auto now=EdgeNativeActionMailbox::Clock::time_point{};
        std::array<bool,kEdgePcTargetCount> pc{};
        std::array<bool,2> combatHeld{};
        unsigned aimDown=0,aimUp=0,fireDown=0,fireUp=0;
        auto emitPc=[&](std::size_t i,bool down){check(pc[i]!=down,"balanced PC transition");pc[i]=down;return true;};
        auto emitCombat=[&](const NativeInputEmission& frame){
            const auto lane=frame.userEvent=="SecondaryAttack"?0u:1u;
            check(frame.deviceType==2 && frame.deviceId==(transport==ConnectionType::Usb?1281u:0u),"combat semantic transport");
            const bool down=frame.edge==NativeInputEdge::Press;
            if(combatHeld[lane]!=down) {
                if(lane==0) {if(down) ++aimDown;else ++aimUp;}
                else {if(down) ++fireDown;else ++fireUp;}
            }
            combatHeld[lane]=down;return true;
        };
        auto tick=[&] {
            const auto gate=box.mixedGate();const auto p=box.pcInput(transport,now);const auto c=box.combatInput(transport,now);
            output.tick(p.sample,p.fresh&&!gate.blocked,edgePhase3TransportBit(transport),emitPc,[&](std::size_t i){return pc[i];});
            combat.tick(c.sample,transport,c.fresh&&!gate.blocked,c.physical,now,emitCombat);
        };
        check(session.configure(mixed.effectiveBindings(),ignored),"mixed native session configure");
        box.setMixedBlocked(false);auto generation=box.mixedGate().generation;
        auto report=[&](std::uint8_t held){
            now+=1ms;const auto gate=box.mixedGate();
            if(generation!=gate.generation){session.disconnect();generation=gate.generation;}
            const auto batch=session.report(held,!gate.blocked,now);
            check(box.publishMixedReport(transport,physical,batch,now,gate,7),"mixed native report");tick();
        };
        auto noMenu=[&]{check(!box.take(transport,true,now),"no repeated menu request");};
        auto takeMenu=[&](EdgeNativeAction a){const auto r=box.take(transport,true,now);check(r && r->action==a,"mixed semantic menu request");};
        auto neutral=[&]{check(!output.ownsAny()&&!combatHeld[0]&&!combatHeld[1]&&!box.controllerInput(transport,now).sample.held[l3],"all three paths neutral");};
        report(0);report(kEdgeLeftFn);check(pc[ctrl],"Data Menu plus Ctrl");takeMenu(EdgeNativeAction::DataMenu);
        check(box.takeNativePresentation(transport,true,generation,7,now)==(transport==ConnectionType::Usb),"mixed semantic presentation USB only");
        check(!box.takeNativePresentation(transport,true,generation,7,now),"native presentation consumed once");
        report(kEdgeLeftFn);noMenu();report(0);neutral();
        report(kEdgeRightFn);check(pc[x1],"Photo Mode plus X1");takeMenu(EdgeNativeAction::PhotoMode);report(0);noMenu();neutral();
        report(kEdgeLeftBack);check(combatHeld[0]&&pc[ctrl]&&pc[x2]&&aimDown==1,"held native aim and PC outputs");
        report(kEdgeLeftBack|kEdgeRightBack);check(box.controllerInput(transport,now).sample.held[l3]&&combatHeld[0]&&aimDown==1,"shared native aim and controller output");
        report(kEdgeRightBack);check(combatHeld[0]&&pc[ctrl]&&!pc[x2]&&aimUp==0,"shared native and PC ownership transfer");
        report(0);neutral();check(aimUp==1,"last owner releases native aim");
        report(kEdgeLeftBack|kEdgeRightBack);
        const auto old=box.mixedGate();box.setMixedBlocked(true);tick();neutral();
        EdgeTransitionBatch stale{};stale.add(*edgeParseTarget("Native.Aim"),true);
        check(!box.publishMixedReport(transport,physical,stale,now,old,7),"stale generation cannot restore native aim");
        report(kEdgeLeftBack|kEdgeRightBack);box.setMixedBlocked(false);report(kEdgeLeftBack|kEdgeRightBack);neutral();
        report(0);report(kEdgeLeftBack);check(combatHeld[0]&&pc[x2],"fresh press after Alt");
        session.disconnect();box.cancel(transport);tick();neutral();
        report(kEdgeLeftBack);neutral();report(0);report(kEdgeLeftBack);check(combatHeld[0],"fresh press after reconnect");
        now+=501ms;tick();check(!output.ownsAny()&&!combatHeld[0],"stale report releases native and PC");
        session.disconnect();box.cancel(transport);neutral();
        // Same mixed route with a different held native target (Fire).
        auto fireProfile=mixed.effectiveBindings();fireProfile[2]=*edgeParseBinding("\"Native.Fire+Mouse.MouseX2+Controller.L3\"");
        check(session.configure(fireProfile,ignored),"mixed Fire config");report(0);report(kEdgeLeftBack);
        check(combatHeld[1]&&pc[x2]&&box.controllerInput(transport,now).sample.held[l3],"native Fire plus mouse and pad");
        report(0);neutral();check(fireDown==1&&fireUp==1&&aimDown==aimUp,"balanced mixed combat transitions");
        auto povProfile=mixed.effectiveBindings();povProfile[3]=*edgeParseBinding("\"Native.TogglePOV+Controller.L3\"");
        check(session.configure(povProfile,ignored),"mixed POV config");report(0);report(kEdgeRightBack);
        check(box.controllerInput(transport,now).sample.held[l3],"mixed POV controller held");takeMenu(EdgeNativeAction::TogglePOV);report(0);neutral();
        report(kEdgeLeftFn);check(pc[ctrl]&&!box.take(transport,false,now),"ineligible native action discarded, independent PC lane stays held");
        noMenu();report(0);neutral();
        report(kEdgeLeftFn);box.setMixedBlocked(true);tick();neutral();noMenu();
        check(!box.takeNativePresentation(transport,true,generation,7,now),"cancellation clears pending mixed presentation");
        box.setMixedBlocked(false);
        check(session.configure(disabled.effectiveBindings(),ignored),"disabled config");report(0);report(kEdgeButtonMask);neutral();noMenu();
        check(session.configure(invalidMixed.effectiveBindings(),ignored),"isolated invalid config");report(0);report(kEdgeLeftFn|kEdgeRightFn|kEdgeLeftBack);neutral();noMenu();
        report(kEdgeRightBack);takeMenu(EdgeNativeAction::TogglePOV);report(0);neutral();
    }
    const auto path=std::filesystem::temp_directory_path()/"sad-phase8-config-roundtrip.toml";
    {std::ofstream f(path);f<<mixedProfile<<"# preserve custom Edge assignments\nTriggerStrength = 0.5\n";}
    SettingsService service(path);check(service.load(),"settings load");check(service.setFloat("TriggerStrength",0.7F),"unrelated setting");check(service.save(),"settings save");check(service.reload(),"settings reload");check(service.current().edgeMappings==mixed,"unrelated settings save preserves profile");
    service.resetToDefaults();check(service.current().edgeMappings==mixed,"menu reset leaves startup mappings alone");check(service.save() && service.reload() && service.current().edgeMappings==mixed,"reset save preserves profile");
    {std::ifstream f(path);std::string persisted((std::istreambuf_iterator<char>(f)),{});check(persisted.find(mixedProfile)!=std::string::npos && persisted.find("# preserve custom Edge assignments")!=std::string::npos,"mixed profile text and comment preserved");}
    std::filesystem::remove(path);
    std::cout<<"PASS: default-off, exact B6 profile, strict validation, transport routing, mixed native/PC/controller ownership and cancellation, settings roundtrip\n";
}
