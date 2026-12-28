#pragma once

#include <StarfieldDualSense/Config.h>
#include <StarfieldDualSense/ControllerLiveSettings.h>
#include <StarfieldDualSense/EventQueue.h>
#include <StarfieldDualSense/IControllerBackend.h>

#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>

namespace sds
{
    enum class ControllerRuntimeMode
    {
        Full,
        PresenceOnly,
    };

    class ControllerManager
    {
    public:
        using BackendFactory = std::function<std::unique_ptr<IControllerBackend>()>;
        using LogCallback = std::function<void(std::string_view)>;
        using RightTriggerObserver = std::function<void(
            std::uint8_t,
            std::chrono::steady_clock::time_point)>;

        ControllerManager(
            Config config,
            BackendFactory backendFactory,
            LogCallback log = {},
            std::chrono::milliseconds reconnectInterval = std::chrono::milliseconds(2000),
            std::chrono::milliseconds outputRefreshInterval = std::chrono::milliseconds(8),
            RightTriggerObserver rightTriggerObserver = {},
            ControllerRuntimeMode runtimeMode = ControllerRuntimeMode::Full);
        ~ControllerManager();

        ControllerManager(const ControllerManager&) = delete;
        ControllerManager& operator=(const ControllerManager&) = delete;

        void start();
        void stop() noexcept;
        void applyLiveSettings(ControllerLiveSettings settings) noexcept;
        void applyBluetoothPowerSettings(
            bool powerOffOnExit,
            bool idleTimeoutEnabled,
            float idleTimeoutMinutes) noexcept;
        void requestBluetoothPowerOffOnStop() noexcept;
        void setControllerSpeakerRoutingEnabled(bool enabled) noexcept;
        [[nodiscard]] bool pulseBluetoothRumble(
            std::uint8_t left,
            std::uint8_t right,
            std::chrono::milliseconds duration) noexcept;
        [[nodiscard]] bool setBluetoothContinuousRumble(
            std::uint8_t left,
            std::uint8_t right) noexcept;
        [[nodiscard]] bool enqueue(GameEvent event);
        [[nodiscard]] std::optional<InputAction> tryPopInputAction();
        [[nodiscard]] std::optional<ControllerInputSnapshot> latestInputSnapshot() const noexcept;
        [[nodiscard]] bool connected() const noexcept { return _connected.load(); }
        [[nodiscard]] bool bluetoothTransport() const noexcept { return _bluetoothTransport.load(); }

    private:
        void run() noexcept;
        void log(std::string_view message) const noexcept;
        [[nodiscard]] ControllerLiveSettings snapshotLiveSettings() const noexcept;
        bool queueInputAction(InputAction action);

        Config _config{};
        ControllerLiveSettings _liveSettings{};
        mutable std::mutex _liveSettingsMutex{};
        BackendFactory _backendFactory{};
        LogCallback _log{};
        std::chrono::milliseconds _reconnectInterval{ 2000 };
        std::chrono::milliseconds _outputRefreshInterval{ 8 };
        RightTriggerObserver _rightTriggerObserver{};
        ControllerRuntimeMode _runtimeMode{ ControllerRuntimeMode::Full };
        EventQueue<256> _events{};
        std::mutex _inputActionsMutex{};
        std::deque<InputAction> _inputActions{};

        mutable std::mutex _latestInputMutex{};
        std::optional<TouchState> _latestInputState{};
        std::uint64_t _latestInputGeneration{ 0 };
        mutable std::mutex _bluetoothRumbleMutex{};
        std::uint8_t _bluetoothRumbleLeft{ 0 };
        std::uint8_t _bluetoothRumbleRight{ 0 };
        std::chrono::steady_clock::time_point _bluetoothRumbleUntil{};
        std::uint64_t _bluetoothRumbleGeneration{ 0 };
        std::uint64_t _bluetoothRumbleMuteEpoch{ 0 };
        std::uint8_t _bluetoothContinuousLeft{ 0 };
        std::uint8_t _bluetoothContinuousRight{ 0 };
        std::thread _worker{};
        std::atomic<bool> _running{ false };
        std::atomic<bool> _stopRequested{ false };
        std::atomic<bool> _connected{ false };
        std::atomic<bool> _bluetoothTransport{ false };

        std::atomic<bool> _bluetoothPowerOffOnExit{ true };
        std::atomic<bool> _bluetoothIdleTimeoutEnabled{ true };
        std::atomic<float> _bluetoothIdleTimeoutMinutes{ 15.0F };
        std::atomic<bool> _bluetoothPowerOffOnStopRequested{ false };

        std::atomic<bool> _desiredSpeakerRouting{ true };
        std::atomic<std::uint64_t> _speakerRoutingGeneration{ 0 };
    };
}
