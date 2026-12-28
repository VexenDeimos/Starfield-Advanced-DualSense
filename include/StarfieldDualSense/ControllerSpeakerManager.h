#pragma once

#include <StarfieldDualSense/Config.h>
#include <StarfieldDualSense/ControllerSpeakerLiveSettings.h>
#include <StarfieldDualSense/IControllerSpeakerBackend.h>
#include <StarfieldDualSense/SpeakerTypes.h>
#include <StarfieldDualSense/Types.h>

#include <functional>
#include <memory>
#include <mutex>
#include <string_view>

namespace sds
{
    class ControllerSpeakerManager
    {
    public:
        using LogCallback = std::function<void(std::string_view)>;

        ControllerSpeakerManager(
            Config config,
            std::unique_ptr<IControllerSpeakerBackend> backend,
            LogCallback log = {});
        ~ControllerSpeakerManager();

        void start();
        void stop() noexcept;
        void applyLiveSettings(ControllerSpeakerLiveSettings settings) noexcept;
        void setSpeakerVolume(float volume) noexcept;
        [[nodiscard]] SpeakerOutputMode outputMode() const noexcept;
        [[nodiscard]] SpeakerOutputMode radioOutputMode() const noexcept;
        [[nodiscard]] SpeakerVoiceLanguage voiceLanguage() const noexcept;
        [[nodiscard]] bool categoryEnabled(SpeakerCategory category) const noexcept;
        [[nodiscard]] float landVehicleVolume() const noexcept;
        [[nodiscard]] bool handle(GameEvent event) noexcept;
        [[nodiscard]] bool submitCaptured(
            PreparedSpeakerPcm pcm,
            SpeakerCategory category,
            CapturedSoundIdentity identity,
            bool replaceExisting = false) noexcept;
        [[nodiscard]] bool committedSlateAllowed() const noexcept;
        [[nodiscard]] bool submitCommittedSlate(PreparedSpeakerPcm pcm) noexcept;
        [[nodiscard]] bool setPersistentCaptured(
            PersistentPreparedSpeakerPcm voice,
            SpeakerCategory category, bool customWeapon = false) noexcept;
        [[nodiscard]] bool clearPersistentCaptured(std::uint64_t owner, bool force = false) noexcept;
        [[nodiscard]] bool active() const noexcept;

    private:
        void log(std::string_view message) const noexcept;

        // Weapon profiles can share decoded samples. Keep a distinct control
        // for custom mappings while preserving the existing Weapons mute gate.
        static constexpr std::size_t customSlot = kSpeakerCategories.size();
        using Levels = std::array<std::atomic<float>, customSlot + 1>;
        std::shared_ptr<Levels> _levels{ std::make_shared<Levels>() };
        void publishLevels(const ControllerSpeakerLiveSettings& live) noexcept;
        [[nodiscard]] SpeakerLevel levelFor(SpeakerCategory category, bool customWeapon = false) const noexcept;

        Config _config{};
        ControllerSpeakerLiveSettings _live{};
        std::unique_ptr<IControllerSpeakerBackend> _backend{};
        LogCallback _log{};
        mutable std::mutex _stateMutex{};
        bool _started{ false };
    };
}