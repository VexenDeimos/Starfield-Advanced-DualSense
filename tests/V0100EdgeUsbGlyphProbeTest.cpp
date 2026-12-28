#include <StarfieldDualSense/EdgeUsbGlyphProbe.h>
#include <cstdlib>
#include <iostream>
using namespace sds;
using namespace std::chrono_literals;
static void check(bool v,const char* msg) {if(!v){std::cerr<<"FAIL "<<msg<<'\n';std::exit(1);}}
int main(){
    using C=EdgeUsbGlyphProbe::Cause;
    EdgeUsbGlyphProbe p;
    const auto t=EdgeUsbGlyphProbe::Clock::time_point{};
    auto s=p.tick(true,0,0,false,0,t);check(s&&s->cause==C::Baseline&&s->phase==0,"baseline");
    check(!p.tick(true,0,0,false,0,t+39ms),"no early sample");
    s=p.tick(true,0,0,false,0,t+40ms);check(s&&s->phase==1,"40ms sample");
    s=p.tick(true,0,0,false,0,t+200ms);check(s&&s->phase==2,"200ms sample");
    check(!p.tick(true,0,0,false,0,t+201ms),"bounded samples");
    s=p.tick(true,0,0,false,1,t+1s);check(s&&s->cause==C::KeyboardMouse,"PC signal");
    check(!p.tick(true,0,0,false,2,t+1010ms),"PC throttle");
    s=p.tick(true,1,0,false,2,t+1100ms);check(s&&s->cause==C::Physical,"physical rising edge");
    s=p.tick(true,1,4,true,3,t+1200ms);check(s&&s->cause==C::Mapped,"mapped precedence");
    check(!p.tick(false,0,0,false,4,t+1240ms),"focus/disconnect cancellation");
    s=p.tick(true,1,0,false,4,t+2s);check(s&&s->cause==C::Baseline,"rebaseline held physical");
    for(unsigned i=0;i<100;++i) {
        s=p.tick(true,0,1,true,4,t+3s+i*1s);
        if(s)check(s->group<=EdgeUsbGlyphProbe::maxGroups,"budget");
    }
    check(!p.tick(true,0,0,true,5,t+200s),"exhausted budget");
    EdgeUsbGlyphProbe budget;
    budget.tick(true,0,0,false,0,t);
    for(unsigned i=1;i<100;++i) budget.tick(true,0,0,false,i,t+i*1s);
    s=budget.tick(true,0,1,true,100,t+101s);
    check(s&&s->cause==C::Mapped,"PC budget cannot starve mapped");
    s=budget.tick(true,8,0,false,100,t+102s);
    check(s&&s->cause==C::Physical,"PC budget cannot starve physical");
    std::cout<<"PASS: USB glyph diagnostic scheduling, PC throttling, physical vs mapped, cancellation, bounded capture\n";
}
