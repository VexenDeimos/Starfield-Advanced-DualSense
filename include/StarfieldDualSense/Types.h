#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <string>

namespace sds
{
    enum class ControllerType : std::uint8_t
    {
        Unknown,
        DualSense,
        DualSenseEdge
    };

    enum class ConnectionType : std::uint8_t
    {
        Unknown,
        Usb,
        Bluetooth,
        Virtual
    };

    struct Capabilities
    {
        bool adaptiveTriggers{ false };
        bool lightbar{ false };
        bool touchpadInput{ false };
        bool advancedHaptics{ false };
        bool controllerSpeaker{ false };
        bool bluetoothTransport{ false };
    };

    struct Color
    {
        std::uint8_t r{ 0 };
        std::uint8_t g{ 0 };
        std::uint8_t b{ 0 };

        friend constexpr bool operator==(const Color&, const Color&) = default;
    };

    enum class TriggerEffectMode : std::uint8_t
    {
        Off,
        ContinuousResistance,
        SectionResistance,
        EffectEx,
        Calibrate,
        PositionalResistance,
        WeaponBreak
    };

    struct TriggerEffect
    {
        TriggerEffectMode mode{ TriggerEffectMode::Off };
        std::uint8_t startPosition{ 0 };
        std::uint8_t endPosition{ 0 };
        std::uint8_t force{ 0 };
        bool keepEffect{ false };
        std::uint8_t beginForce{ 0 };
        std::uint8_t middleForce{ 0 };
        std::uint8_t endForce{ 0 };
        std::uint8_t frequency{ 0 };
        // Ten travel zones, each 0 (off) or 1..8 (resistance).
        std::array<std::uint8_t, 10> resistanceZones{};

        friend constexpr bool operator==(const TriggerEffect&, const TriggerEffect&) = default;
    };

    struct TouchPoint
    {
        std::uint16_t x{ 0 };
        std::uint16_t y{ 0 };
        std::uint8_t id{ 0 };
        bool down{ false };

        friend constexpr bool operator==(const TouchPoint&, const TouchPoint&) = default;
    };

    struct TouchState
    {
        TouchPoint first{};
        TouchPoint second{};

        std::uint8_t leftX{ 128 };
        std::uint8_t leftY{ 128 };
        std::uint8_t rightX{ 128 };
        std::uint8_t rightY{ 128 };

        std::uint8_t l2{ 0 };
        std::uint8_t r2{ 0 };
        std::uint8_t dpad{ 8 };

        bool square{ false };
        bool cross{ false };
        bool circle{ false };
        bool triangle{ false };

        bool l1{ false };
        bool r1{ false };
        bool l2Button{ false };
        bool r2Button{ false };

        bool create{ false };
        bool options{ false };
        bool l3{ false };
        bool r3{ false };

        bool ps{ false };
        bool click{ false };
        bool mute{ false };
        // Normalized DualSense battery state from the common
        // USB/Bluetooth input-report status byte.
        std::uint8_t batteryPercent{ 0 };
        std::uint8_t batteryStatus{ 0xFF };
        bool batteryKnown{ false };
        bool batteryCharging{ false };
        bool batteryFull{ false };


        friend constexpr bool operator==(const TouchState&, const TouchState&) = default;
    };

    struct ControllerInputSnapshot
    {
        TouchState state{};
        std::uint64_t generation{ 0 };
    };

    enum class TouchGesture : std::uint8_t
    {
        None,
        ClickPressed,
        ClickReleased,
        SwipeLeft,
        SwipeRight,
        SwipeUp,
        SwipeDown,
        LeftClick,
        RightClick,
        RightHold,
        CreatePressed
    };

    enum class InputAction : std::uint8_t
    {
        OpenInventory,
        OpenMissions,
        OpenDataMenu,
        OpenSkills,
        OpenMap,
        OpenPowers,
        OpenPhotoMode,
        TogglePOV,
        UsePower
    };

    enum class GameEventType : std::uint8_t
    {
        WeaponEquipped,
        WeaponFired,
        ReloadCompleted,
        MeleeSwing,
        MeleeImpact,
        AimStarted,
        AimStopped,
        PlayerHealthChanged,
        MenuOpened,
        MenuClosed,
        GamePaused,
        GameUnpaused,
        Shutdown,
        IncomingDamage,
        ShipPilotEntered,
        ShipPilotExited,
        ShipPilotInvalidated,
        ShipPilotResumed,
        ShipBallisticWeaponFired,
        ShipLaserWeaponFired,
        ShipLaserWeaponStopped,
        ShipParticleWeaponFired,
        ShipMissileWeaponFired,
        ShipEMWeaponFired,
        ShipTouchdown,
        ShipLaunchLandingHapticsStarted,
        ShipLaunchLandingHapticsStopped,
        LandVehicleContextEntered,
        LandVehicleContextExited,
        LandVehicleAuthorityAcquired,
        LandVehicleAuthorityReleased,
        LandVehicleBoostStarted,
        LandVehicleTouchdown,
        LandVehicleGunFired,
        LandVehicleAimStarted,
        LandVehicleAimStopped,
        ShipHealthChanged,
        ShipLaunchLandingLightbarStarted,
        ShipLaunchLandingLightbarStopped,
        ShipLightbarSeatEntered,
        ShipLightbarSeatExited,
        L2WeaponUnequipped,
        L2EquipmentSnapshot,
        ShipL2WeaponFired,
        L2ReloadStarted,
        L2ReloadEnded,
        ShipTriggerSeatStateChanged
    };

    // Internal GameEvent.value encoding for ShipTriggerSeatStateChanged.
    enum class ShipTriggerSeatState : std::uint8_t { Unseated, SeatedStationary, SeatedFlight };

    struct GameEvent
    {
        GameEventType type{ GameEventType::Shutdown };
        float value{ 0.0F };
        std::uint32_t formId{ 0 };
        std::array<char, 96> text{};
        std::chrono::steady_clock::time_point when{ std::chrono::steady_clock::now() };
        // Preserve raw equip identity for L2-only TOML aliases; R2 keeps text.
        std::array<char, 96> l2Identity{};
        // A mouse shot must not gain trigger recoil if a pad wakes before dequeue.
        bool suppressFireTrigger{false};
    };

    struct DeviceIdentity
    {
        ControllerType type{ ControllerType::Unknown };
        ConnectionType connection{ ConnectionType::Unknown };
        std::uint16_t vendorId{ 0 };
        std::uint16_t productId{ 0 };
        std::uint16_t inputReportLength{ 0 };
        std::wstring path{};

        [[nodiscard]] constexpr bool supported() const noexcept
        {
            return type != ControllerType::Unknown;
        }
    };

    enum class MuteLed : std::uint8_t
    {
        Unmanaged = 0,
        Off = 1,
        On = 2
    };

    struct OutputState
    {
        Color lightbar{};
        TriggerEffect leftTrigger{};
        TriggerEffect rightTrigger{};
        std::uint8_t playerLeds{ 0 };
        bool disableLeds{ false };
        MuteLed muteLed{ MuteLed::Unmanaged };
    };

    struct EffectState
    {
        OutputState output{};
        bool transientTriggerActive{ false };
        std::chrono::steady_clock::time_point transientUntil{};
    };
}
