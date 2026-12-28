#pragma once
#include <StarfieldDualSense/EdgeUsbNativeMerge.h>
#include <array>
#include <cstdint>
#include <optional>
namespace sds {
// Win64 native selector branch island. Only R10/R11 (volatile scratch)
// and flags are changed; no calls, stack operations or native data writes.
// The original compare and its two continuations remain authoritative unless
// the calling thread and handler match our one-shot request.
constexpr std::optional<std::array<std::uint8_t,71>> edgePcRestoreBranch(
    std::uintptr_t at,std::uintptr_t active,std::uintptr_t inactive,
    std::uintptr_t handlerSlot,std::uintptr_t threadSlot) noexcept {
    std::array<std::uint8_t,71> code{
        0x40,0x38,0x79,0x08,0x75,0x37, // cmp [rcx+8],dil; jne active
        0x49,0xBA,0,0,0,0,0,0,0,0,   // mov r10,handlerSlot
        0x49,0x39,0x0A,0x75,0x2D,    // cmp [r10],rcx; jne inactive
        0x49,0xBA,0,0,0,0,0,0,0,0,   // mov r10,threadSlot
        0x65,0x44,0x8B,0x1C,0x25,0x48,0,0,0, // mov r11d,gs:[48h]
        0x45,0x39,0x1A,0x75,0x15,    // cmp [r10],r11d; jne inactive
        0x49,0xBA,0,0,0,0,0,0,0,0,   // mov r10,handlerSlot
        0x45,0x31,0xDB,              // xor r11d,r11d
        0x4D,0x87,0x1A,              // xchg [r10],r11 (consume SAD slot)
        0xE9,0,0,0,0,               // native-active continuation
        0xE9,0,0,0,0};              // native-inactive continuation
    if(!handlerSlot || !threadSlot || at>UINTPTR_MAX-code.size()) return std::nullopt;
    auto address=[&](std::size_t pos,std::uint64_t value) constexpr {
        for(std::size_t i=0;i<8;++i) code[pos+i]=static_cast<std::uint8_t>(value>>(8*i));
    };
    address(8,handlerSlot);address(23,threadSlot);address(47,handlerSlot);
    const auto a=edgeUsbRelativeCall(at+61,active),b=edgeUsbRelativeCall(at+66,inactive);
    if(!a || !b) return std::nullopt;
    for(std::size_t i=1;i<5;++i){code[61+i]=(*a)[i];code[66+i]=(*b)[i];}
    return code;
}
}
