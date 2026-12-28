#include <StarfieldDualSense/EdgeMappingEngine.h>
#include <cstdlib>
#include <iostream>
#include <initializer_list>
using namespace sds;
using K=EdgeTargetKind;
constexpr EdgeTarget ctrl{K::Keyboard,0xA2}, shift{K::Keyboard,0xA0}, f5{K::Keyboard,0x74}, f6{K::Keyboard,0x75}, mouse{K::Mouse,2};
void check(bool yes,const char* msg) {if(!yes){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}}
void expect(const EdgeTransitionBatch& batch,std::initializer_list<EdgeTransition> wanted,const char* msg){
    check(batch.count==wanted.size(),msg); std::size_t i=0;
    for(auto w:wanted){check(batch.events[i].target==w.target&&batch.events[i].down==w.down,msg);++i;}
}
EdgeBindings bindings(){EdgeBindings b{};b[0]={{ctrl,f5,{}},2};b[1]={{ctrl,shift,f6},3};b[2]={{f5,{},{}},1};b[3]={{ctrl,mouse,{}},2};return b;}
int main(){
    EdgeMappingEngine e; EdgeTransitionBatch out; auto b=bindings();
    check(e.configure(b,out),"configure");expect(out,{},"initial configure");
    expect(e.sample(0),{},"baseline");
    expect(e.sample(0x10),{{ctrl,true},{f5,true}},"two key press");
    expect(e.sample(0x10),{},"hold no repeats");
    expect(e.sample(0x50),{},"shared f5 second owner");
    expect(e.sample(0x40),{{ctrl,false}},"first owner release retains f5");
    expect(e.sample(0),{{f5,false}},"last owner releases f5");
    expect(e.sample(0x20),{{ctrl,true},{shift,true},{f6,true}},"three key press");
    expect(e.sample(0xA0),{{mouse,true}},"shared ctrl mixed mouse");
    expect(e.sample(0x80),{{f6,false},{shift,false}},"reverse release shared ctrl");
    expect(e.sample(0),{{mouse,false},{ctrl,false}},"reverse mixed release");
    expect(e.sample(0x20),{{ctrl,true},{shift,true},{f6,true}},"combo again");
    expect(e.sample(0),{{f6,false},{shift,false},{ctrl,false}},"reverse three key release");
    expect(e.sample(0x40),{{f5,true}},"shared transfer start");
    expect(e.sample(0x10),{{ctrl,true}},"same-report transfer no f5 glitch");
    expect(e.cancel(),{{ctrl,false},{f5,false}},"cancel in activation order");
    expect(e.cancel(),{},"idempotent cancel");
    expect(e.sample(0x10),{},"held on reconnect blocked");
    expect(e.sample(0x50),{{f5,true}},"another button can press while first blocked");
    expect(e.sample(0),{{f5,false}},"release blocked and active");
    expect(e.sample(0x10),{{ctrl,true},{f5,true}},"fresh press after release");
    auto bad=b;bad[0].count=4;check(!e.configure(bad,out),"too long rejected");expect(out,{},"invalid no side effects");
    bad=b;bad[0].targets[1]=ctrl;check(!e.configure(bad,out),"duplicate rejected");
    check(e.configure(b,out),"unchanged config");expect(out,{},"unchanged no cancel");
    auto changed=b;changed[0]={{mouse,{},{}},1};check(e.configure(changed,out),"rebind");expect(out,{{f5,false},{ctrl,false}},"rebind releases old");
    expect(e.sample(0x10),{},"held rebind blocked");expect(e.sample(0),{},"release rearm");expect(e.sample(0x10),{{mouse,true}},"new binding");expect(e.cancel(),{{mouse,false}},"disconnect cleanup");
    EdgeBindings max{}; for(unsigned i=0;i<4;++i){max[i].count=3;for(unsigned j=0;j<3;++j)max[i].targets[j]={K::NativeAction,i*3+j};}
    check(e.configure(max,out),"max bindings");expect(e.sample(0),{},"max baseline");check(e.sample(0xF0).count==12,"12 unique targets");check(e.cancel().count==12,"12 cleanup targets");
    EdgeMappingSession s; check(s.configure(b,out),"session config"); auto t=EdgeMappingSession::Clock::time_point{};
    using namespace std::chrono_literals;
    expect(s.report(0,true,t),{},"session baseline");expect(s.report(0x10,true,t+10ms),{{ctrl,true},{f5,true}},"session press");
    expect(s.tick(false,t+20ms),{{f5,false},{ctrl,false}},"focus loss flush");expect(s.report(0x10,false,t+25ms),{},"unfocused ignored");
    expect(s.report(0x10,true,t+30ms),{},"focus regain held suppressed");expect(s.report(0,true,t+40ms),{},"focus release");expect(s.report(0x10,true,t+50ms),{{ctrl,true},{f5,true}},"focus fresh press");
    expect(s.tick(true,t+549ms),{},"timeout not early");expect(s.tick(true,t+550ms),{{f5,false},{ctrl,false}},"stale timeout");
    expect(s.report(0x10,true,t+560ms),{},"stale rebaseline");expect(s.report(0,true,t+570ms),{},"stale rearm");expect(s.report(0x80,true,t+580ms),{{ctrl,true},{mouse,true}},"after stale fresh press");
    expect(s.report(0x80,true,t+1080ms),{{mouse,false},{ctrl,false}},"report itself handles timeout");expect(s.disconnect(),{},"already flushed");
    expect(s.report(0,true,t+1090ms),{},"transport baseline");expect(s.report(0x20,true,t+1100ms),{{ctrl,true},{shift,true},{f6,true}},"new transport press");expect(s.disconnect(),{{f6,false},{shift,false},{ctrl,false}},"transport disconnect");
    std::cout<<"PASS: ownership, combos, simultaneous transfers, cancellation, rebind, focus, freshness, transport reset\n";
}
