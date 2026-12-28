#pragma once
#include <StarfieldDualSense/GyroSettings.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>

namespace sds {
    [[nodiscard]] inline bool gyroLandAxisNeutral(std::uint8_t raw) noexcept {
        return std::abs(static_cast<int>(raw)-128)<=12;
    }

    struct LandStick {
        float x{}, y{};
    };

    // Recheck the latest physical axes at dispatch. The Bluetooth snapshot
    // can be newer than the frame sampled by the game job.
    [[nodiscard]] inline LandStick mergeGyroLandStick(
        std::uint8_t rawX, std::uint8_t rawY, LandStick physical, float steering, float drive) noexcept
    {
        const bool useX=steering!=0.0F && gyroLandAxisNeutral(rawX);
        const bool useY=drive!=0.0F && gyroLandAxisNeutral(rawY);
        if (useX) physical.x=steering;
        if (useY) physical.y=drive;
        // Bound a fully synthetic diagonal to the native stick circle.
        // Keep the existing physical + gyro mix unchanged on either axis.
        if (useX && useY) {
            const float length=std::sqrt(steering*steering+drive*drive);
            if (length>1.0F) {
                physical.x/=length;
                physical.y/=length;
            }
        }
        return physical;
    }

    struct LandTiltDrive {
        using Clock=std::chrono::steady_clock;
        float output{};
        float pitch{};
        bool armed{}, pitchValid{};
        std::optional<Clock::time_point> steadySince{};
        float candidate{}, lastInstant{};
        bool rejected{}, waitingForLevel{};

        // Ordinary BT startup must not learn a held forward or reverse
        // command during a later pause. Explicit recenter keeps the full
        // B4 grip range for players who prefer a steeper resting angle.
        static constexpr float kBluetoothAutoLimit=25.0F;

        void cancel() noexcept { *this={}; }

        // A short acceleration spike gives us no usable direction for this
        // sample. Drop the output and history, retaining only permission to
        // drive. The mailbox revokes that too on a real gap or override.
        void skipSample() noexcept {
            const bool wasArmed=armed;
            cancel();
            armed=wasArmed;
            rejected=true;
        }

        // A wheel rotation mixes gravity X and Y but preserves their combined
        // length. Measuring pitch against that length keeps roll out of drive.
        static float pitchDegrees(const std::array<std::int16_t,3>& a) noexcept {
            const float x=a[0], y=a[1], z=a[2];
            return std::atan2(z,std::sqrt(x*x+y*y))*57.29577951F;
        }

        void update(const std::array<float,3>& gravity, const std::array<std::int16_t,3>& raw,
            bool xFree, bool yFree, const GyroSettings& settings, float dt, Clock::time_point now,
            std::optional<float>& center, bool bluetoothAuto) noexcept
        {
            output=0.0F;
            if (!settings.landTiltDrive || !yFree) {
                cancel();
                return;
            }
            // Filter the pitch angle itself. Averaging gravity vectors first
            // shortens their horizontal projection on fast countersteering
            // and would produce a drive request at constant pitch.
            // The top edge tipping away increases Z. Near either pole the
            // Y component can cross zero, even when drive should stay full.
            // Saturate through the pole instead of disarming or folding back.
            float instant=pitchDegrees(raw);
            if (raw[1]<=0) {
                if (std::fabs(instant)<60.0F) {
                    skipSample(); // sideways or inverted, orientation ambiguous
                    return;
                }
                instant=std::copysign(90.0F,instant);
            }
            rejected=false;
            waitingForLevel=false;
            const bool hadPitch=pitchValid;
            const float previous=lastInstant;
            lastInstant=instant;
            const float alpha=dt/(settings.landSmoothingMs*0.001F+dt);
            pitch=pitchValid ? pitch+alpha*(instant-pitch) : instant;
            pitchValid=true;
            if (!center) {
                // Only learn from an upright, unsteered pose. Check both
                // readings so a lagging filter cannot hide an active tilt.
                waitingForLevel=bluetoothAuto && (std::fabs(instant)>kBluetoothAutoLimit ||
                    std::fabs(pitch)>kBluetoothAutoLimit);
                if (waitingForLevel || !xFree || raw[1]<=0 || gravity[1]<=0.0F ||
                    std::fabs(gravity[0])>0.22F*gravity[1] || std::fabs(pitch)>65.0F ||
                    std::fabs(instant-pitch)>3.0F) {
                    steadySince.reset();
                    return;
                }
                // The original 350 ms window restarted repeatedly during
                // slow hand settling. Use a short bounded window on BT.
                const auto dwell=std::chrono::milliseconds(bluetoothAuto?180:350);
                const float tolerance=bluetoothAuto?2.5F:2.0F;
                if (!steadySince || std::fabs(pitch-candidate)>tolerance) {
                    candidate=pitch;
                    steadySince=now;
                    return;
                }
                if (now-*steadySince<dwell) return;
                center=pitch;
                steadySince.reset();
                armed=true;
                return;
            }
            const float dead=settings.landDriveDeadzoneDegrees;
            if (!armed) {
                // After a genuine interruption, the player must return to
                // neutral. A quick crossing between consecutive valid samples
                // counts. Do not require a timed hold or a settled filter.
                const bool crossed=hadPitch && (instant-*center)*(previous-*center)<0.0F;
                if (std::fabs(instant-*center)<=dead || crossed) {
                    armed=true;
                    pitch=*center; // no residual command on the rearm report
                }
                return;
            }
            // Positive native left Y is stick up (forward). Negative is reverse.
            const float delta=pitch-*center;
            const float magnitude=std::fabs(delta);
            if (magnitude<=dead) return;
            const float amount=std::min(1.0F,(magnitude-dead)/(settings.landFullDriveDegrees-dead));
            output=std::copysign(amount*settings.landMaximumDrive,delta)*
                (settings.landInvertDrive?-1.0F:1.0F);
        }
    };
}
