#pragma once
#include <cstdint>

// Optional C ABI for x64 clients. Resolve these names in the already-loaded
// plugin after startup. Neither a client DLL nor a SAD import library is needed.
namespace sds::trigger_api
{
    using Token = std::uint32_t;
    using Acquire = Token (*)() noexcept;
    using Set = std::uint32_t (*)(Token, std::uint32_t mask, std::uint32_t ttlMs) noexcept;
    inline constexpr char acquireName[] = "SAD_AcquireTriggerClientV1";
    inline constexpr char setName[] = "SAD_SetTriggerSuppressionV1";

    inline constexpr std::uint32_t left = 1;
    inline constexpr std::uint32_t right = 2;
    inline constexpr std::uint32_t both = left | right;
    inline constexpr std::uint32_t maxClients = 32;
    inline constexpr std::uint32_t maxLifetimeMs = 2000;
    // Acquire once per client per process. Zero indicates failure.
    // Set(token, mask, 1..2000) updates the client's entire request.
    // Set(token, 0, 0) clears it. A successful call returns 1.
}
