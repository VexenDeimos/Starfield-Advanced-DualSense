#include <StarfieldDualSense/EdgeNativeActionMailbox.h>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <utility>
using namespace sds;
using namespace std::chrono_literals;
void check(bool value,const char* msg) { if(!value) { std::cerr<<"FAIL: "<<msg<<'\n'; std::exit(1); } }
int main() {
    EdgeMappingSession session; EdgeTransitionBatch ignored;
    check(session.configure(edgePhase5SingleBindings(),ignored),"test profile");
    EdgeNativeActionMailbox box;
    EdgePcOutput output;
    const auto t=EdgeNativeActionMailbox::Clock::time_point{};
    unsigned elapsed=0;
    std::vector<std::pair<std::size_t,bool>> events;
    bool failRelease=false,failDown=false;
    auto emit=[&](std::size_t i,bool down){events.emplace_back(i,down);return down?!failDown:!failRelease;};
    std::array<bool,kEdgePcTargetCount> async{};
    auto already=[&](std::size_t i){return async[i];};
    auto tick=[&](bool eligible=true,unsigned mask=1){
        auto sample=box.pcInput(mask==2?ConnectionType::Bluetooth:ConnectionType::Usb,t+std::chrono::milliseconds(elapsed));
        output.tick(sample.sample,eligible && sample.fresh,mask,emit,already);
    };
    auto report=[&](unsigned held,ConnectionType path=ConnectionType::Usb){
        const auto now=t+std::chrono::milliseconds(++elapsed);
        box.publishReport(path,TouchState{},session.report(static_cast<std::uint8_t>(held),true,now),now);
    };
    auto expect=[&](std::initializer_list<std::pair<std::size_t,bool>> wanted,const char* msg){check(events==std::vector(wanted),msg);events.clear();};
    report(0);tick();expect({},"baseline");
    for(std::size_t i=0;i<4;++i){
        report(0x10u<<i);tick();expect({{i,true}},"individual down");
        report(0x10u<<i);tick();expect({},"hold no duplicate");
        report(0);tick();expect({{i,false}},"individual up");
    }
    report(0xC0);tick();expect({{2,true},{3,true}},"simultaneous aim/fire");
    report(0x80);tick();expect({{2,false}},"release one lane");
    report(0);tick();expect({{3,false}},"release last lane");
    async[2]=true;output.external(2,true);report(0x40);tick();expect({},"physical held first, no duplicate down");
    report(0);tick();expect({},"mapped release never releases physical owner");
    report(0x40);tick();expect({},"physical still held");
    async[2]=false;output.external(2,false);tick();expect({{2,true}},"take ownership after physical up");
    async[2]=true;output.external(2,true);report(0);tick();expect({},"physical down during mapped hold transfers ownership");
    async[2]=false;output.external(2,false);tick();expect({},"no extra up on physical release");
    async[0]=true;report(0x10);tick();expect({},"preexisting OS down conservatively skipped");
    async[0]=false;tick();expect({{0,true}},"retry after async up");
    tick(false);expect({{0,false}},"focus loss releases");tick(true);expect({},"held on regain blocked");
    report(0);tick();report(0x10);tick();expect({{0,true}},"fresh press after focus");
    failRelease=true;report(0);tick();expect({{0,false}},"failed release attempted");check(output.ownsAny(),"failed release retained");
    failRelease=false;tick();expect({{0,false}},"release retried");check(!output.ownsAny(),"neutral");
    failDown=true;report(0x20);tick();expect({{1,true}},"failed press attempted");check(!output.ownsAny(),"failed press not owned");
    failDown=false;tick();expect({{1,true}},"retry press");
    elapsed+=501;tick();expect({{1,false}},"stale report releases");
    session.disconnect();box.cancel(ConnectionType::Usb);report(0,ConnectionType::Bluetooth);tick(true,2);expect({},"Bluetooth baseline");
    report(0x80,ConnectionType::Bluetooth);tick(true,2);expect({{3,true}},"Bluetooth press");
    box.cancel(ConnectionType::Bluetooth);tick(false,0);expect({{3,false}},"disconnect releases");
    check(!output.ownsAny(),"shutdown neutral");
    check(!box.takeActivity(ConnectionType::Usb,true,t+1000ms),"PC events do not request native presentation");
    check(!box.controllerInput(ConnectionType::Usb).sample.held[0],"PC events isolated from controller mapping");
    // Regression for B1: callbacks can report an injected mouse DOWN with
    // missing/truncated extra info. Neither self nor other injected input may
    // erase the synthetic release debt.
    check(edgePcOrigin(kEdgePcInputTag,true)==EdgePcOrigin::Self,"tag and flag");
    check(edgePcOrigin(kEdgePcInputTag,false)==EdgePcOrigin::Self,"tag only");
    check(edgePcOrigin(0,true)==EdgePcOrigin::OtherInjected,"lost tag with injected flag");
    check(edgePcOrigin(0,false)==EdgePcOrigin::Physical,"physical input");
    EdgePcOutput b2;
    EdgePcSample sample{};
    auto step=[&](bool eligible=true,unsigned mask=1){b2.tick(sample,eligible,mask,emit,already);};
    step();
    sample.held[3]=true;sample.serial[3]=1;step();expect({{3,true}},"mouse down owed up");
    b2.observe(3,true,0,true);check(b2.owns(3),"untagged injected down cannot erase ledger");
    b2.observe(3,false,kEdgePcInputTag,false);check(b2.owns(3),"tag-only echo cannot erase ledger");
    sample.held[3]=false;step();expect({{3,false}},"release after injected echo");
    sample.held[2]=true;sample.serial[2]=2;step();expect({{2,true}},"right down");
    sample.held[2]=false;failRelease=true;step();expect({{2,false}},"failed right up");
    sample.held[2]=true;sample.serial[2]=3;sample.held[0]=true;sample.serial[0]=4;
    step();expect({{2,false}},"failed release blocks new and unrelated down");
    failRelease=false;step();expect({{2,false},{0,true},{2,true}},"retry prior release before new press");
    sample.serial[2]=5;step();expect({{2,false},{2,true}},"coalesced release and new serial reconciled");
    b2.observe(2,true,0,false);check(!b2.owns(2),"confirmed physical down transfers lane");
    step();expect({},"do not duplicate physical held lane");
    b2.observe(2,false,0,false);async[2]=true;step();expect({},"wait for physical up to reach async state");
    async[2]=false;step();expect({{2,true}},"restore mapped hold after physical up");
    b2.observe(2,false,0,false);step();expect({{2,false},{2,true}},"unmatched physical up reconciles debt");
    step(false);expect({{2,false},{0,false}},"focus loss releases both");
    step();expect({},"focus regain blocks old press serials");
    sample.held={};step();sample.held[3]=true;sample.serial[3]=6;step();expect({{3,true}},"fresh mouse press after regain");
    step(true,2);expect({{3,false}},"transport handoff releases old owner");
    step(true,2);expect({},"handoff blocks old serial");
    sample.held={};step(true,2);sample.held[3]=true;sample.serial[3]=7;step(true,2);expect({{3,true}},"new transport fresh press");
    step(false,0);expect({{3,false}},"disconnect release");check(!b2.ownsAny(),"all release debt cleared");
    // Reentrant hook callback during SendInput: an own event must not acquire
    // external ownership before the successful send is recorded.
    EdgePcOutput reentrant;EdgePcSample rs{};
    auto hookEmit=[&](std::size_t i,bool down){ reentrant.observe(i,down,0,true);return emit(i,down); };
    reentrant.tick(rs,true,1,hookEmit,already);
    rs.held[3]=true;rs.serial[3]=1;reentrant.tick(rs,true,1,hookEmit,already);expect({{3,true}},"reentrant injected down");
    rs.held[3]=false;reentrant.tick(rs,true,1,hookEmit,already);expect({{3,false}},"reentrant injected up");
    check(!reentrant.ownsAny(),"reentrant neutral");
    // RC2: Space DOWN reached the hook but UP did not. The OS key state
    // returned to neutral while later Left Back requests remained suppressed.
    constexpr auto space = *edgePcIndex({EdgeTargetKind::Keyboard,0x20});
    constexpr auto ctrl = kEdgePcCtrl;
    for (unsigned path : {1u,2u}) {
        EdgePcOutput pc;
        EdgePcSample keys{};
        async.fill(false);
        auto poll = [&](bool eligible=true){ pc.tick(keys,eligible,path,emit,already); };
        auto physical = [&](std::size_t i,bool down){
            async[i]=down;
            pc.observe(i,down,0,false);
        };
        auto press = [&](std::size_t i){ keys.held[i]=true; ++keys.serial[i]; };
        poll();
        physical(space,true);poll();
        async[space]=false; // missed hook UP
        poll();poll();expect({},"idle reconciliation emits no release");
        press(space);poll();expect({{space,true}},"first mapped Space after missed physical UP");
        poll();expect({},"recovered Space hold does not repeat");
        keys.held[space]=false;poll();expect({{space,false}},"recovered Space releases once");

        physical(space,true);press(space);poll();poll();expect({},"real Space hold wins");
        async[space]=false;poll();expect({},"one transient up poll cannot steal Space");
        async[space]=true;poll();
        async[space]=false;poll();expect({},"OS down resets pending recovery");
        pc.observe(space,true,0,false); // physical hook can precede the OS state update
        poll();expect({},"new physical notification resets pending recovery");
        async[space]=true;poll();
        keys.held[space]=false;poll();expect({},"never release a physically held Space");
        physical(space,false);poll();

        // A pending confirmation may not survive focus loss or a USB/BT handoff.
        for (bool switchTransport : {false,true}) {
            physical(space,true);poll();async[space]=false;poll();
            if (switchTransport) path=3u-path;
            else poll(false);
            poll(); // rebaseline
            press(space);poll();expect({},"first fresh sample cannot inherit a prior neutral poll");
            poll();expect({{space,true}},"two fresh neutral polls recover Space");
            poll(false);expect({{space,false}},"focus loss releases recovered Space");
            poll();poll();poll();expect({},"held Space cannot reappear on focus regain");
            keys.held[space]=false;poll();
        }

        physical(ctrl,true);poll();
        async[ctrl]=false;press(ctrl);press(space);poll();
        expect({},"uncertain Ctrl cannot emit bare Space");
        poll();expect({{ctrl,true},{space,true}},"recovered Ctrl precedes Space");
        keys.held={};poll();expect({{space,false},{ctrl,false}},"recovered chord releases in reverse");
        physical(ctrl,true);press(ctrl);press(space);poll();poll();
        expect({{space,true}},"real Ctrl satisfies the chord");
        keys.held={};poll();expect({{space,false}},"real Ctrl remains held");
        physical(ctrl,false);poll();expect({},"physical Ctrl release leaves no debt");
        check(!pc.ownsAny(),"recovery cleanup neutral");
    }
    std::cout<<"PASS: PC ownership, release debt, focus, transport handoff and missed physical UP recovery on USB and BT\n";
}
