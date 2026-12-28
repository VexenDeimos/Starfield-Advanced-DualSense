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
