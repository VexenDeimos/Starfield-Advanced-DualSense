#pragma once

#include <StarfieldDualSense/InputDiagnostics.h>

namespace sds::sharedPlayback
{
    // Verified Starfield 1.16.244 call sites, also used for ship and boost attribution.
    inline constexpr std::uintptr_t play = 0xF1C21D;
    inline constexpr std::uintptr_t stop = 0xF1C4AB;

    [[nodiscard]] constexpr std::uintptr_t sourceRva(std::uintptr_t known,
        std::uintptr_t base, std::uintptr_t returnAddress) noexcept
    {
        // A later SFSE wrapper can supply its own return address.
        if (known) return known;
        return base && returnAddress >= base && returnAddress - base >= 5 ?
            returnAddress - base - 5 : 0;
    }

    // Do not follow, displace or reinterpret a foreign call/jump. The adapter supplies
    // the same CommonLib branch island and WriteSafe primitives as normal capture.
    template<class Read, class Allocate, class Write>
    [[nodiscard]] bool installNative(std::uintptr_t base, std::uintptr_t text,
        std::size_t size, std::uintptr_t target, std::uintptr_t rva,
        Read read, Allocate allocate, Write write)
    {
        if (!base || !text || !target || (rva != play && rva != stop)) return false;
        const auto address = base + rva;
        std::array<std::uint8_t, 5> original{};
        if (address < base || address < text || size < original.size() ||
            address - text > size - original.size() || target < text || target - text >= size ||
            !read(address, original) || decodeDirectRel32CallTarget(address, original) != target)
            return false;

        const auto island = allocate();
        if (!island) return false;
        const auto patch = buildRel32CallPatch(address, island);
        std::array<std::uint8_t, 5> current{};
        return patch && read(address, current) && current == original && write(address, *patch);
    }
}
