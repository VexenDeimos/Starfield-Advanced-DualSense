#include <StarfieldDualSense/EdgeUsbGlyphRestore.h>
#include <iostream>
using namespace sds;
static_assert(edgeUsbGlyphCanRestore(0xFF));
static_assert(!edgeUsbGlyphCanRestore(1));
static_assert(!edgeUsbGlyphCanRestore(0));
static_assert(!edgeUsbGlyphCanRestore(0x1FF));
static_assert(!edgeUsbGlyphCanRestore(0xFFFFFFFF));
static_assert(edgeUsbGlyphPressEligible(true,true,true,true,true,true,true,true));
constexpr bool guards() {
    for(unsigned i=0;i<8;++i) {
        bool v[8]={true,true,true,true,true,true,true,true};v[i]=false;
        if(edgeUsbGlyphPressEligible(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7])) return false;
    }
    return true;
}
static_assert(guards());
int main(){std::cout<<"PASS: one-shot eligible press gates and exact manager field policy\n";}
