#pragma once
#include <StarfieldDualSense/EdgeControllerDispatch.h>
#include <array>
#include <cstdint>
#include <optional>

namespace sds {
// Sony native pad state, NOT HID report bits or XInput bits.
inline constexpr std::uint32_t kEdgeUsbNativeDpadMask=0xF0u;
constexpr std::uint32_t edgeMergeUsbNativeButtons(std::uint32_t physical,
    const EdgeControllerSample& mapped,bool eligible) noexcept {
    if(!eligible) return physical;
    auto merged=physical;
    for(std::size_t i=0;i<kEdgeControllerButtons.size();++i) {
        if(!mapped.held[i]) continue;
        if(edgeControllerDpad(i) && ((physical&kEdgeUsbNativeDpadMask)!=0u || edgeMappedDpad(mapped)!=i)) continue;
        merged|=static_cast<std::uint32_t>(kEdgeControllerButtons[i]);
    }
    return merged;
}
// Construct a verified-size E8 rel32 call without a narrowing overflow.
constexpr std::optional<std::array<std::uint8_t,5>> edgeUsbRelativeCall(
    std::uintptr_t site,std::uintptr_t target) noexcept {
    if(site>UINTPTR_MAX-5u) return std::nullopt;
    const auto next=site+5u;
    std::uint32_t disp=0;
    if(target>=next) {
        const auto distance=target-next;
        if(distance>0x7FFFFFFFu) return std::nullopt;
        disp=static_cast<std::uint32_t>(distance);
    } else {
        const auto distance=next-target;
        if(distance>0x80000000u) return std::nullopt;
        disp=0u-static_cast<std::uint32_t>(distance);
    }
    return std::array<std::uint8_t,5>{0xE8u,static_cast<std::uint8_t>(disp),
        static_cast<std::uint8_t>(disp>>8u),static_cast<std::uint8_t>(disp>>16u),
        static_cast<std::uint8_t>(disp>>24u)};
}
} // namespace sds
