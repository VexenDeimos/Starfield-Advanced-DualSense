#pragma once
#include <StarfieldDualSense/WeaponSpeakerProfile.h>

namespace sds
{
    // Only catalogued, reload-specific handling cues can back up a missing
    // ReloadStart. No raw input, generic bolt cycling, draw, holster, or fire.
    [[nodiscard]] constexpr bool isL2ReloadHandlingAction(std::string_view action) noexcept
    {
        return action == "reload-start" || action.starts_with("mag-out") ||
            action.starts_with("mag-in") || action.starts_with("reload-sound-mag-out") ||
            action.starts_with("reload-sound-mag-in") || action == "clip-out" ||
            action == "clip-in" || action == "remove-mag" || action == "insert-mag" ||
            action == "cover-open";
    }

    [[nodiscard]] inline const WeaponSpeakerCue* findL2ReloadWwiseCue(
        const WeaponSpeakerProfile& profile, std::uint32_t eventId,
        std::uint64_t objectId, std::uint32_t externalCount, bool hasExternalSources) noexcept
    {
        if (!eventId || objectId != 0x2u || externalCount || hasExternalSources) return nullptr;
        for (const auto& cue : profile.cues) {
            if (cue.trigger == WeaponSpeakerTrigger::WwisePost &&
                cue.liveWwiseEventId == eventId && cue.requiredGameObjectId == objectId &&
                isL2ReloadHandlingAction(cue.action)) return &cue;
        }
        return nullptr;
    }
}
