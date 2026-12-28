#include <StarfieldDualSense/EdgeNativeActionMailbox.h>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <utility>
using namespace sds;
using namespace std::chrono_literals;
using Event=std::pair<std::size_t,bool>;
void check(bool b,const char* msg){if(!b){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}}
int main(){
    EdgeMappingSession session; EdgeTransitionBatch ignored;
    check(session.configure(edgePhase5Bindings(),ignored),"combo bindings valid");
    EdgeNativeActionMailbox box; EdgePcOutput out;
    auto now=EdgeNativeActionMailbox::Clock::time_point{};
    auto path=ConnectionType::Usb; unsigned mask=1;
    std::array<bool,kEdgePcTargetCount> physical{};
    std::vector<Event> events;
    std::optional<Event> fail;
    auto emit=[&](std::size_t i,bool down){events.emplace_back(i,down);return !fail || *fail!=Event{i,down};};
    auto already=[&](std::size_t i){return physical[i];};
    auto tick=[&](bool eligible=true){auto sample=box.pcInput(path,now);out.tick(sample.sample,eligible&&sample.fresh,mask,emit,already);};
    auto report=[&](unsigned held){now+=1ms;box.publishReport(path,TouchState{},session.report(static_cast<std::uint8_t>(held),true,now),now);tick();};
    auto expect=[&](std::initializer_list<Event> expected,const char* msg){
        if(events!=std::vector<Event>(expected)){std::cerr<<msg<<": actual ";for(auto [i,d]:events)std::cerr<<kEdgePcNames[i]<<'='<<d<<' ';std::cerr<<'\n';check(false,msg);}events.clear();};
    auto ext=[&](std::size_t i,bool down){physical[i]=down;out.observe(i,down,0,false);};
    constexpr auto C=kEdgePcCtrl,S=kEdgePcShift;
    report(0);expect({},"baseline");
    report(0x10);expect({{C,true},{0,true}},"Ctrl F7 order");
    report(0x10);expect({},"held no duplicates");
    report(0x30);expect({{1,true}},"shared Ctrl acquired once");
    report(0x20);expect({{0,false}},"shared Ctrl stays held");
    report(0);expect({{1,false},{C,false}},"last owner releases Ctrl");
    report(0x40);expect({{S,true},{2,true}},"Shift right mouse order");
    report(0xC0);expect({{C,true},{3,true}},"shared Shift, additional Ctrl before fire");
    report(0x80);expect({{2,false}},"aim releases without fire or modifiers");
    report(0);expect({{3,false},{S,false},{C,false}},"reverse three-key release");
    report(0x80);expect({{C,true},{S,true},{3,true}},"three-key chord");
    report(0xC0);expect({{2,true}},"second mouse chord");
    report(0x40);expect({{3,false},{C,false}},"fire and Ctrl release while Shift aim remains");
    report(0);expect({{2,false},{S,false}},"aim release");
    // Simultaneous ownership transfer of Ctrl must not bounce it.
    report(0x10);expect({{C,true},{0,true}},"before transfer");
    report(0x20);expect({{0,false},{1,true}},"same report transfer");
    report(0);expect({{1,false},{C,false}},"transfer release");
    // Physical modifier first, then mapped modifier. Do not release physical.
    ext(S,true);report(0x40);expect({{2,true}},"pre-held physical Shift");
    report(0);expect({{2,false}},"no synthetic Shift release");
    ext(S,false);report(0x40);expect({{S,true},{2,true}},"synthetic Shift");
    ext(S,true);report(0);expect({{2,false}},"physical takeover of Shift");
    ext(S,false);tick();expect({},"physical release no duplicate");
    ext(C,true);report(0x80);expect({{S,true},{3,true}},"physical Ctrl first");
    ext(C,false);tick();expect({{C,true}},"restore mapped Ctrl after physical release");
    report(0);expect({{3,false},{S,false},{C,false}},"all owned lanes release");
    // Physical mouse already down: modifier is held but no duplicate mouse press.
    ext(2,true);report(0x40);expect({{S,true}},"physical mouse first");
    report(0);expect({{S,false}},"do not release physical mouse");ext(2,false);
    // A failed modifier cannot produce an unmodified action.
    fail=Event{C,true};report(0x80);expect({{C,true},{S,true}},"failed Ctrl blocks fire");
    fail.reset();tick();expect({{C,true},{3,true}},"retry modifier before fire");
    // Action release failure must not release the modifiers or start another action.
    fail=Event{3,false};report(0x10);expect({{3,false}},"failed fire UP blocks modifier release and new action");
    fail.reset();tick();expect({{3,false},{S,false},{0,true}},"clear release debt then F7, shared Ctrl retained");
    report(0);expect({{0,false},{C,false}},"F7 cleanup");
    // Failed modifier release holds earlier modifiers and blocks new downs.
    report(0x80);expect({{C,true},{S,true},{3,true}},"before Shift UP failure");
    fail=Event{S,false};report(0);expect({{3,false},{S,false}},"failed Shift UP retains Ctrl");
    fail.reset();tick();expect({{S,false},{C,false}},"retry reverse order");
    // Focus loss, held mapping blocked on regain, then fresh press.
    report(0x80);expect({{C,true},{S,true},{3,true}},"before focus loss");
    tick(false);expect({{3,false},{S,false},{C,false}},"focus loss neutral");
    tick();expect({},"regain held blocked");
    report(0x90);expect({},"new action sharing blocked modifier must not emit unmodified F7");
    report(0);expect({},"clear blocked combo");report(0x10);expect({{C,true},{0,true}},"fresh chord");
    // B4: Alt is observed before focus changes. The real ledger is made
    // ineligible on the next tick, including a quick press/release between polls.
    EdgePcFocusGuard guard;
    report(0);expect({{0,false},{C,false}},"clear prior chord");
    report(0x80);expect({{C,true},{S,true},{3,true}},"fire before Alt");
    guard.noteAltDown();check(guard.blocksDown(false),"latched Alt blocks down before poll");
    tick(!guard.takeBlocked(true));expect({{3,false},{S,false},{C,false}},"Alt preemptive release in foreground");
    tick(!guard.takeBlocked(true));expect({},"Alt held no restart");
    tick(!guard.takeBlocked(false));expect({},"Alt up held chord blocked");
    report(0);expect({},"release cancelled chord");
    report(0x80);expect({{C,true},{S,true},{3,true}},"fresh press after Alt");
    guard.noteAltDown();tick(!guard.takeBlocked(false));expect({{3,false},{S,false},{C,false}},"quick Alt tap cancels despite neutral poll");
    tick(!guard.takeBlocked(false));expect({},"quick Alt tap blocks old chord");
    report(0);expect({},"clear cancelled press");
    ext(S,true);report(0x80);expect({{C,true},{3,true}},"physical Shift preserved");
    guard.noteAltDown();tick(!guard.takeBlocked(true));expect({{3,false},{C,false}},"Alt releases only synthetic lanes");
    tick(!guard.takeBlocked(false));expect({},"physical Shift remains unowned");
    report(0);expect({},"neutral after guard");ext(S,false);
    report(0x10);expect({{C,true},{0,true}},"fresh chord after guard");
    now+=501ms;tick();expect({{0,false},{C,false}},"stale report releases chord");
    session.disconnect();box.cancel(path);path=ConnectionType::Bluetooth;mask=2;report(0);expect({},"BT baseline");
    report(0xC0);expect({{C,true},{S,true},{2,true},{3,true}},"BT simultaneous chords");
    box.cancel(path);tick();expect({{3,false},{2,false},{S,false},{C,false}},"BT disconnect reverse cleanup");
    check(!out.ownsAny(),"neutral all lanes");
    check(!box.takeActivity(path,true,now),"PC chord does not request native glyph policy");
    // Failed second modifier while the first is held: no unmodified action.
    report(0);expect({},"post disconnect baseline");
    session.disconnect();box.cancel(path);report(0);expect({},"fresh session baseline");
    fail=Event{S,true};report(0x80);expect({{C,true},{S,true}},"failed Shift blocks action");
    fail.reset();report(0);expect({{C,false}},"cancel partial chord without firing");
    check(!out.ownsAny(),"partial chord cleanup neutral");
    std::cout<<"PASS: modifier ordering, shared Ctrl/Shift, same-report transfer, physical overlap, failed modifier/action, release debt, focus/stale/disconnect, partial chord cleanup\n";
}
