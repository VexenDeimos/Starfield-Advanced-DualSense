#pragma once
#include <StarfieldDualSense/GyroSensorProbe.h>
#include <StarfieldDualSense/GyroSettings.h>
#include <StarfieldDualSense/GyroLandDrive.h>
#include <StarfieldDualSense/GyroWeaponState.h>
#include <cmath>
#include <mutex>

namespace sds
{
    // Angular rate to native Look stick. No mouse or keyboard events.
    // The game-facing consumer owns context and the HID worker owns samples.
    enum class GyroAimReason : std::uint8_t {
        NoTransport, NoReport, ContextBlocked, HostStale, HostGap,
        SensorGap, Released, WaitRelease, L2Threshold, StickPriority, Active, Disabled, ActivationOff, WeaponHolstered, WeaponFists, WeaponUnknown, AwaitingSample, ScopeFade
    };
    [[nodiscard]] inline const char* gyroAimReasonName(GyroAimReason reason) noexcept {
        switch (reason) {
        case GyroAimReason::NoTransport: return "NO_TRANSPORT";
        case GyroAimReason::NoReport: return "NO_REPORT";
        case GyroAimReason::ContextBlocked: return "CONTEXT_BLOCKED";
        case GyroAimReason::HostStale: return "HOST_STALE";
        case GyroAimReason::HostGap: return "HOST_GAP";
        case GyroAimReason::SensorGap: return "SENSOR_GAP";
        case GyroAimReason::Released: return "L2_RELEASED";
        case GyroAimReason::WaitRelease: return "WAIT_RELEASE";
        case GyroAimReason::L2Threshold: return "L2_THRESHOLD";
        case GyroAimReason::StickPriority: return "STICK_PRIORITY";
        case GyroAimReason::Active: return "ACTIVE";
        case GyroAimReason::Disabled: return "DISABLED";
        case GyroAimReason::ActivationOff: return "ACTIVATION_OFF";
        case GyroAimReason::WeaponHolstered: return "WEAPON_HOLSTERED";
        case GyroAimReason::WeaponFists: return "WEAPON_FISTS";
        case GyroAimReason::WeaponUnknown: return "WEAPON_UNKNOWN";
        case GyroAimReason::ScopeFade: return "SCOPE_FADE";
        case GyroAimReason::AwaitingSample: return "AWAITING_SAMPLE";
        }
        return "UNKNOWN";
    }
    enum class GyroControlContext : std::uint8_t { OnFoot, ShipFlight, LandVehicle };
    [[nodiscard]] inline const char* gyroControlContextName(GyroControlContext c) noexcept {
        switch(c) {
        case GyroControlContext::ShipFlight: return "SHIP_FLIGHT";
        case GyroControlContext::LandVehicle: return "LAND_VEHICLE";
        default: return "ON_FOOT";
        }
    }
    struct GyroAimFrame
    {
        float x{}, y{}, steering{}, drive{};
        float drivePitch{}, driveCenter{};
        bool driveCalibrated{}, driveArmed{};
        const char* driveState{"OFF"};
        std::array<std::int16_t,3> driveAccel{};
        bool fresh{}, held{}, physicalNeutral{}, armed{};
        bool rightNeutral{};
        std::uint8_t rawLeftX{128}, rawLeftY{128};
        bool edgeHold{}, edgeToggled{};
        GyroWeaponState weaponState{GyroWeaponState::Unknown};
        GyroControlContext context{GyroControlContext::OnFoot};
        GyroActivationMode activationMode{GyroActivationMode::Aim};
        std::uint8_t rawL2{};
        std::int64_t ageUs{-1};
        GyroAimReason reason{GyroAimReason::NoTransport};
        [[nodiscard]] bool lookMoving() const noexcept { return x != 0.0F || y != 0.0F; }
        [[nodiscard]] bool landMoving() const noexcept { return steering!=0.0F || drive!=0.0F; }
        [[nodiscard]] bool moving() const noexcept { return lookMoving() || landMoving(); }
    };

    class GyroAimMailbox
    {
    public:
        using Clock = std::chrono::steady_clock;
        static inline constexpr auto kFreshness = std::chrono::milliseconds(75);
        static inline constexpr float kDeadband = 65.0F;
        static inline constexpr float kRateScale = 1.0F / 1000.0F;

        void configure(const GyroSettings& settings) noexcept {
            const std::scoped_lock lock(_mutex);
            if (_settings==settings) return;
            if (!settings.enabled || !settings.landVehicleGyro || !settings.landTiltDrive)
                forgetLandCenter();
            _settings=settings;
            for (auto& s:_slots) s.stop(GyroAimReason::WaitRelease);
        }

        void recenterLandTilt() noexcept {
            const std::scoped_lock lock(_mutex);
            _landCenter.reset();
            _manualLandRecenter=true;
            for (auto& s:_slots) s.tilt.cancel();
        }

        [[nodiscard]] bool needsWeaponDrawnState() noexcept {
            const std::scoped_lock lock(_mutex);
            return _settings.enabled && _settings.activation==GyroActivationMode::WeaponDrawn;
        }

        // Edge mapping owns down/up deduplication and release barriers.
        // Toggle in Aim mode adds free aiming; in Always or WeaponDrawn mode
        // it pauses/resumes automatic activation.
        // Hold temporarily requests gyro regardless of mode or toggle state.
        // Neither may override the global switch or gameplay gate.
        void edgeAction(ConnectionType transport, bool toggle, bool down) noexcept {
            const int i=slot(transport);
            if(i<0) return;
            const std::scoped_lock lock(_mutex);
            auto& s=_slots[i];
            if(!toggle && !down) {
                s.edgeHold=false;
                if(!requested(s)) {s.held=false;s.clearRate();}
                return;
            }
            if(!down || !contextEnabled(s) || !s.eligible || s.scopeFade || !s.seen) return;
            if(toggle) s.edgeToggled=!s.edgeToggled;
            else s.edgeHold=true;
            if(!requested(s)) {s.held=false;s.clearRate();}
        }
        void cancelEdge(ConnectionType transport) noexcept {
            const int i=slot(transport);
            if(i<0) return;
            const std::scoped_lock lock(_mutex);
            auto& s=_slots[i];
            if(s.edgeHold || s.edgeToggled) {
                s.edgeHold=s.edgeToggled=false;
                s.held=false;
                s.clearRate();
            }
        }

        void report(ControllerType type, ConnectionType transport,
            std::span<const std::uint8_t> bytes, const TouchState& input,
            std::optional<Clock::time_point> testTime = std::nullopt) noexcept
        {
            const int index = slot(transport);
            const auto sensor = decodeGyroSensorReport(type, transport, bytes);
            if (index < 0 || !sensor) return;
            const std::scoped_lock lock(_mutex);
            // Both writer and reader sample the clock while holding the
            // mailbox lock. Calling the clock before the lock can present
            // a freshly published HID sample as being from the future.
            const auto now = testTime.value_or(Clock::now());
            auto& s = _slots[index];
            if (s.seen && now < s.received) return; // ignore older writer
            if (s.seen && now - s.received > kFreshness)
                s.stop(GyroAimReason::HostGap);
            s.seen = true;
            s.received = now;
            s.rawL2 = input.l2;
            const int rightX = static_cast<int>(input.rightX) - 128;
            const int rightY = static_cast<int>(input.rightY) - 128;
            s.rightNeutral = rightX*rightX + rightY*rightY <= 12*12;
            s.rawLeftX=input.leftX;
            s.rawLeftY=input.leftY;
            s.rawAccel=sensor->accel;
            s.leftHorizontalNeutral=gyroLandAxisNeutral(input.leftX);
            s.leftVerticalNeutral=gyroLandAxisNeutral(input.leftY);
            if (!s.eligible) { s.stop(GyroAimReason::ContextBlocked); return; }
            if (!contextEnabled(s)) { s.stop(GyroAimReason::Disabled); return; }
            // Vehicle sources require recent game-facing context authority.
            // A live HID stream alone cannot keep a stale vehicle lease alive.
            if (s.context!=GyroControlContext::OnFoot && now-s.contextAt>kFreshness) {
                s.stop(GyroAimReason::ContextBlocked); return;
            }
            // Independent physical-L2 hysteresis. A new eligible report with L2
            // released rearms ADS. Manual Hold and Always do not require L2.
            if(input.l2<32) {s.armed=true;s.l2Held=false;}
            else if(s.armed && input.l2>=64) s.l2Held=true;
            // A scope fade can start partway through a pull. Track L2 above
            // but never integrate motion while the scope is obscured.
            if (s.scopeFade) return;
            // Track gravity even while not aiming, so an activation starts with
            // a settled estimate. Reject acceleration far from one g.
            const bool land=s.context==GyroControlContext::LandVehicle;
            const bool validGravity=s.updateGravity(*sensor,land?_settings.landSmoothingMs:50.0F);
            if (!requested(s)) {
                s.held=false;s.clearRate();
                return;
            }
            s.held=true;
            if (!land && !s.rightNeutral) { s.clearRate(); return; }
            if (land) {
                // Only a fresh, advancing gravity sample can keep drive live.
                // A brief jolt must not turn into a permanent neutral lock.
                if (!s.leftVerticalNeutral) s.tilt.cancel();
                if (s.previousTick && now-s.landSampleTime>kFreshness) s.clearRate();
                if (!validGravity) {
                    s.landReady=false;
                    if (sensor->accel==std::array<std::int16_t,3>{}) {
                        s.gravityValid=false;
                        s.clearRate();
                    } else {
                        s.tilt.skipSample();
                    }
                    return;
                }
            }
            if (!s.previousTick) {
                s.landSampleTime=now;
                s.previousTick = sensor->timestamp;
                return;
            }
            const std::uint32_t ticks = sensor->timestamp - *s.previousTick;
            s.previousTick = sensor->timestamp;
            if (!ticks) return;
            if (ticks > 300000u) { s.stop(GyroAimReason::SensorGap); return; }
            const float dt = static_cast<float>(ticks) / 3000000.0F;
            if (land) {
                s.landReady=true;
                s.landSampleTime=now;
                const bool bluetoothAuto=transport==ConnectionType::Bluetooth && !_manualLandRecenter;
                s.tilt.update(s.gravity,sensor->accel,s.leftHorizontalNeutral,s.leftVerticalNeutral,
                    _settings,dt,now,_landCenter,bluetoothAuto);
                if (_landCenter) _manualLandRecenter=false;
                return;
            }
            const bool ship=s.context==GyroControlContext::ShipFlight;
            const float smoothing=ship?_settings.shipSmoothingMs:_settings.smoothingMs;
            const float alpha = dt / (smoothing*0.001F + dt);
            float yaw=-static_cast<float>(sensor->gyro[1]);
            float pitch=static_cast<float>(sensor->gyro[0]); // validated B4 sign
            if(s.context==GyroControlContext::OnFoot && _settings.aimingSpace==GyroAimingSpace::Gravity && s.gravityValid) {
                const auto& g=s.gravity;
                const float gx=g[0],gy=g[1],gz=g[2];
                const float axisLength=std::sqrt(gy*gy+gz*gz);
                // World yaw is rotation around estimated vertical; pitch uses
                // the controller's local X projected into the horizontal plane.
                // Fall back to local axes near a degenerate vertical X axis.
                if(axisLength>0.15F) {
                    yaw=-(sensor->gyro[0]*gx+sensor->gyro[1]*gy+sensor->gyro[2]*gz);
                    pitch=(sensor->gyro[0]*(1.0F-gx*gx)-sensor->gyro[1]*gx*gy-
                        sensor->gyro[2]*gx*gz)/axisLength;
                }
            }
            s.filteredX += alpha * (yaw - s.filteredX);
            s.filteredY += alpha * (pitch - s.filteredY);
        }

        // Called once per runtime tick. Changing transport or blocking the
        // gameplay gate cancels motion; a physical neutral L2 report rearms.
        [[nodiscard]] GyroAimFrame frame(ConnectionType transport, bool eligible,
            std::optional<Clock::time_point> testTime = std::nullopt,
            GyroWeaponState weaponState=GyroWeaponState::Unknown,
            GyroControlContext context=GyroControlContext::OnFoot,
            bool scopeFade=false) noexcept
        {
            const std::scoped_lock lock(_mutex);
            const auto now = testTime.value_or(Clock::now());
            const int index = eligible ? slot(transport) : -1;
            // The gate can temporarily identify menus as OnFoot. Forget
            // the driving position only on a confirmed gameplay transition.
            if (index>=0 && context!=GyroControlContext::LandVehicle) forgetLandCenter();
            for (int i = 0; i < 2; ++i) {
                if (i != index) {
                    _slots[i].eligible = false;
                    _slots[i].stop(GyroAimReason::ContextBlocked);
                }
            }
            // Return physical freshness even when blocked, for USB neutral.
            const int requestedSlot = slot(transport);
            if (requestedSlot < 0) return {};
            auto& s = _slots[requestedSlot];
            // An earlier consumer timestamp (e.g. a delayed runtime job)
            // is not evidence of stale input. Clamp age to zero. Runtime
            // uses the under-lock clock above; this also protects tests
            // and any delayed explicit timestamp caller.
            const auto age = now < s.received ? Clock::duration::zero() : now - s.received;
            const bool fresh = s.seen && age <= kFreshness;
            if (!fresh) s.stop(s.seen ? GyroAimReason::HostStale : GyroAimReason::NoReport);
            if (s.context!=context) {
                // A flight/vehicle/on-foot transition cancels all previous
                // motion, activation and filter history before new HID samples.
                s.stop(GyroAimReason::ContextBlocked);
                s.context=context;
            }
            s.eligible = eligible;
            s.contextAt = now;
            // A short on-foot scope transition is a blank frame, not a
            // release. Never grant an unarmed trigger permission to resume.
            // Clear both ends so motion resumes only from new sensor samples.
            const bool fading = eligible && context==GyroControlContext::OnFoot && scopeFade;
            if (s.scopeFade != fading) {
                s.scopeFade = fading;
                s.held = false;
                s.clearRate();
            }
            // Only game-facing runtime publishes draw state; HID never calls
            // game code. Revoke and neutralize on the same frame as sheathing,
            // even if no new HID report has arrived.
            const auto publishedWeapon=eligible && fresh && context==GyroControlContext::OnFoot && _settings.enabled &&
                _settings.activation==GyroActivationMode::WeaponDrawn ? weaponState : GyroWeaponState::Unknown;
            if(s.weaponState!=publishedWeapon) {
                s.weaponState=publishedWeapon;
                if(!requested(s)) {s.held=false;s.clearRate();}
            }
            GyroAimFrame f{};
            f.weaponState=s.weaponState;
            f.context=s.context;
            f.activationMode=context==GyroControlContext::OnFoot?_settings.activation:GyroActivationMode::Always;
            f.fresh = fresh;
            const bool land=context==GyroControlContext::LandVehicle;
            f.physicalNeutral = fresh && (land ?
                (s.leftHorizontalNeutral || (_settings.landTiltDrive && s.leftVerticalNeutral)) :
                s.rightNeutral);
            f.rightNeutral=fresh && s.rightNeutral;
            if (land && _settings.landTiltDrive) {
                f.driveCalibrated=_landCenter.has_value();
                f.driveCenter=_landCenter.value_or(0.0F);
                f.drivePitch=s.tilt.pitch;
                f.driveArmed=s.tilt.armed;
                f.driveAccel=s.rawAccel;
                if (!eligible || !fresh || !contextEnabled(s) || !requested(s)) f.driveState="BLOCKED";
                else if (!s.leftVerticalNeutral) f.driveState="STICK_Y";
                else if (s.tilt.rejected) f.driveState="REJECTED";
                else if (!s.landReady) f.driveState="WAIT_SENSOR";
                else if (s.tilt.waitingForLevel) f.driveState="WAIT_LEVEL";
                else if (!f.driveCalibrated) f.driveState=_manualLandRecenter?"RECENTER":"LEARNING";
                else if (!f.driveArmed) f.driveState="WAIT_NEUTRAL";
                else if (s.tilt.output>0.0F) f.driveState="FORWARD";
                else if (s.tilt.output<0.0F) f.driveState="REVERSE";
                else f.driveState="NEUTRAL";
            }
            f.rawLeftX=s.rawLeftX;
            f.rawLeftY=s.rawLeftY;
            f.held = s.eligible && !s.scopeFade && fresh && contextEnabled(s) && s.held && requested(s);
            f.edgeHold=s.edgeHold; f.edgeToggled=s.edgeToggled;
            f.armed = s.armed;
            f.rawL2 = s.rawL2;
            if (s.seen) f.ageUs = std::chrono::duration_cast<std::chrono::microseconds>(age).count();
            if (!eligible) f.reason = GyroAimReason::ContextBlocked;
            else if (!fresh) f.reason = s.lastStop;
            else if (!contextEnabled(s)) f.reason=GyroAimReason::Disabled;
            else if (s.scopeFade) f.reason = GyroAimReason::ScopeFade;
            else if (!requested(s) && context!=GyroControlContext::OnFoot) f.reason=GyroAimReason::ActivationOff;
            else if (!requested(s) && _settings.activation!=GyroActivationMode::Aim) {
                if(s.edgeToggled || _settings.activation==GyroActivationMode::Always) f.reason=GyroAimReason::ActivationOff;
                else if(s.weaponState==GyroWeaponState::Holstered) f.reason=GyroAimReason::WeaponHolstered;
                else if(s.weaponState==GyroWeaponState::Fists) f.reason=GyroAimReason::WeaponFists;
                else f.reason=GyroAimReason::WeaponUnknown;
            }
            else if (!requested(s) && s.rawL2 < 32) f.reason = GyroAimReason::Released;
            else if (!requested(s) && !s.armed) f.reason =
                s.lastStop == GyroAimReason::HostStale || s.lastStop == GyroAimReason::HostGap ||
                s.lastStop == GyroAimReason::SensorGap ? s.lastStop : GyroAimReason::WaitRelease;
            else if (!s.held) f.reason = requested(s) ? GyroAimReason::AwaitingSample : GyroAimReason::L2Threshold;
            else if (!f.physicalNeutral) f.reason = GyroAimReason::StickPriority;
            else f.reason = GyroAimReason::Active;
            if (f.held && land) {
                if (s.leftHorizontalNeutral) f.steering=landSteering(s);
                if (s.leftVerticalNeutral && s.landReady) f.drive=s.tilt.output;
            } else if (f.held && f.physicalNeutral) {
                const bool ship=context==GyroControlContext::ShipFlight;
                const float deadzone=ship?_settings.shipDeadzone:_settings.deadzone;
                const float maximum=ship?_settings.shipMaximumSpeed:_settings.maximumSpeed;
                f.x = shape(s.filteredX,ship?_settings.shipHorizontalSensitivity:_settings.horizontalSensitivity,deadzone,maximum)*
                    ((ship?_settings.shipInvertHorizontal:_settings.invertHorizontal)?-1.0F:1.0F);
                f.y = shape(s.filteredY,ship?_settings.shipVerticalSensitivity:_settings.verticalSensitivity,deadzone,maximum)*
                    ((ship?_settings.shipInvertVertical:_settings.invertVertical)?-1.0F:1.0F);
                const float magnitude = std::sqrt(f.x*f.x + f.y*f.y);
                if (magnitude > maximum) {
                    f.x *= maximum / magnitude;
                    f.y *= maximum / magnitude;
                }
            }
            return f;
        }

        void suspend(ConnectionType transport) noexcept
        {
            const int index = slot(transport);
            if (index < 0) return;
            const std::scoped_lock lock(_mutex);
            _slots[index] = {};
        }

    private:
        struct State {
            bool eligible{}, seen{}, armed{}, held{}, rightNeutral{}, leftHorizontalNeutral{}, leftVerticalNeutral{};
            bool scopeFade{};
            LandTiltDrive tilt{};
            std::array<std::int16_t,3> rawAccel{};
            Clock::time_point landSampleTime{};
            std::uint8_t rawLeftX{128}, rawLeftY{128};
            bool l2Held{},edgeHold{},edgeToggled{},gravityValid{},landReady{};
            GyroControlContext context{GyroControlContext::OnFoot};
            Clock::time_point contextAt{};
            GyroWeaponState weaponState{GyroWeaponState::Unknown};
            std::array<float,3> gravity{};
            std::optional<std::uint32_t> gravityTick{};
            bool updateGravity(const GyroSensorSample& sample,float smoothingMs) noexcept {
                const float x=sample.accel[0],y=sample.accel[1],z=sample.accel[2];
                const float length=std::sqrt(x*x+y*y+z*z);
                if(length<4096.0F || length>12288.0F) {
                    if(gravityTick && sample.timestamp-*gravityTick>750000u) {gravityValid=false;gravityTick.reset();}
                    return false;
                }
                const std::array<float,3> direction{x/length,y/length,z/length};
                const auto ticks=gravityTick?sample.timestamp-*gravityTick:0u;
                gravityTick=sample.timestamp;
                if(!gravityValid || ticks>750000u) {gravity=direction;gravityValid=true;return true;}
                if(!ticks) return true;
                // Context-specific gravity filter, independent of USB/BT cadence.
                const float dt=static_cast<float>(ticks)/3000000.0F;
                const float a=dt/(smoothingMs*0.001F+dt);
                for(std::size_t i=0;i<3;++i) gravity[i]+=a*(direction[i]-gravity[i]);
                const float n=std::sqrt(gravity[0]*gravity[0]+gravity[1]*gravity[1]+gravity[2]*gravity[2]);
                if(n>0.001F) for(auto& v:gravity) v/=n;
                else gravity=direction;
                return true;
            }
            std::uint8_t rawL2{};
            GyroAimReason lastStop{GyroAimReason::WaitRelease};
            Clock::time_point received{};
            std::optional<std::uint32_t> previousTick{};
            float filteredX{}, filteredY{};
            void clearRate() noexcept {
                previousTick.reset();
                landReady=false;
                tilt.cancel();
                filteredX = filteredY = 0.0F;
            }
            void stop(GyroAimReason reason) noexcept {
                lastStop = reason;
                armed = held = l2Held = edgeHold = edgeToggled = gravityValid = false;
                gravityTick.reset();
                weaponState=GyroWeaponState::Unknown;
                clearRate();
            }
        };
        static int slot(ConnectionType t) noexcept {
            if (t == ConnectionType::Usb) return 0;
            if (t == ConnectionType::Bluetooth) return 1;
            return -1;
        }
        bool contextEnabled(const State& s) const noexcept {
            return _settings.enabled && (s.context==GyroControlContext::OnFoot ||
                (s.context==GyroControlContext::ShipFlight && _settings.shipGyro) ||
                (s.context==GyroControlContext::LandVehicle && _settings.landVehicleGyro));
        }
        float landSteering(const State& s) const noexcept {
            if(!s.landReady || !s.gravityValid) return 0.0F;
            const float gx=s.gravity[0],gy=s.gravity[1];
            // Wheel posture: face nearly vertical, controller top upward.
            // Reject ambiguous flat/upside-down postures. At upright, center
            // is absolute so no sensor integration drift or accumulated turn.
            if(gy<=0.0F || gx*gx+gy*gy<0.1225F) return 0.0F;
            constexpr float radiansPerDegree=0.01745329252F;
            const float angle=std::atan2(-gx,gy);
            const float magnitude=std::fabs(angle);
            const float dead=_settings.landDeadzoneDegrees*radiansPerDegree, full=_settings.landFullTurnDegrees*radiansPerDegree;
            if(magnitude<=dead) return 0.0F;
            const float rate=std::min((magnitude-dead)/(full-dead)*_settings.landSensitivity,_settings.landMaximumSteering);
            return std::copysign(rate,angle)*(_settings.landInvertSteering?-1.0F:1.0F);
        }
        bool requested(const State& s) const noexcept {
            if(!contextEnabled(s)) return false;
            if(s.context!=GyroControlContext::OnFoot) return s.edgeHold || !s.edgeToggled;
            // Physical L2 remains the independent gate only for Aim. In
            // WeaponDrawn the actual drawn state covers hip-fire and ADS.
            switch(_settings.activation) {
            case GyroActivationMode::Always: return s.edgeHold || !s.edgeToggled;
            case GyroActivationMode::WeaponDrawn:
                return s.edgeHold || (!s.edgeToggled && s.weaponState==GyroWeaponState::Drawn);
            case GyroActivationMode::Aim: return s.edgeHold || s.edgeToggled || s.l2Held;
            }
            return false;
        }
        static float shape(float rate,float sensitivity,float deadzone,float maximum) noexcept {
            const float magnitude = std::fabs(rate);
            if (magnitude <= deadzone) return 0.0F;
            const float scaled = (magnitude - deadzone) * kRateScale * sensitivity;
            // Retain B4's per-axis cap as well as its radial cap.
            return std::copysign(std::min(scaled,maximum), rate);
        }
        // One physical controller can change transport without changing the
        // neutral pose. No drive command or armed flag crosses the handoff.
        void forgetLandCenter() noexcept {
            _landCenter.reset();
            _manualLandRecenter=false;
        }
        std::optional<float> _landCenter{};
        bool _manualLandRecenter{};
        GyroSettings _settings{};
        std::mutex _mutex{};
        std::array<State, 2> _slots{};
    };

    inline GyroAimMailbox& gyroAimMailbox() noexcept
    {
        static GyroAimMailbox mailbox;
        return mailbox;
    }
}
