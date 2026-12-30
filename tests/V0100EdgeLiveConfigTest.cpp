#include <StarfieldDualSense/EdgeUsbNativeMerge.h>
#include <StarfieldDualSense/SettingsService.h>
#include <StarfieldDualSense/EdgeEditorDraft.h>
#include <StarfieldDualSense/EdgePcPresentationFrame.h>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <filesystem>
using namespace sds;
using namespace std::chrono_literals;
void check(bool ok,const char* why) {if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
int main(){
    constexpr auto id="Sample.ToggleFocus";
    auto& registry=edgeCompanionActions();
    const auto mod=loadConfig(R"(EdgeMappingsEnabled=true
EdgeRightBack="Mod.Sample.ToggleFocus"
EdgeLeftBack="Mod.Example.Focus"
)").edgeMappings;
    const auto code=mod.bindings[3].targets[0].code;
    check(!mod.invalidMask && !registry.lookup(id) && registry.menu().empty() && edgeBindingValid(mod.bindings[3]),
        "startup load before companion registration, no phantom menu entry");
    const auto duplicate=loadConfig(R"(EdgeMappingsEnabled=true
EdgeLeftFn="Mod.Sample.ToggleFocus+Keyboard.A"
EdgeRightBack="Mod.Sample.ToggleFocus"
EdgeRightFn="Native.Map"
)").edgeMappings;
    check(duplicate.invalidMask==9 && !duplicate.bindings[0].count && !duplicate.bindings[3].count &&
        duplicate.bindings[1].count==1,"conflicting IDs disabled atomically without breaking unrelated assignments");
    auto invalidMod=mod.bindings;invalidMod[0]=invalidMod[3];
    check(!EdgeMappingEngine::valid(invalidMod),"duplicate action never enters runtime");
    check(!edgeParseBinding("\"Mod.Sample.ToggleFocus+Mod.Sample.ToggleFocus\"") &&
        !edgeParseBinding("\"Mod.Sample.ToggleFocus+Native.Map\"") &&
        !edgeParseTarget("Mod.Bad") && !edgeParseTarget("Mod.Bad.ID.Here"),"invalid mod tokens, duplicates and semantic conflicts");
    check(registry.registerAction("Example.Focus","Example","Focus") &&
        registry.registerAction(id,"Sample","Toggle Focus") &&
        registry.registerAction(id,"Sample","Toggle Focus") &&
        registry.lookup(id)==code && registry.menu().size()==2,"registration order and repeat-safe lookup");
    check(!registry.registerAction(id,"Other","Other") && !registry.registerAction(id,"Sample","Other") &&
        !registry.registerAction(nullptr,"Invalid","Null") && !registry.registerAction("Bad.Name","Bad","#label"),
        "no conflicting registration or malformed labels");
    for(auto transport:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        EdgeNativeActionMailbox box; EdgeMappingSession session; EdgeTransitionBatch ignored;
        box.initializeBindings(mod.effectiveBindings());box.setMixedBlocked(false);
        check(box.companionMapped(code) && session.configure(mod.bindings,ignored),"mapped companion active");
        auto now=EdgeNativeActionMailbox::Clock::time_point{};
        const auto active=edgePhase3TransportBit(transport);
        auto report=[&](std::uint8_t held) {
            now+=5ms;
            auto gate=box.mixedGate();
            check(box.publishMixedReport(transport,TouchState{},session.report(held,!gate.blocked,now),now,gate,1u),"publish companion sample");
        };
        auto take=[&](){return box.takeCompanion(code,active,now);};
        report(kEdgeRightBack);check(!take(),"already held at connect blocked");
        report(0);report(kEdgeRightBack);check(take() && !take(),"exactly one consumed press");
        report(kEdgeRightBack);report(0);check(!take() && !box.take(transport,true,now),"no repeat or native event");
        report(kEdgeRightBack|kEdgeLeftBack);check(take() && box.takeCompanion(registry.lookup("Example.Focus"),active,now),"separate actions");
        report(0);report(kEdgeRightBack);check(!box.takeCompanion(code,active==1?2:1,now) && !take(),"wrong transport consumes without delivery");
        report(0);report(kEdgeRightBack);now+=151ms;check(!take(),"expired request");
        report(0);report(kEdgeRightBack);box.cancel(transport);check(!take(),"disconnect clears pending");
        report(0);report(kEdgeRightBack);box.setMixedBlocked(true);box.setMixedBlocked(false);check(!take(),"Alt and focus clear pending");
        report(0);report(kEdgeRightBack);check(box.requestBindings({}) && !take(),"hot remap clears pending");
        const auto pending=box.mappingSnapshot().pending;box.acknowledgeGameNeutral(pending);
        check(box.completeRemap(pending).has_value() && !box.companionMapped(code),"disable removes active mapping");
    }
    std::cout<<"PASS: companion registration, IDs, duplicate rejection, USB and Bluetooth gating\n";
    const auto padBindings=loadConfig(R"(EdgeMappingsEnabled=true
EdgeLeftFn="Mod.Pad.Inspect"
EdgeRightFn="Mod.Pad.Tuner"
EdgeLeftBack="Mod.Pad.Private"
EdgeRightBack="Mod.Sample.ToggleFocus"
)").edgeMappings;
    check(!padBindings.invalidMask && registry.padProvider("Pad")==registry.capacity,"pad id dormant at startup");
    check(registry.registerAction("Pad.Tuner","Pad","Tuner",2) &&
          registry.registerAction("Pad.Inspect","Pad","Inspect",1) &&
          registry.registerAction("Pad.Private","Pad","Private",65536) &&
          registry.registerAction("Pad.Private","Pad","Private",65536) &&
          registry.registerAction("Pad.Left","Pad","Left",4) &&
          registry.registerAction("Pad.Right","Pad","Right",8) &&
          registry.registerAction("Second.Private","Second","Private",65536),"one-shot and held providers coexist");
    check(!registry.registerAction("Pad.Alias","Pad","Alias",1) &&
          !registry.registerAction("Pad.Mix","Pad","Mix",3) &&
          !registry.registerAction("Pad.Private","Pad","Private") &&
          !registry.registerAction("Pad.Cross","Pad","Cross",4096),"reject collisions, combined masks and gameplay face buttons");
    const auto pad=registry.padProvider("Pad"),second=registry.padProvider("Second");
    check(pad!=second && pad<registry.capacity && second<registry.capacity,"provider isolation");
    for(auto transport:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        EdgeNativeActionMailbox box; EdgeMappingSession session; EdgeTransitionBatch ignored;
        box.initializeBindings(padBindings.effectiveBindings());box.setMixedBlocked(false);
        check(session.configure(padBindings.bindings,ignored),"pad configured");
        auto now=EdgeNativeActionMailbox::Clock::time_point{}+1s;
        const auto active=edgePhase3TransportBit(transport);
        auto report=[&](std::uint8_t held,std::uint8_t hat=8) {
            now+=5ms; auto gate=box.mixedGate(); TouchState touch{};touch.dpad=hat;
            check(box.publishMixedReport(transport,touch,session.report(held,!gate.blocked,now),now,gate,1u),"pad HID");
        };
        auto poll=[&](){return box.pollPad(pad,active,now);};
        auto buttons=[&](){return box.controllerInput(transport,now).sample;};
        auto game=[&](){return edgeMergeUsbNativeButtons(0,buttons(),true);};
        report(0);box.setPadContext(transport,true);
        report(kEdgeLeftFn);check(!game() && !poll(),"no live consumer at press, no delayed action");
        report(0);report(kEdgeLeftFn);
        check(poll()==1 && game()==0x10 && edgeMergeBluetoothButtons(TouchState{.dpad=8},buttons()).dpad==0,
              "up reaches both the provider and game");
        check(!box.takeCompanion(registry.lookup("Pad.Inspect"),active,now),"hold cannot also be consumed as a tap");
        for(unsigned i=0;i<120;++i) {report(kEdgeLeftFn);check(poll()==1 && game()==0x10,"sustained hold");}
        report(kEdgeLeftFn|kEdgeRightFn);check(poll()==1,"first directional press wins");
        report(kEdgeRightFn);check(!poll() && !game(),"no queued direction");
        report(0);report(kEdgeRightFn|kEdgeLeftBack|kEdgeRightBack);
        check(poll()==65538 && game()==0x40 && box.takeCompanion(code,active,now) &&
              !box.takeCompanion(code,active,now) && !box.pollPad(second,active,now),"private + down + one-shot in same sample");
        report(kEdgeLeftBack);check(poll()==65536 && !game(),"private bit cannot jump or sprint in game");
        report(0);report(kEdgeRightFn);report(kEdgeRightFn,6);check(!poll() && !game(),"physical hat wins");
        report(kEdgeRightFn);check(!poll(),"no resurrection after physical conflict");
        report(0);report(kEdgeLeftFn);box.setPadContext(transport,false);check(!poll() && !game(),"menu cancels");
        // A safe menu may show controller prompts but must never receive a
        // synthetic D-pad direction or a private action. Exercise both paths.
        report(0);
        auto activity=[&](){return box.takeActivity(transport,true,now);};
        auto semantic=[&](std::uint64_t epoch=1u){
            return box.takeNativePresentation(transport,true,box.mixedGate().generation,epoch,now);
        };
        (void)activity();(void)semantic();
        for(auto key:{kEdgeLeftFn,kEdgeRightFn,kEdgeLeftBack}) {
            box.setPowerContext(transport,false,true);
            box.setPadContext(transport,false);
            report(key);
            check(activity() && !activity(),"menu companion press signals controller activity once");
            check(semantic()==(transport==ConnectionType::Usb) && !semantic(),"USB menu presentation once");
            check(!poll() && !game() && !box.take(transport,true,now),"presentation-only press has no gameplay");
            report(key);
            check(!activity() && !semantic() && !poll() && !game(),"held button does not steal prompts back");
            box.setPadContext(transport,true);
            report(key);report(0);
            check(!activity() && !semantic() && !poll() && !game(),"no activation or glyph replay on menu exit");
        }
        box.setPadContext(transport,false);
        report(kEdgeRightFn);
        check(!semantic(2u) && !semantic(),"new mouse input wins over stale USB request");
        (void)activity();report(0);
        box.setPowerContext(transport,false,false);
        report(kEdgeLeftFn);
        check(!activity() && !semantic() && !poll() && !game(),"blocked context stays silent");
        report(0);box.setPowerContext(transport,false,true);
        report(kEdgeLeftBack);
        box.setMixedBlocked(true);box.setMixedBlocked(false);
        check(!activity() && !semantic() && !poll(),"lost focus clears menu presentation");
        report(0);
        box.setPadContext(transport,false);
        report(0);report(kEdgeLeftFn);box.setPadContext(transport,true);check(!poll(),"menu-held input stays cancelled");
        report(0);report(kEdgeLeftFn);now+=201ms;report(kEdgeLeftFn);
        check(!game() && !poll() && !game(),"expired reader clears until release");
        report(0);report(kEdgeLeftFn);check(!box.pollPad(pad,0,now) && !game() && !poll(),"reader exit");
        report(0);report(kEdgeLeftFn);check(!box.pollPad(pad,active==1?2:1,now) && !game() && !poll(),"transport handoff");
        report(0);report(kEdgeLeftFn);box.cancel(transport);check(!poll() && !game(),"disconnect");
        report(0);box.setPadContext(transport,true);report(kEdgeLeftFn);check(poll()==1,"reconnected");
        box.setMixedBlocked(true);box.setMixedBlocked(false);check(!poll() && !game(),"Alt and focus cancel");
        report(0);box.setPadContext(transport,true);report(kEdgeRightFn);
        check(poll()==2 && box.requestBindings({}) && !game() && !poll(),"remap cancels live hold");
    }
    std::cout<<"PASS: provider holds, native D-pad, private masks, ownership and cancellation\n";
    const auto old=loadConfig("EdgeMappingsEnabled=true\nEdgeLeftFn=\"Native.Aim+Keyboard.RightCtrl+Mouse.MouseX2\"\nEdgeRightFn=\"Native.DataMenu\"\n").edgeMappings;
    const auto next=loadConfig("EdgeMappingsEnabled=true\nEdgeLeftFn=\"Keyboard.Z+Controller.Cross\"\nEdgeRightFn=\"Native.PhotoMode\"\n").edgeMappings;
    for(auto transport:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        EdgeNativeActionMailbox box; EdgeMappingSession session; EdgePcOutput output; EdgeCombatDispatch combat;
        box.initializeBindings(old.effectiveBindings()); box.setMixedBlocked(false);
        auto now=EdgeNativeActionMailbox::Clock::time_point{}; TouchState touch{};touch.dpad=8;
        std::uint64_t generation=0;
        const auto ctrl=*edgePcIndex(*edgeParseTarget("Keyboard.RightCtrl"));
        const auto x2=*edgePcIndex(*edgeParseTarget("Mouse.MouseX2"));
        const auto z=*edgePcIndex(*edgeParseTarget("Keyboard.Z"));
        std::array<bool,kEdgePcTargetCount> os{}; bool aim=false,failUp=false,failCombatUp=false;
        auto emit=[&](std::size_t i,bool down){if(!down && failUp)return false;check(os[i]!=down,"balanced OS ownership");os[i]=down;return true;};
        auto emitCombat=[&](const NativeInputEmission& f){bool down=f.edge==NativeInputEdge::Press;if(!down && failCombatUp)return false;aim=down;return true;};
        auto tick=[&]{const auto gate=box.mixedGate();const auto pc=box.pcInput(transport,now);const auto c=box.combatInput(transport,now);
            output.tick(pc.sample,pc.fresh&&!gate.blocked,edgePhase3TransportBit(transport),emit,[&](std::size_t i){return os[i];});
            combat.tick(c.sample,transport,c.fresh,c.physical,now,emitCombat);};
        auto report=[&](std::uint8_t held){now+=10ms;const auto m=box.mappingSnapshot();if(generation!=m.gate.generation){session.disconnect();EdgeTransitionBatch ignored;check(session.configure(m.bindings,ignored),"configure generation");generation=m.gate.generation;}
            const auto batch=session.report(held,!m.gate.blocked,now);check(box.publishMixedReport(transport,touch,batch,now,m.gate),"report accepted");tick();};
        report(0);report(kEdgeLeftFn);check(aim&&os[ctrl]&&os[x2],"old chord owned");
        report(kEdgeLeftFn|kEdgeRightFn);check(box.requestBindings(next.effectiveBindings()),"request live profile");
        auto m=box.mappingSnapshot();check(m.pending && m.gate.blocked && m.bindings==old.bindings,"pending not published");
        check(!box.take(transport,true,now),"old pending menu cancelled");
        check(!box.pcInput(transport,now).sample.held[ctrl]&&!box.combatInput(transport,now).sample.held[0],"old mailbox lanes cleared");
        box.setMixedBlocked(false);check(box.mixedGate().blocked,"worker cannot reopen pending gate");
        failUp=failCombatUp=true;tick();check(output.ownsAny()&&!combat.neutral(),"failed releases remain owned");
        check(!box.completeRemap(m.pending),"game ack required");
        failCombatUp=false;tick();check(combat.neutral()&&!aim,"native release retried");box.acknowledgeGameNeutral(m.pending);
        check(output.ownsAny(),"PC debt still pending");failUp=false;tick();check(!output.ownsAny(),"PC release retried");
        auto stale=m.gate;check(box.completeRemap(m.pending)==next.bindings,"new profile committed by neutral worker");
        check(box.mixedGate().blocked,"commit stays blocked until worker configures filter");
        EdgeTransitionBatch late{};late.add(*edgeParseTarget("Keyboard.RightCtrl"),true);
        check(!box.publishMixedReport(transport,touch,late,now,stale),"reject stale report");
        box.setMixedBlocked(false);report(kEdgeLeftFn|kEdgeRightFn);check(!output.ownsAny()&&!aim&&!box.take(transport,true,now),"held old buttons blocked after commit");
        report(0);report(kEdgeLeftFn);check(os[z]&&!os[ctrl]&&!os[x2]&&!aim,"new binding only");
        check(box.controllerInput(transport,now).sample.held[*edgeControllerIndex(static_cast<unsigned>(EdgeControllerButton::Cross))],"new mapped controller lane");
        report(0);report(kEdgeRightFn);const auto req=box.take(transport,true,now);check(req&&req->action==EdgeNativeAction::PhotoMode,"new native menu");report(0);
        check(box.requestBindings(old.bindings),"request A");auto a=box.mappingSnapshot().pending;box.acknowledgeGameNeutral(a);
        check(box.requestBindings(EdgeBindings{}),"superseding request B");auto b=box.mappingSnapshot().pending;check(a!=b&&!box.completeRemap(a)&&!box.completeRemap(b),"old ack cannot commit newer request");
        box.acknowledgeGameNeutral(b);check(box.completeRemap(b)==EdgeBindings{},"disable committed");box.setMixedBlocked(false);report(0);report(kEdgeButtonMask);check(!output.ownsAny()&&!aim&&!box.take(transport,true,now),"disabled inert");
    }
    // Drafts are independent of each other and of the saved config.
    const auto defaults=edgeSadDefaults();
    check(defaults.enabled && !defaults.invalidMask,"approved defaults enabled");
    check(edgeBindingText(defaults.bindings[0])=="Native.Inventory" && edgeBindingText(defaults.bindings[1])=="Native.Map" && edgeBindingText(defaults.bindings[2])=="Controller.Cross" && edgeBindingText(defaults.bindings[3])=="Controller.Square","approved default assignments");
    EdgeEditorDraft editor(defaults);
    check(!editor.dirty() && editor.candidate()==defaults,"initial draft matches defaults");
    editor.buttons[0]=EdgeButtonDraft::fromBinding(*edgeParseBinding("\"Native.Missions+Keyboard.F7\""));
    editor.buttons[3]=EdgeButtonDraft::fromBinding(*edgeParseBinding("\"Native.TogglePOV\""));
    check(editor.dirty(0)&&editor.dirty(3)&&!editor.dirty(1)&&editor.saved==defaults,"multi-button independent edits");
    check(!editor.buttons[3].canChoose(1,*edgeParseTarget("Native.Inventory")),"second native not selectable");
    check(!editor.buttons[0].canChoose(2,*edgeParseTarget("Keyboard.F7")),"duplicate not selectable");
    editor.buttons[3].targets[1]=edgeParseTarget("Native.Inventory");editor.buttons[3].categories[1]=4;
    check(editor.buttons[3].error()&&!editor.candidate(),"invalid hidden draft blocks entire transaction");
    editor.buttons[3].targets[1].reset();
    check(!editor.candidate(),"incomplete hidden draft blocks entire transaction");
    editor.buttons[3].categories[1]=0;
    check(editor.candidate()&&editor.candidate()->bindings[0]==editor.buttons[0].binding(),"all valid edits committed together");
    editor.enabled=false;check(editor.candidate()&&!editor.candidate()->enabled,"master staged with all edits");
    editor=EdgeEditorDraft(editor.saved);check(!editor.dirty()&&editor.candidate()==defaults,"discard all edits");
    // Fixed raw lane identities cannot be aliased by a change of configured keys.
    EdgePcPresentationFrame frame;EdgePcPresentationPresses presses;EdgePcPresentationFrame::RawLanes lanes{};
    const auto a=*edgePcIndex(*edgeParseTarget("Keyboard.A")), z=*edgePcIndex(*edgeParseTarget("Keyboard.Z"));
    std::array<std::uint64_t,kEdgePcTargetCount> serial{};serial[z]=20;lanes[a]=true;
    frame.noteRaw(EdgePcPresentationFrame::rawSelfKeyboard,lanes);auto f=frame.takeRaw();
    check(!presses.takeLanes(f.presses,serial,true),"old A packet cannot restore via new Z serial");
    lanes={};lanes[z]=true;frame.noteRaw(EdgePcPresentationFrame::rawSelfKeyboard,lanes);f=frame.takeRaw();
    check(presses.takeLanes(f.presses,serial,true)&&!presses.takeLanes(f.presses,serial,true),"exact new lane consumed once");
    check(frame.takeRaw().presses==EdgePcPresentationFrame::RawLanes{},"frame drains exact lanes");
    // Dedicated writer repairs root duplicates, leaves nested and unrelated text intact.
    const auto dir=std::filesystem::temp_directory_path()/"sad-v0100-edge-live-config-test";
    std::filesystem::create_directories(dir);const auto path=dir/"settings.toml";
    const std::string tail="[[CustomWeapons]]\r\nEditorID = \"Example\"\r\nEdgeLeftFn = \"NestedUnrelated\"\r\n";
    {std::ofstream out(path,std::ios::binary);out<<"\xEF\xBB\xBF" "TriggerStrength = 0.42 # keep\r\nEdgeMappingsEnabled = true\r\nEdgeLeftFn = \"Keyboard.A\" # preserve comment\r\nEdgeLeftFn = \"Keyboard.B\"\r\n"<<tail;}
    SettingsService svc(path);check(svc.load()&&svc.current().edgeMappings.invalidMask==1,"duplicate detected");
    check(svc.saveEdgeMappings(next)&&svc.current().edgeMappings==next,"save validated mapping");
    check(svc.reload()&&svc.current().edgeMappings==next,"reload exact mapping");
    auto read=[&]{std::ifstream in(path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(in)),{});};
    auto text=read();check(text.starts_with("\xEF\xBB\xBF")&&text.ends_with(tail)&&text.find("TriggerStrength = 0.42 # keep\r\n")!=std::string::npos&&text.find("# preserve comment")!=std::string::npos,"unrelated TOML and BOM preserved");
    check(text.find("Keyboard.B")==std::string::npos,"duplicate removed");
    auto invalid=next;invalid.bindings[0].targets[1]=invalid.bindings[0].targets[0];check(!svc.saveEdgeMappings(invalid)&&read()==text&&svc.current().edgeMappings==next,"invalid edit rejected transactionally");
    std::filesystem::create_directory(path.string()+".edge-tmp");check(!svc.saveEdgeMappings(old)&&read()==text&&svc.current().edgeMappings==next,"failed save leaves file and runtime config unchanged");
    check(std::filesystem::is_directory(path.string()+".edge-tmp"),"existing staging path not removed");
    std::filesystem::remove(path.string()+".edge-tmp");
    check(svc.saveEdgeMappings(EdgeMappingConfig{})&&svc.reload()&&svc.current().edgeMappings==EdgeMappingConfig{}&&read().ends_with(tail),"independent reset saved");
    check(svc.saveEdgeMappings(defaults)&&svc.reload()&&svc.current().edgeMappings==defaults&&read().ends_with(tail),"restore approved defaults preserves unrelated settings");
    std::filesystem::remove_all(dir);
    std::cout<<"PASS: live mapping barrier, stale reports, held inputs, superseding requests, stable raw lanes, root TOML transaction and reset on USB and BT\n";
}
