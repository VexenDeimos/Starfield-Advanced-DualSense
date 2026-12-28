#pragma once

#include <StarfieldDualSense/Types.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string_view>

namespace sds
{
    // Phase 11 Build 1: observation only. Do not transform controller input.
    // The full USB and enhanced BT reports have a common motion payload.
    // Keep counts raw until physical axis and cadence validation is complete.
    struct GyroSensorSample
    {
        std::array<std::int16_t, 3> gyro{};
        std::array<std::int16_t, 3> accel{};
        std::uint32_t timestamp{};
    };

    [[nodiscard]] constexpr std::optional<GyroSensorSample> decodeGyroSensorReport(
        ControllerType type, ConnectionType transport,
        std::span<const std::uint8_t> report) noexcept
    {
        if (type != ControllerType::DualSense && type != ControllerType::DualSenseEdge)
            return std::nullopt;
        std::size_t off{};
        if (transport == ConnectionType::Usb && report.size() == 64 && report[0] == 0x01)
            off = 1;
        else if (transport == ConnectionType::Bluetooth && report.size() == 78 && report[0] == 0x31)
            off = 2;
        else
            return std::nullopt;
        const auto i16 = [&](std::size_t pos) constexpr noexcept {
            const auto u = static_cast<std::int32_t>(report[pos]) |
                (static_cast<std::int32_t>(report[pos + 1]) << 8);
            return static_cast<std::int16_t>(u >= 32768 ? u - 65536 : u);
        };
        GyroSensorSample sample{};
        for (std::size_t i = 0; i < 3; ++i) {
            sample.gyro[i] = i16(off + 15 + i * 2);
            sample.accel[i] = i16(off + 21 + i * 2);
        }
        for (std::size_t i = 0; i < 4; ++i)
            sample.timestamp |= static_cast<std::uint32_t>(report[off + 27 + i]) << (i * 8);
        return sample;
    }

    class GyroSensorProbe
    {
    public:
        using Clock = std::chrono::steady_clock;
        void reset() noexcept { *this = GyroSensorProbe{}; }

        template<class Log>
        void report(ControllerType type, ConnectionType transport,
            std::span<const std::uint8_t> report, const TouchState& input,
            Clock::time_point now, Log& log) noexcept
        {
            const auto sample = decodeGyroSensorReport(type, transport, report);
            if (!sample) return;
            if (!_ready || _transport != transport || _type != type) {
                reset();
                _transport = transport;
                _type = type;
                _ready = true;
                writeReady(*sample, log);
            }
            // No capture outside a deliberate physical L2 hold; release,
            // focus loss, or a disconnected/gapped stream discards the window.
            if (input.l2 < 32) {
                clearWindow();
                return;
            }
            if (_previous && (now < _last || now - _last > std::chrono::milliseconds(500)))
                clearWindow();
            if (!_count) _start = now;
            if (_previous) {
                const std::uint32_t delta = sample->timestamp - *_previous;
                if (!delta) {
                    ++_duplicates;
                } else if (delta > 750000u) {
                    ++_gaps;
                } else {
                    if (!_timed || delta < _minDelta) _minDelta = delta;
                    if (!_timed || delta > _maxDelta) _maxDelta = delta;
                    _deltaSum += delta;
                    ++_timed;
                }
            }
            _previous = sample->timestamp;
            _last = now;
            for (std::size_t i = 0; i < 3; ++i) {
                add(i, sample->gyro[i]);
                add(i + 3, sample->accel[i]);
            }
            ++_count;
            if (now - _start >= std::chrono::seconds(1)) {
                writeWindow(now, log);
                // Keep timestamp continuity between adjacent windows only.
                const auto last = _previous;
                clearWindow();
                _previous = last;
                _last = now;
            }
        }

        void suspendCapture() noexcept { clearWindow(); }

    private:
        [[nodiscard]] const char* path() const noexcept {
            return _transport == ConnectionType::Usb ? "USB" : "BT";
        }
        template<class Log>
        static void send(Log& log, const char* message, int count, std::size_t capacity) noexcept {
            if (count > 0 && static_cast<std::size_t>(count) < capacity) {
                try { log(std::string_view(message, static_cast<std::size_t>(count))); }
                catch (...) {} // Diagnostics must never affect physical input.
            }
        }
        template<class Log>
        void writeReady(const GyroSensorSample& sample, Log& log) const noexcept {
            char msg[320]{};
            const int count = std::snprintf(msg, sizeof(msg),
                "GYRO PHASE11 B1: READY transport=%s model=%s report=full gyro=%d/%d/%d accel=%d/%d/%d tick=%u capture=physical-L2 observation-only",
                path(), _type == ControllerType::DualSenseEdge ? "Edge" : "DualSense",
                static_cast<int>(sample.gyro[0]), static_cast<int>(sample.gyro[1]), static_cast<int>(sample.gyro[2]),
                static_cast<int>(sample.accel[0]), static_cast<int>(sample.accel[1]), static_cast<int>(sample.accel[2]),
                static_cast<unsigned>(sample.timestamp));
            send(log, msg, count, sizeof(msg));
        }
        void add(std::size_t index, std::int16_t value) noexcept {
            if (!_count || value < _min[index]) _min[index] = value;
            if (!_count || value > _max[index]) _max[index] = value;
            _sum[index] += value;
        }
        template<class Log>
        void writeWindow(Clock::time_point now, Log& log) const noexcept {
            char msg[720]{};
            const auto avg = [&](std::size_t i) noexcept {
                return static_cast<double>(_sum[i]) / static_cast<double>(_count);
            };
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - _start).count();
            const double tickMean = _timed ? static_cast<double>(_deltaSum) / _timed : 0.0;
            const int count = std::snprintf(msg, sizeof(msg),
                "GYRO PHASE11 B1: WINDOW transport=%s model=%s elapsedMs=%lld samples=%u "
                "gyroMin=%d/%d/%d gyroMax=%d/%d/%d gyroMean=%.1f/%.1f/%.1f "
                "accelMin=%d/%d/%d accelMax=%d/%d/%d accelMean=%.1f/%.1f/%.1f "
                "tickDeltaMin=%u tickDeltaMax=%u tickDeltaMean=%.1f timed=%u duplicate=%u gap=%u lastTick=%u",
                path(), _type == ControllerType::DualSenseEdge ? "Edge" : "DualSense",
                static_cast<long long>(elapsed), static_cast<unsigned>(_count),
                _min[0], _min[1], _min[2], _max[0], _max[1], _max[2], avg(0), avg(1), avg(2),
                _min[3], _min[4], _min[5], _max[3], _max[4], _max[5], avg(3), avg(4), avg(5),
                static_cast<unsigned>(_minDelta), static_cast<unsigned>(_maxDelta), tickMean,
                static_cast<unsigned>(_timed), static_cast<unsigned>(_duplicates), static_cast<unsigned>(_gaps),
                static_cast<unsigned>(_previous.value_or(0)));
            send(log, msg, count, sizeof(msg));
        }
        void clearWindow() noexcept {
            _count = _duplicates = _gaps = _timed = _minDelta = _maxDelta = 0;
            _deltaSum = 0;
            _sum = {};
            _min = {};
            _max = {};
            _previous.reset();
            _start = _last = {};
        }

        bool _ready{};
        ControllerType _type{};
        ConnectionType _transport{};
        std::uint32_t _count{}, _duplicates{}, _gaps{}, _timed{}, _minDelta{}, _maxDelta{};
        std::uint64_t _deltaSum{};
        std::array<std::int64_t, 6> _sum{};
        std::array<std::int16_t, 6> _min{}, _max{};
        std::optional<std::uint32_t> _previous{};
        Clock::time_point _start{}, _last{};
    };
}
