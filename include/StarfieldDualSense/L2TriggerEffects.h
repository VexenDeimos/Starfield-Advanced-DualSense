#pragma once

#include <StarfieldDualSense/Types.h>
#include <StarfieldDualSense/WeaponProfiles.h>
#include <algorithm>
#include <cmath>

namespace sds
{
    // R4 hardware-approved A/E/G; preserve zone positions at lower strength.
    // Cutter uses R3 H (smooth heavy force 40); Microgun uses G.
    // Melee uses smooth legacy resistance, deliberately below the heavy
    // force-40 hardware trial. Force 20 is an initial medium-feel setting.
    [[nodiscard]] inline TriggerEffect makeL2TriggerEffect(
        L2TriggerProfile profile, float strength = 1.0F) noexcept
    {
        if (!std::isfinite(strength) || strength <= 0.0F) return {};
        strength = std::min(strength, 1.0F);
        TriggerEffect effect{};
        const auto scale = [strength](unsigned value) {
            return static_cast<std::uint8_t>(std::lround(value * strength));
        };
        if (profile == L2TriggerProfile::Melee || profile == L2TriggerProfile::ContinuousHeavy) {
            effect.force = scale(profile == L2TriggerProfile::ContinuousHeavy ? 40U : 20U);
            if (!effect.force) return {};
            effect.mode = TriggerEffectMode::ContinuousResistance;
            effect.startPosition = 0;
            return effect;
        }
        switch (profile) {
        case L2TriggerProfile::Light: effect.endPosition = 3; effect.force = scale(4); break;
        case L2TriggerProfile::Medium:
        case L2TriggerProfile::Heavy: effect.endPosition = 5; effect.force = scale(4); break;
        case L2TriggerProfile::Extreme: effect.endPosition = 5; effect.force = scale(8); break;
        case L2TriggerProfile::None: default: return {};
        }
        if (!effect.force) return {};
        effect.mode = TriggerEffectMode::WeaponBreak;
        effect.startPosition = 2;
        return effect;
    }
}
