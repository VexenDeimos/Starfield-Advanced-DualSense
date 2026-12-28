#include <StarfieldDualSense/EdgePcGlyphProbe.h>
#include <cassert>
#include <iostream>
int main() {
    using P=sds::EdgePcGlyphProbe;
    using D=P::Device;
    using O=sds::EdgePcOrigin;
    P p;
    assert(!p.sample(D::Keyboard,0));
    p.note(D::Keyboard,O::Self);
    auto s=p.sample(D::Keyboard,0);
    assert(s && s->selfChanged && s->counts.self==1 && s->counts.physical==0);
    assert(!p.sample(D::Keyboard,1) && !p.sample(D::Mouse,1));
    p.note(D::Keyboard,O::Physical);
    s=p.sample(D::Keyboard,1);
    assert(s && !s->selfChanged && s->counts.physical==1);
    p.note(D::Keyboard,O::OtherInjected);
    assert(!p.sample(D::Keyboard,2));
    s=p.sample(D::Keyboard,201);
    assert(s && s->counts.other==1 && s->counts.self==1);
    p.note(D::Mouse,O::Self);
    p.note(D::Mouse,O::Physical);
    s=p.sample(D::Mouse,201);
    assert(s && s->selfChanged && s->counts.physical==1);
    P bounded;
    unsigned samples=0;
    for(unsigned i=0;i<P::selfBudget+10;++i) { bounded.note(D::Mouse,O::Self); samples+=bool(bounded.sample(D::Mouse,i)); }
    assert(samples==P::selfBudget);
    samples=0;
    for(unsigned i=0;i<P::externalBudget+10;++i) { bounded.note(D::Mouse,O::Physical); samples+=bool(bounded.sample(D::Mouse,i*201)); }
    assert(samples==P::externalBudget);
    std::array<std::uint8_t,0x60> bytes{};
    assert(P::tagOffset(bytes)==-1);
    for(unsigned i=0;i<4;++i) bytes[0x5c+i]=(sds::kEdgePcInputTag>>(i*8))&255;
    assert(P::tagOffset(bytes)==0x5c);
    bytes[0x5f]=0;
    assert(P::tagOffset(bytes)==-1);
    std::cout<<"PASS: device isolation, origin counters, bounded sampling, tag scan\n";
}
