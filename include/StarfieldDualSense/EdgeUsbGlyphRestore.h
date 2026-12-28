#pragma once
#include <cstdint>
namespace sds {
// B7 experimental: B6 showed the manager +0x60 field is 0xFF after
// keyboard/mouse activity, and 1 after a physical controller press, even
// after both active flags reset. Do not modify the transient active flags.
inline constexpr std::uintptr_t kEdgeUsbPresentationOffset=0x60u;
inline constexpr std::uint64_t kEdgeUsbPresentationPC=0xFFu;
inline constexpr std::uint64_t kEdgeUsbPresentationGamepad=1u;
constexpr bool edgeUsbGlyphPressEligible(bool sent,bool boundary,bool press,
        bool foreground,bool usbOnly,bool fresh,bool identity,bool pcUnchanged) noexcept {
    return sent && boundary && press && foreground && usbOnly && fresh && identity && pcUnchanged;
}
constexpr bool edgeUsbGlyphCanRestore(std::uint64_t observed) noexcept {
    return observed==kEdgeUsbPresentationPC;
}
} // namespace sds
