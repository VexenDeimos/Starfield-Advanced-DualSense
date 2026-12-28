#pragma once

#include <StarfieldDualSense/ShipSpeakerAudio.h>
#include <StarfieldDualSense/ControllerSpeakerManager.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string_view>
#include <utility>

namespace sds
{
    // Publication is once per runtime audio worker. Only the main-thread
    // drain may call observe/shot. Nothing touches game files from a hook.
    class ShipSpeakerPlayback
    {
    public:
        void publish(ShipSpeakerBank bank)
        {
            bank.diagnostics.clear();
            _bank.store(std::make_shared<const ShipSpeakerBank>(std::move(bank)), std::memory_order_release);
        }

        template <typename Log>
        void observe(std::uint32_t eventId, Log log) noexcept
        {
            if (!eventId || _count == _seen.size()) return;
            try {
                const auto bank = _bank.load(std::memory_order_acquire);
                if (!bank) return;
                const auto found = bank->candidates.find(eventId);
                if (found == bank->candidates.end()) return;
                if (std::find(_seen.begin(), _seen.begin()+_count, eventId) != _seen.begin()+_count) return;
                _seen[_count++] = eventId;
                std::ostringstream line;
                line << "SAD ship candidate event=0x" << std::hex << eventId << " " << found->second;
                log(line.str());
            } catch (...) {}
        }

        // Only accepted trigger shots reach this point. A metadata match
        // on its own never authorizes playback or alters the game mix.
        template <typename Log>
        bool shot(std::uint32_t eventId, ControllerSpeakerManager* manager, Log log) noexcept
        {
            if (!manager || !eventId) return false;
            try {
                const auto bank = _bank.load(std::memory_order_acquire);
                const bool enabled = manager->categoryEnabled(SpeakerCategory::ShipSystems);
                const PreparedSpeakerPcm* sound = nullptr;
                if (enabled && bank) {
                    const auto found = bank->shots.find(eventId);
                    if (found != bank->shots.end() && !found->second.frames.empty()) sound = &found->second;
                }
                const bool accepted = sound && manager->submitCaptured(*sound,
                    SpeakerCategory::ShipSystems, CapturedSoundIdentity{eventId, false}, false);
                // Log changes and a few first shots, including off and missing
                // media. Avoid per-frame messages for sustained fire.
                const auto result = !enabled ? "off" : !bank ? "preparing" : !sound ? "unresolved" :
                    accepted ? "accepted" : "rejected";
                if (_reported < 64 && (_reported < 3 || _lastEvent != eventId || _lastResult != result)) {
                    ++_reported;
                    _lastEvent = eventId;
                    _lastResult = result;
                    std::ostringstream line;
                    line << "SAD ship shot event=0x" << std::hex << eventId << " speaker=" << result;
                    log(line.str());
                }
                return accepted;
            } catch (...) { return false; }
        }

    private:
        std::atomic<std::shared_ptr<const ShipSpeakerBank>> _bank{};
        std::array<std::uint32_t, 96> _seen{};
        std::size_t _count{}, _reported{};
        std::uint32_t _lastEvent{};
        std::string_view _lastResult{};
    };
}
