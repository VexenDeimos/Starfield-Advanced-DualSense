#include <StarfieldDualSense/ControllerSpeakerManager.h>
#include <StarfieldDualSense/DualModeSpeakerBackend.h>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
int failures = 0;
void check(bool ok, std::string_view name) {
    std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
    if (!ok) ++failures;
}
struct FakeBackend final : sds::IControllerSpeakerBackend {
    bool running = false, available = true;
    int starts = 0, stops = 0, submissions = 0;
    mutable int activeQueries = 0;
    void start() override { if (!running) { running = true; ++starts; } }
    void stop() noexcept override { if (running) { running = false; ++stops; } }
    bool active() const noexcept override { ++activeQueries; return running && available; }
    bool enqueue(const sds::SpeakerCommand&) noexcept override { ++submissions; return running; }
    bool enqueuePreparedPcm(const sds::PreparedSpeakerPcm&) noexcept override { ++submissions; return running; }
    bool replacePreparedPcm(sds::PreparedSpeakerPcm) noexcept override { ++submissions; return running; }
    bool setPersistentPreparedPcm(sds::PersistentPreparedSpeakerPcm) noexcept override { ++submissions; return running; }
    bool clearPersistentPreparedPcm(std::uint64_t, bool) noexcept override { return running; }
};
void transportTest(bool initiallyBluetooth, bool availableAtStop, bool switchBeforeStop) {
    bool bluetooth = initiallyBluetooth;
    int transportQueries = 0;
    auto usb = std::make_unique<FakeBackend>();
    auto bt = std::make_unique<FakeBackend>();
    auto* u = usb.get(); auto* b = bt.get();
    auto backend = std::make_unique<sds::DualModeSpeakerBackend>(
        std::move(usb), std::move(bt), [&] { ++transportQueries; return bluetooth; });
    sds::ControllerSpeakerManager manager(sds::Config{}, std::move(backend), {});
    manager.start();
    auto* current = initiallyBluetooth ? b : u;
    auto* other = initiallyBluetooth ? u : b;
    check(current->running && !other->running, "initial transport selected");
    current->available = availableAtStop;
    if (switchBeforeStop) bluetooth = !bluetooth;
    const auto queries = transportQueries;
    const auto active = current->activeQueries + other->activeQueries;
    manager.stop();
    check(!u->running && !b->running && current->stops == 1, "shutdown stops existing worker even if endpoint unavailable");
    check(other->starts == 0 && queries == transportQueries, "shutdown never reselects or starts another transport");
    check(active == current->activeQueries + other->activeQueries, "shutdown never probes backend activity");
    check(!manager.active() && !manager.submitCaptured({}, sds::SpeakerCategory::Weapons, {}, false), "post-stop playback rejected");
    manager.stop();
    check(current->stops == 1, "repeated shutdown is harmless");
}
}
int main() {
    transportTest(true, true, false);
    transportTest(true, false, false);
    transportTest(true, true, true);
    transportTest(false, false, true);
    auto backend = std::make_unique<FakeBackend>(); auto* raw = backend.get();
    sds::Config config{}; config.controllerSpeaker = false;
    sds::ControllerSpeakerManager disabled(config, std::move(backend), {});
    disabled.start(); disabled.stop();
    check(raw->starts == 0 && !raw->running && !disabled.active(), "disabled speaker stays disabled during shutdown");
    return failures ? 1 : 0;
}
