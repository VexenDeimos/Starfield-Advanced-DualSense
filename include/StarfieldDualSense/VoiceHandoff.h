#pragma once

#include <StarfieldDualSense/ControllerSpeakerLiveSettings.h>
#include <StarfieldDualSense/Types.h>

#include <chrono>
#include <memory>

namespace sds
{
    // Owned by the game/settings thread under the speaker policy lock.
    // Only the queue and mixer hold a strong reference after submission.
    // The next native voice event independently follows the new input device.
    class VoiceHandoff
    {
    public:
        using Clock = std::chrono::steady_clock;

        void track(const std::shared_ptr<const VoiceSegment>& segment,
            std::chrono::milliseconds duration, ConnectionType transport,
            SpeakerVoiceLanguage language, bool isSlate, Clock::time_point now) noexcept
        {
            _segment = segment;
            _transport = transport;
            _language = language;
            _isSlate = isSlate;
            // A segment committed before KB/M may finish decoding during
            // the handoff. Keep the current physical input policy in force.
            _tail = {};
            // Fail closed if a stalled device never consumes the buffer.
            _watchdog = now + duration + std::chrono::seconds(2);
        }

        [[nodiscard]] bool tracking() const noexcept { return _watchdog != Clock::time_point{}; }
        [[nodiscard]] bool finishing() const noexcept { return _finishing; }
        [[nodiscard]] bool finishingSlate() const noexcept { return _finishing && _isSlate; }
        [[nodiscard]] bool renderingSlate() const noexcept { return _isSlate && !_segment.expired(); }

        [[nodiscard]] ControllerSpeakerLiveSettings update(
            const ControllerSpeakerLiveSettings& configured, bool pcInput,
            ConnectionType transport, bool focused, bool paused, Clock::time_point now,
            bool committedSlatePending = false) noexcept
        {
            auto live = effectiveSpeakerInputSettings(configured, pcInput);
            if (!tracking() && committedSlatePending && pcInput && configured.speakerAutoMuteKeyboardMouse) {
                // The native event is already silent, but its PCM is still in
                // the game-thread queue. Bound this wait just like a stalled mixer.
                track({}, std::chrono::milliseconds(0), transport, configured.speakerVoiceLanguage, true, now);
            }
            if (!tracking()) return live;

            if (transport == ConnectionType::Unknown || transport != _transport ||
                (_isSlate && paused) || !focused || now >= _watchdog ||
                (_isSlate ? effectiveSpeakerOutputMode(configured) : effectiveRadioOutputMode(configured)) !=
                    SpeakerOutputMode::ControllerOnly ||
                configured.speakerVoiceLanguage != _language) {
                *this = {};
                return live;
            }

            if (_segment.expired() && !committedSlatePending) {
                // Preserve just the final device buffer after the last render.
                // A completed voice cannot initiate a new handoff.
                if (!_finishing) {
                    *this = {};
                    return live;
                }
                if (_tail == Clock::time_point{}) _tail = now + std::chrono::milliseconds(150);
                if (now >= _tail) {
                    *this = {};
                    return live;
                }
            }

            _finishing = pcInput && configured.speakerAutoMuteKeyboardMouse;
            if (_finishing) {
                // Keep transport power for this segment. The physical input
                // gate blocks new submissions and normal audio stays audible.
                live.controllerSpeaker = true;
                live.speakerMenuSounds = live.speakerScannerUI = live.speakerWeapons = false;
                live.speakerDigipick = live.speakerCrafting = live.speakerShipSystems = false;
                live.speakerLandVehicle = live.speakerBoostpack = false;
            }
            return live;
        }

    private:
        std::weak_ptr<const VoiceSegment> _segment;
        ConnectionType _transport{ ConnectionType::Unknown };
        SpeakerVoiceLanguage _language{ SpeakerVoiceLanguage::Auto };
        Clock::time_point _watchdog{}, _tail{};
        bool _isSlate{ false };
        bool _finishing{ false };
    };
}
