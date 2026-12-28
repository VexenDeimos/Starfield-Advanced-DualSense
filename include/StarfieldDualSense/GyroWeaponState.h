#pragma once
#include <chrono>
#include <cstdint>
#include <optional>

namespace sds
{
    enum class GyroWeaponState : std::uint8_t { Unknown, Holstered, Fists, Drawn };

    // Starfield ActorState::actorState2 low two draw-state bits. This is
    // read-only; never call the faulting B6 condition or infer draw from L2.
    // Reference for the candidate mask: sf-pulsar-next, technical doc 7.2.
    // Confirm on SAD's supported 1.16.244 runtime with the B7 diagnostics.
    inline constexpr std::uint32_t kGyroWeaponDrawMask=0x3u;
    inline constexpr std::uint32_t kGyroUnarmedWeaponForm=0x000001F4u;
    inline constexpr GyroWeaponState decodeGyroWeaponState(
        std::optional<std::uint32_t> state2,
        std::optional<std::uint32_t> equippedWeapon) noexcept
    {
        if(!state2) return GyroWeaponState::Unknown;
        if(!(*state2&kGyroWeaponDrawMask)) return GyroWeaponState::Holstered;
        // An absent inventory snapshot is not the same as an empty inventory.
        if(!equippedWeapon) return GyroWeaponState::Unknown;
        if(!*equippedWeapon || *equippedWeapon==kGyroUnarmedWeaponForm)
            return GyroWeaponState::Fists;
        return GyroWeaponState::Drawn;
    }

    struct GyroWeaponObservation {
        GyroWeaponState state{GyroWeaponState::Unknown};
        std::optional<std::uint32_t> equippedWeapon{};
    };

    // Runtime-thread-owned cache. Read draw bits on every frame, so holster
    // neutral is immediate; reconcile inventory on a draw edge and at most
    // every 100 ms thereafter, outside the HID path. Context, actor and
    // failed raw reads invalidate the cache.
    class GyroWeaponStateSampler
    {
    public:
        using Clock=std::chrono::steady_clock;
        static constexpr auto kInventoryPeriod=std::chrono::milliseconds(100);

        void reset() noexcept {
            _actor=0;_drawBits=0;_equipped.reset();_nextInventory={};
        }

        template<class ReadEquipped>
        GyroWeaponObservation sample(std::uintptr_t actor, std::optional<std::uint32_t> state2,
            Clock::time_point now, ReadEquipped&& readEquipped)
        {
            if(!actor || !state2) { reset();return {}; }
            const auto drawBits=*state2&kGyroWeaponDrawMask;
            const bool refresh=_actor!=actor || _drawBits!=drawBits || now>=_nextInventory;
            if(_actor!=actor || _drawBits!=drawBits) _equipped.reset();
            _actor=actor;_drawBits=drawBits;
            if(!drawBits) {
                _equipped.reset();_nextInventory={};
                return {GyroWeaponState::Holstered,{}};
            }
            if(refresh) {
                _equipped=readEquipped();
                _nextInventory=now+kInventoryPeriod;
            }
            return {decodeGyroWeaponState(state2,_equipped),_equipped};
        }
    private:
        std::uintptr_t _actor{};
        std::uint32_t _drawBits{};
        std::optional<std::uint32_t> _equipped{};
        Clock::time_point _nextInventory{};
    };

    [[nodiscard]] inline constexpr const char* gyroWeaponStateName(GyroWeaponState state) noexcept {
        switch(state) {
        case GyroWeaponState::Holstered: return "HOLSTERED";
        case GyroWeaponState::Fists: return "FISTS";
        case GyroWeaponState::Drawn: return "DRAWN";
        default: return "UNKNOWN";
        }
    }
}
