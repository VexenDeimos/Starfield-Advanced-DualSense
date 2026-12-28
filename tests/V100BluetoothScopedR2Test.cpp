#ifdef NDEBUG
#undef NDEBUG
#endif
#include <StarfieldDualSense/BluetoothScopedR2.h>
#include <cassert>
#include <iostream>

using namespace sds;
using Lane=ScopedR2Lane;
int main() {
    for (bool pollFirst : {false,true}) {
        BluetoothScopedR2Route route;
        auto both=[&](bool scope, bool down, Lane expected, bool scannerOrRover=false) {
            const auto runtime=[&]{return route.select(false,true,scannerOrRover,scope,down);};
            const auto native=[&]{return route.select(true,true,scannerOrRover,scope,down);};
            if (pollFirst) {
                const auto n=native(), r=runtime();
                assert((n==Lane::Native)+(r==Lane::Runtime)==1 || !down);
                if (down) assert(n==expected && r==expected);
            } else {
                const auto r=runtime(), n=native();
                assert((n==Lane::Native)+(r==Lane::Runtime)==1 || !down);
                if (down) assert(n==expected && r==expected);
            }
        };
        for (int i=0;i<5;++i) {
            both(true,true,Lane::Native);
            both(true,true,Lane::Native);
            both(true,false,Lane::Native);
        }
        // Entering scope mid-hold does not create a fresh poll-stage press.
        both(false,true,Lane::Runtime);
        both(true,true,Lane::Runtime);
        assert(route.select(false,true,false,true,false)==Lane::Runtime);
        both(true,true,Lane::Native);
        // Leaving scope mid-hold keeps the same owner until the real release.
        both(false,true,Lane::Native);
        assert(route.select(true,true,false,false,false)==Lane::Native);
        both(false,true,Lane::Runtime);
        both(false,false,Lane::Runtime);
        both(false,true,Lane::Native,true);
        both(false,false,Lane::Native,true);
        assert(route.select(false,false,true,true,true)==Lane::Runtime);
        both(true,true,Lane::Runtime); // shadow arrived during fallback
        both(true,false,Lane::Runtime);
        both(true,true,Lane::Native);
        assert(route.select(false,false,false,true,true)==Lane::Release);
        assert(route.select(false,false,false,true,true)==Lane::Wait);
        assert(route.select(false,false,false,true,false)==Lane::Wait);
        assert(route.select(false,false,false,true,true)==Lane::Runtime);
        route.reset();
        both(true,true,Lane::Native);
    }
    // Simulate the previous-value bookkeeping in both callbacks. A long
    // pull spanning several zoom changes must still have one down and up.
    for (bool firstPoll : {false,true}) {
        BluetoothScopedR2Route route;
        bool pollHeld=false, runtimeHeld=false;
        unsigned starts=0, stops=0, nativeStarts=0;
        auto tick=[&](bool scoped,bool down) {
            for (bool poll : {firstPoll,!firstPoll}) {
                auto lane=route.select(poll,true,false,scoped,down);
                if (poll ? lane!=Lane::Native : lane!=Lane::Runtime) continue;
                auto& held=poll?pollHeld:runtimeHeld;
                if (down && !held) { ++starts; if (poll) ++nativeStarts; }
                if (!down && held) ++stops;
                held=down;
                assert(!(pollHeld && runtimeHeld));
            }
        };
        for (int i=0;i<5;++i) {
            tick(true,false);
            for(int j=0;j<64;++j) tick(true,true);
            tick(false,true);
            tick(false,false);
            tick(false,false);
        }
        assert(starts==5 && stops==5 && nativeStarts==5);
        tick(false,true);
        tick(true,true);
        tick(true,false);
        tick(true,true);
        tick(true,false);
        assert(starts==7 && stops==7 && nativeStarts==6 && !runtimeHeld && !pollHeld);
    }
    ScopedR2Counter c;
    PhysicalR2Trace trace;
    // A rise through multiple reports and small fluctuations count once.
    c.setScope(true);
    for (const int raw:{0,3,18,32,79,254,255,120,26,12,36,4,0})
        trace.observe(c,true,static_cast<std::uint8_t>(raw));
    assert(c.totals().bt==1 && c.totals().usb==0 && c.totals().markers==0);
    for (int i=0;i<6;++i) {
        trace.observe(c,true,255);
        trace.observe(c,true,0);
        c.submitted(true);
        if(i<5) c.shot();
    }
    auto a=c.totals();
    assert(a.bt==7 && a.poll==6 && a.markers==5 && a.fallback==0);
    c.setScope(false);
    trace.observe(c,true,230);
    c.shot();
    c.setScope(true);
    trace.observe(c,true,255); // still held, not another physical press
    trace.observe(c,true,0);
    assert(c.totals().bt==0 && c.totals().markers==0);
    for (int i=0;i<20;++i) {
        trace.observe(c,false,255);
        trace.observe(c,false,0);
        c.shot();
    }
    c.submitted(false);
    c.setScope(true); // duplicate open must preserve counters
    assert(c.totals().markers==20 && c.totals().usb==20 && c.totals().fallback==1);
    c.setScope(false);
    c.shot();
    assert(c.totals().markers==20);
    std::cout<<"PASS scoped R2 polling order, holds, handoff, fallback, HID and marker counters\n";
}
