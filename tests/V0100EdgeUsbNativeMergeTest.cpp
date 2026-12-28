#include <StarfieldDualSense/EdgeUsbNativeMerge.h>
#include <cassert>
#include <iostream>

int main() {
    using namespace sds;
    EdgeControllerSample sample{};
    for(std::size_t i=0;i<4;++i) {
        sample={}; sample.held[i]=true;
        const auto bit=static_cast<std::uint32_t>(kEdgeControllerButtons[i]);
        assert(edgeMergeUsbNativeButtons(0,sample,true)==bit);
        assert(edgeMergeUsbNativeButtons(0,sample,false)==0);
        assert(edgeMergeUsbNativeButtons(bit,sample,true)==bit);
        assert(edgeMergeUsbNativeButtons(bit,{},true)==bit);
    }
    sample.held={true,true,true,true};
    constexpr std::uint32_t all=0x9042u;
    assert(edgeMergeUsbNativeButtons(0,sample,true)==all);
    // Preserve every possible physical D-pad combination, including diagonals.
    for(std::uint32_t hat=0;hat<=0xF0;hat+=0x10) {
        const auto merged=edgeMergeUsbNativeButtons(hat,sample,true);
        assert((merged&0xF0)==(hat?hat:0x40));
        assert((merged&0x9002)==0x9002);
    }
    // Exhaustive low-word preservation; do not erase real overlapping buttons.
    for(std::uint32_t physical=0;physical<=0xFFFFu;++physical) {
        auto merged=edgeMergeUsbNativeButtons(physical|0xA5000000u,sample,true);
        assert((merged&(physical|0xA5000000u))==(physical|0xA5000000u));
        assert(((merged^physical)&0x00FFFFFFu&~all)==0);
        assert(edgeMergeUsbNativeButtons(physical,{},true)==physical);
        assert(edgeMergeUsbNativeButtons(physical,sample,false)==physical);
    }
    constexpr auto known=edgeUsbRelativeCall(0x22FFE64u,0x373C800u);
    static_assert(known && *known==std::array<std::uint8_t,5>{0xE8,0x97,0xC9,0x43,0x01});
    static_assert(edgeUsbRelativeCall(0x1000,0x1000).value()==std::array<std::uint8_t,5>{0xE8,0xFB,0xFF,0xFF,0xFF});
    static_assert(!edgeUsbRelativeCall(0x1000,0x80001005u));
    static_assert(!edgeUsbRelativeCall(0x90000000u,0x10000004u));
    static_assert(!edgeUsbRelativeCall(UINTPTR_MAX,0));
    std::cout<<"PASS: native merge, physical ownership, D-pad conflict, disabled passthrough and rel32 encoding\n";
}
