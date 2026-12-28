#include <StarfieldDualSense/PowerFailureFeedback.h>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <atomic>

struct Claim { bool allowed; std::uint64_t serial, generation; };
using Authorization=sds::powerFeedback::Authorization<Claim>;
using Record=Authorization::Record;
using namespace std::chrono_literals;

int main() {
    Authorization auth;
    const auto t=Authorization::Clock::now();
    const Record a{{true,1,4},0x100,0x200,0x300,0x400,t};
    auto match=[&](auto now) { return auth.consume(a.player,a.selected,a.equipped,a.form,now); };
    assert(!match(t));
    auth.arm(a);
    assert(!auth.consume(a.player,a.equipped,a.equipped,a.form,t));
    assert(!auth.consume(a.player,a.selected+1,a.equipped,a.form,t));
    assert(!auth.consume(a.player+1,a.selected,a.equipped,a.form,t));
    assert(!auth.consume(a.player,a.selected,a.equipped+1,a.form,t));
    assert(!auth.consume(a.player,a.selected,a.equipped,a.form+1,t));
    auto first=match(t+1ms);
    assert(first && first->claim.serial==1 && first->claim.generation==4);
    assert(!match(t+2ms));
    auth.arm(a); assert(match(t+249ms));
    auth.arm(a); assert(!match(t+250ms)); assert(!match(t));
    auth.arm(a); assert(!match(t-1ms)); assert(!match(t));
    auth.arm(a); auth.clear(); assert(!match(t));
    auto bad=a; bad.claim.allowed=false; auth.arm(bad); assert(!match(t));
    bad=a; bad.selected=bad.equipped; auth.arm(bad); assert(!match(t));
    bad=a; bad.equipped=0; auth.arm(bad); assert(!match(t));
    bad=a; bad.player=0; auth.arm(bad); assert(!match(t));
    bad=a; bad.form=0; auth.arm(bad); assert(!match(t));
    auto b=a; b.selected=0x500; b.form=0x600; b.claim.serial=2;
    auth.arm(a); auth.arm(b); assert(!match(t));
    auto next=auth.consume(b.player,b.selected,b.equipped,b.form,t);
    assert(next && next->claim.serial==2);
    auth.arm(a);
    std::atomic_int hits{0};
    std::thread x([&]{ if(match(t)) ++hits; });
    std::thread y([&]{ if(match(t)) ++hits; });
    x.join(); y.join(); assert(hits==1);
    constexpr auto code=sds::powerFeedback::kHudCode;
    static_assert(code[5]==0xE8);
    constexpr auto disp=std::uint32_t(code[6]) | (std::uint32_t(code[7])<<8) |
        (std::uint32_t(code[8])<<16) | (std::uint32_t(code[9])<<24);
    static_assert(std::int64_t(sds::powerFeedback::kLookupSite)+5+
        std::int32_t(disp)==sds::powerFeedback::kLookup);
    std::cout<<"PowerFailureFeedback: all tests passed\n";
}
