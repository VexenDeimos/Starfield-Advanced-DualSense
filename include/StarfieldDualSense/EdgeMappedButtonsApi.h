#pragma once
#include <StarfieldDualSense/EdgeNativeActionMailbox.h>

namespace sds {
// V1 returns only logical controller-button mappings, in XInput wButtons
// notation. It does not return physical state or acknowledge game delivery.
constexpr std::uint32_t edgeMappedControllerButtonsV1(
    const EdgeNativeActionMailbox::ControllerInput& in) noexcept {
    if (!in.fresh) return 0;
    std::uint32_t mask=0;
    for(std::size_t i=0;i<kEdgeControllerCount;++i) {
        if(!in.sample.held[i]) continue;
        if(edgeControllerDpad(i)) {
            // A same-direction physical hold shares the lane; otherwise
            // native physical hat priority suppresses synthetic direction.
            if(edgePhysicalDpad(in.physical)) {if(!in.physical[i]) continue;}
            else if(in.dpadConflict || edgeMappedDpad(in.sample)!=i) continue;
        }
        mask|=kEdgeControllerXInput[i];
    }
    return mask;
}
} // namespace sds
