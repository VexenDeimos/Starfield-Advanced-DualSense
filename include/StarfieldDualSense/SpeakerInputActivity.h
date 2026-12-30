#pragma once

#include <StarfieldDualSense/Types.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <string_view>

namespace sds
{
    enum class SpeakerInputSource : std::uint8_t { DualSense, KeyboardMouse };

    // Starfield can see the native USB trigger before SAD drains the HID
    // report. Only a new, enabled attack from the verified DualSense delegate
    // can give the pad priority. This never creates a weapon or input event.
    [[nodiscard]] constexpr bool freshUsbR2(bool gamepad, unsigned code,
        std::string_view action, bool disabled, float value, float held,
        unsigned device, bool bluetoothReplay) noexcept
    {
        return gamepad && code == 10u && action == "PrimaryAttack" && !disabled &&
            value > 0.0F && value <= 1.0F && held == 0.0F && device != 0 && !bluetoothReplay;
    }

    // Physical input selects feedback independently of glyph presentation.
    class SpeakerInputActivity
    {
    public:
        void setAutomatic(bool enabled) noexcept
        {
            if (_automatic.exchange(enabled,std::memory_order_acq_rel)!=enabled) {
                if (enabled && source() == SpeakerInputSource::KeyboardMouse)
                    _speakerMuteEpoch.fetch_add(1, std::memory_order_release);
                _epoch.fetch_add(1,std::memory_order_release);
            }
        }
        // Feedback switches are independent from speaker routing. Physical
        // source tracking continues even when any individual switch is off.
        void setFeedbackAutomatic(bool haptics, bool triggers) noexcept
        {
            const bool previous = _hapticsAutomatic.exchange(haptics, std::memory_order_acq_rel);
            if (haptics && !previous && source() == SpeakerInputSource::KeyboardMouse)
                _hapticMuteEpoch.fetch_add(1, std::memory_order_release);
            _triggersAutomatic.store(triggers, std::memory_order_release);
        }
        [[nodiscard]] bool hapticsSuppressed() const noexcept
        {
            return _hapticsAutomatic.load(std::memory_order_acquire) && source() == SpeakerInputSource::KeyboardMouse;
        }
        // Separate from the speaker decode epoch. Invalidate finite vibration
        // even if both device transitions occur between worker polls.
        [[nodiscard]] std::uint64_t hapticMuteEpoch() const noexcept
        {
            return _hapticMuteEpoch.load(std::memory_order_acquire);
        }
        [[nodiscard]] bool triggersSuppressed() const noexcept
        {
            return _triggersAutomatic.load(std::memory_order_acquire) && source() == SpeakerInputSource::KeyboardMouse;
        }
        void pc(bool physical, bool meaningful, bool focused) noexcept
        {
            if (physical && meaningful && focused) publish(SpeakerInputSource::KeyboardMouse);
        }
        // The game can consume physical keyboard packets via Raw Input even
        // when the low-level keyboard hook observes no corresponding event.
        // Require a device-backed make event, reject SAD's SendInput tag and
        // reject releases, invalid keys, device-less and unfocused packets.
        [[nodiscard]] bool rawKeyboard(bool deviceBacked, bool selfTagged, bool validMake, bool focused) noexcept
        {
            const bool accepted = deviceBacked && !selfTagged && validMake && focused;
            pc(deviceBacked && !selfTagged, validMake, focused);
            return accepted;
        }
        void dualSense(bool meaningful, bool focused) noexcept
        {
            if (meaningful && focused) publish(SpeakerInputSource::DualSense);
        }
        [[nodiscard]] SpeakerInputSource source() const noexcept { return _source.load(std::memory_order_acquire); }
        [[nodiscard]] std::uint64_t epoch() const noexcept { return _epoch.load(std::memory_order_acquire); }
        // Unlike the voice decode epoch, this invalidates ordinary samples
        // only when a mute begins, even if the pad returns within one buffer.
        [[nodiscard]] std::uint64_t speakerMuteEpoch() const noexcept
        {
            return _speakerMuteEpoch.load(std::memory_order_acquire);
        }
        [[nodiscard]] bool suppressed() const noexcept
        {
            return _automatic.load(std::memory_order_acquire) && source() == SpeakerInputSource::KeyboardMouse;
        }
    private:
        void publish(SpeakerInputSource next) noexcept
        {
            const auto previous = _source.exchange(next,std::memory_order_acq_rel);
            if (previous != next && next == SpeakerInputSource::KeyboardMouse &&
                _hapticsAutomatic.load(std::memory_order_acquire))
                _hapticMuteEpoch.fetch_add(1, std::memory_order_release);
            if (previous!=next && _automatic.load(std::memory_order_acquire)) {
                if (next == SpeakerInputSource::KeyboardMouse)
                    _speakerMuteEpoch.fetch_add(1, std::memory_order_release);
                _epoch.fetch_add(1,std::memory_order_release);
            }
        }
        std::atomic<std::uint64_t> _epoch{0};
        std::atomic<std::uint64_t> _speakerMuteEpoch{0};
        std::atomic<std::uint64_t> _hapticMuteEpoch{0};
        std::atomic_bool _automatic{true};
        std::atomic_bool _hapticsAutomatic{true};
        std::atomic_bool _triggersAutomatic{true};
        std::atomic<SpeakerInputSource> _source{SpeakerInputSource::DualSense};
    };

    inline SpeakerInputActivity& speakerInputActivity() noexcept
    {
        static SpeakerInputActivity activity;
        return activity;
    }

    // One detector per physical HID reader. A report is not by itself input:
    // idle traffic, drift, held buttons, releases and reconnection baselines
    // must not steal control back from a keyboard/mouse.
    class SpeakerPhysicalInput
    {
    public:
        void reset() noexcept { _known = false; }
        [[nodiscard]] bool observe(const TouchState& state, std::uint8_t edgeButtons, bool focused) noexcept
        {
            if (!focused) { reset(); return false; }
            const auto buttons = buttonMask(state);
            const std::array<int, 6> axes{state.leftX,state.leftY,state.rightX,state.rightY,state.l2,state.r2};
            if (!_known) {
                _known = true;
                _axes = axes;
                _previous = state;
                _buttons = buttons;
                _edge = edgeButtons;
                return false;
            }
            bool activity = (buttons & ~_buttons) != 0 || (edgeButtons & ~_edge) != 0 ||
                (state.dpad < 8 && state.dpad != _previous.dpad) ||
                movedTouch(state.first,_previous.first) || movedTouch(state.second,_previous.second);
            // Accumulate intentional analog displacement from the last accepted
            // anchor, not the last report, so slow deliberate movement counts.
            // A recenter is not a new action. Deadzone rejects small stick drift.
            for (std::size_t i=0;i<axes.size();++i) {
                const int center=i<4?128:0;
                const int threshold=i<4?20:12;
                const int step=i<4?10:8;
                if (std::abs(axes[i]-center) <= threshold) {
                    _axes[i]=axes[i];
                } else if ((axes[i]-center)*(_axes[i]-center)<0 ||
                    std::abs(axes[i]-center) >= std::abs(_axes[i]-center)+step) {
                    activity=true;
                    _axes[i]=axes[i];
                } else if (std::abs(axes[i]-center)<std::abs(_axes[i]-center)) {
                    // Releasing or returning toward neutral is not takeover.
                    _axes[i]=axes[i];
                }
            }
            _previous=state;
            _buttons=buttons;
            _edge=edgeButtons;
            return activity;
        }
    private:
        static std::uint32_t buttonMask(const TouchState& s) noexcept
        {
            const std::array buttons{s.square,s.cross,s.circle,s.triangle,s.l1,s.r1,s.l2Button,s.r2Button,
                s.create,s.options,s.l3,s.r3,s.ps,s.click,s.mute};
            std::uint32_t mask=0;
            for(std::size_t i=0;i<buttons.size();++i) if(buttons[i]) mask|=1u<<i;
            return mask;
        }
        static bool movedTouch(const TouchPoint& next,const TouchPoint& old) noexcept
        {
            return next.down && (!old.down || next.id!=old.id ||
                std::abs(static_cast<int>(next.x)-old.x)>=5 ||
                std::abs(static_cast<int>(next.y)-old.y)>=5);
        }
        bool _known=false;
        std::array<int,6> _axes{};
        TouchState _previous{};
        std::uint32_t _buttons=0;
        std::uint8_t _edge=0;
    };
}
