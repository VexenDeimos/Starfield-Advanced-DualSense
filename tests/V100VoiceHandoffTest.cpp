#include <StarfieldDualSense/ControllerSpeakerManager.h>
#include <StarfieldDualSense/DualModeSpeakerBackend.h>
#include <StarfieldDualSense/SpeakerInputActivity.h>
#include <StarfieldDualSense/SpeakerMixer.h>
#include <StarfieldDualSense/VoiceHandoff.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace sds;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
constexpr auto startTime = Clock::time_point{} + 5s;
constexpr std::size_t frames = 4800; // 100 ms at 48 kHz
int failures = 0;

void check(bool ok, std::string_view test)
{
    if (!ok) ++failures;
    std::cout << (ok ? "PASS " : "FAIL ") << test << '\n';
}

// Both channels identify the exact sample. A repeated start, missing tail or
// overlapping cue changes the comparison, even when audio remains audible.
StereoSpeakerFrame frame(std::size_t index)
{
    const float value = static_cast<float>(index + 1) / 8192.0F;
    return {value, -value};
}

PreparedSpeakerPcm sound()
{
    PreparedSpeakerPcm pcm;
    pcm.frames.assign(frames, {0.125F, 0.125F});
    return pcm;
}

struct Backend final : IControllerSpeakerBackend {
    SpeakerMixer mixer{0.8F}; // unity gain
    bool running = false;
    int starts = 0;
    void start() override { running = true; ++starts; }
    void stop() noexcept override { running = false; mixer.clear(); }
    void clearPlayback() noexcept override { mixer.clear(); }
    void clearCategory(SpeakerCategory category) noexcept override { (void)mixer.clearCategory(category); }
    bool active() const noexcept override { return running; }
    bool enqueue(const SpeakerCommand& command) noexcept override { return mixer.add(command); }
    bool enqueuePreparedPcm(const PreparedSpeakerPcm& pcm) noexcept override { return mixer.addPrepared(pcm); }
    bool replacePreparedPcm(PreparedSpeakerPcm pcm) noexcept override
    {
        mixer.clearPrepared(pcm.category);
        return mixer.addPrepared(pcm);
    }
    bool setPersistentPreparedPcm(PersistentPreparedSpeakerPcm pcm) noexcept override
    {
        return mixer.setPersistentPrepared(std::move(pcm));
    }
    bool clearPersistentPreparedPcm(std::uint64_t owner, bool force) noexcept override
    {
        return mixer.clearPersistentPrepared(owner, force);
    }
    bool renderMatches(std::size_t first, std::size_t count)
    {
        std::vector<StereoSpeakerFrame> block(count);
        mixer.render(block);
        for (std::size_t i = 0; i < count; ++i) {
            const auto expected = first + i < frames ? frame(first + i) : StereoSpeakerFrame{};
            if (block[i].left != expected.left || block[i].right != expected.right) return false;
        }
        return true;
    }
};

struct Fixture {
    ConnectionType transport;
    ControllerSpeakerLiveSettings settings{};
    bool focused = true;
    bool paused = false;
    VoiceHandoff handoff;
    Backend* current{};
    Backend* other{};
    std::unique_ptr<ControllerSpeakerManager> manager;

    explicit Fixture(ConnectionType connection) : transport(connection)
    {
        auto usb = std::make_unique<Backend>();
        auto bt = std::make_unique<Backend>();
        current = connection == ConnectionType::Usb ? usb.get() : bt.get();
        other = connection == ConnectionType::Usb ? bt.get() : usb.get();
        auto dual = std::make_unique<DualModeSpeakerBackend>(
            std::move(usb), std::move(bt), [this] { return transport == ConnectionType::Bluetooth; });
        settings.outputMode = SpeakerOutputMode::ControllerOnly;
        settings.radioOutput = VoiceOutputChoice::ControllerOnly;
        speakerInputActivity().setAutomatic(true);
        speakerInputActivity().dualSense(true, true);
        manager = std::make_unique<ControllerSpeakerManager>(Config{}, std::move(dual));
        manager->start();
        tick(false, 0ms);
    }

    void tick(bool pc, std::chrono::milliseconds elapsed, bool pending = false)
    {
        auto& activity = speakerInputActivity();
        activity.setAutomatic(settings.speakerAutoMuteKeyboardMouse);
        if (pc) activity.pc(true, true, true);
        else activity.dualSense(true, true);
        const auto live = handoff.update(settings, pc, transport, focused, paused, startTime + elapsed, pending);
        manager->applyLiveSettings(live);
    }

    bool startVoice(bool slate = true)
    {
        auto token = std::make_shared<VoiceSegment>();
        PreparedSpeakerPcm pcm;
        pcm.frames.reserve(frames);
        for (std::size_t i = 0; i < frames; ++i) pcm.frames.push_back(frame(i));
        pcm.exclusiveVoice = token;
        const bool ok = slate ? manager->submitCommittedSlate(std::move(pcm)) :
            manager->submitCaptured(std::move(pcm), SpeakerCategory::Radio, {}, true);
        if (!ok) return false;
        handoff.track(token, 100ms, transport, settings.speakerVoiceLanguage, slate, startTime);
        // The mixer should be the only remaining owner after submission.
        token.reset();
        return true;
    }

    bool stopped() const
    {
        // Automatic mute keeps the existing endpoint ready. Explicit master
        // off is still a hard shutdown. Never start a second device here.
        return !handoff.finishing() && current->running == settings.controllerSpeaker &&
               current->starts == 1 && current->renderMatches(frames, 32) && current->mixer.empty() &&
               !other->running && other->mixer.empty() && other->starts == 0;
    }
};

void completeSegment(ConnectionType connection)
{
    Fixture f(connection);
    const auto configured = f.settings;
    check(f.startVoice() && f.current->renderMatches(0, 1200), "first 25 ms start on the selected controller");
    PersistentPreparedSpeakerPcm loop;
    loop.owner = 9;
    loop.pcm = std::make_shared<PreparedSpeakerPcm>(sound());
    check(f.manager->submitCaptured(sound(), SpeakerCategory::Comms, {}) &&
          f.manager->submitCaptured(sound(), SpeakerCategory::Menu, {}) &&
          f.manager->setPersistentCaptured(loop, SpeakerCategory::Weapons),
          "queue other Comms, menu and looping weapon audio alongside the slate");
    f.tick(true, 25ms);
    check(f.handoff.finishing() && f.current->running && !f.manager->active() &&
          f.manager->outputMode() == SpeakerOutputMode::Both &&
          speakerInputActivity().hapticsSuppressed() && speakerInputActivity().triggersSuppressed(),
          "KB/M restores native routing and blocks new controller feedback immediately");
    bool blocked = true;
    for (const auto category : kSpeakerCategories) {
        if (f.manager->categoryEnabled(category) || f.manager->submitCaptured(sound(), category, {}, true))
            blocked = false;
    }
    check(blocked && !f.manager->setPersistentCaptured(loop, SpeakerCategory::Weapons),
          "every new category and persistent submission is rejected while finishing");
    check(f.current->renderMatches(1200, 1600) && f.current->mixer.persistentOwner() == 0,
          "only remaining voice frames survive, including when unrelated Comms were present");
    // Simulate transport buffering. A wall-clock estimate alone would clip this tail.
    f.tick(true, 190ms);
    check(f.handoff.finishing() && f.current->renderMatches(2800, 2016) && f.current->mixer.empty(),
          "buffered voice finishes once and is followed by silence");
    f.tick(true, 232ms);
    f.tick(true, 381ms);
    check(f.handoff.finishing() && f.current->running, "output grace starts when the mixer releases the segment");
    f.tick(true, 383ms);
    check(f.stopped() && f.settings == configured, "ordinary automatic mute resumes without changing settings");
    f.tick(false, 400ms);
    check(f.manager->active() && f.current->mixer.empty() && f.current->renderMatches(frames, 64) &&
          f.manager->submitCaptured(sound(), SpeakerCategory::ScannerUI, {}),
          "fresh controller input restores categories without replay");
    f.tick(true, 405ms);
    check(f.stopped(), "next KB/M switch mutes unrelated feedback immediately");
}

void rapidSwitches(ConnectionType connection)
{
    Fixture f(connection);
    check(f.startVoice() && f.current->renderMatches(0, 480), "start a new slate before rapid switches");
    f.tick(true, 10ms);
    check(f.handoff.finishing() && f.current->renderMatches(480, 480), "first switch preserves position");
    f.tick(false, 20ms);
    check(!f.handoff.finishing() && f.manager->active() && f.current->renderMatches(960, 480),
          "controller return during playback keeps the same cursor");
    f.tick(true, 30ms);
    check(f.handoff.finishing() && f.current->starts == 1 && f.current->renderMatches(1440, 3360),
          "second switch finishes the original segment without restarting the worker");
    f.tick(true, 100ms);
    f.tick(true, 260ms);
    check(f.stopped(), "rapid switching leaves no stale voice");
}

template <typename Change>
void cancel(ConnectionType connection, std::string_view reason, Change change)
{
    Fixture f(connection);
    const bool submitted = f.startVoice();
    f.tick(true, 10ms);
    const bool finishing = f.handoff.finishing();
    change(f);
    f.tick(true, 20ms);
    check(submitted && finishing && f.stopped(), reason);
}

void run(ConnectionType connection)
{
    std::cout << (connection == ConnectionType::Usb ? "USB" : "Bluetooth") << '\n';
    completeSegment(connection);
    {
        Fixture f(connection);
        auto& input = speakerInputActivity();
        const auto shot = [&] { return f.manager->submitCaptured(sound(), SpeakerCategory::Weapons, {}); };
        auto singleShot = [&] {
            std::vector<StereoSpeakerFrame> out(10);
            f.current->mixer.render(out);
            return std::all_of(out.begin(), out.end(), [](const auto& sample) {
                return sample.left == 0.125F && sample.right == 0.125F;
            });
        };
        f.tick(true, 10ms);
        check(!shot() && f.current->running && f.current->starts == 1,"mouse shot muted with output ready");
        input.dualSense(true, true);
        check(shot() && singleShot() && f.current->starts == 1, "first R2 clip before next tick starts exactly once");
        PersistentPreparedSpeakerPcm loop;
        loop.owner=1; loop.pcm=std::make_shared<PreparedSpeakerPcm>(sound());
        check(f.manager->setPersistentCaptured(loop, SpeakerCategory::Weapons), "queue a persistent loop");
        input.pc(true, true, true);
        input.dualSense(true, true);
        check(shot() && singleShot() && !f.current->mixer.persistentOwner(), "sub-buffer switch drops only old audio and loops");
        f.tick(true, 15ms);
        f.settings.speakerWeapons=false;
        f.tick(true, 20ms);
        input.dualSense(true,true);
        check(!shot(),"manual weapon mute survives first R2");
    }
    rapidSwitches(connection);
    {
        Fixture f(connection);
        f.tick(true, 1ms, true);
        check(f.handoff.finishingSlate() && f.manager->committedSlateAllowed() &&
              !f.manager->submitCommittedSlate(sound()) &&
              !f.manager->submitCaptured(sound(), SpeakerCategory::Comms, {}),
              "pending silent post retains the endpoint without admitting ordinary audio");
        check(f.startVoice() && f.handoff.renderingSlate() && f.current->renderMatches(0, frames),
              "a segment already posted silently survives KB/M during decode");
        f.tick(true, 120ms, true);
        check(f.handoff.finishingSlate() && !f.handoff.renderingSlate() &&
              f.startVoice() && f.current->renderMatches(0, frames),
              "an early native silent post can finish once after its predecessor");
        f.tick(true, 250ms);
        f.tick(true, 410ms);
        check(f.stopped() && !f.manager->committedSlateAllowed() && !f.startVoice(),
              "after handoff even a tagged late submission cannot reopen the endpoint");
    }
    {
        Fixture f(connection);
        f.tick(true, 1ms, true);
        f.paused = true;
        f.tick(true, 5ms, true);
        check(f.stopped() && !f.startVoice(), "pause cancels an in-flight decode before audio starts");
    }
    {
        Fixture f(connection);
        f.settings.outputMode = SpeakerOutputMode::Both;
        f.tick(false, 1ms);
        check(!f.manager->committedSlateAllowed() && !f.startVoice(),
              "Both never admits a stale controller-only segment");
    }
    cancel(connection, "master off cancels immediately", [](Fixture& f) { f.settings.controllerSpeaker = false; });
    cancel(connection, "Normal Speakers cancels immediately", [](Fixture& f) { f.settings.speakerComms = false; });
    cancel(connection, "Both cancels immediately", [](Fixture& f) { f.settings.outputMode = SpeakerOutputMode::Both; });
    cancel(connection, "language change cancels immediately", [](Fixture& f) {
        f.settings.speakerVoiceLanguage = SpeakerVoiceLanguage::French;
    });
    cancel(connection, "focus loss cancels immediately", [](Fixture& f) { f.focused = false; });
    cancel(connection, "slate pause cancels immediately", [](Fixture& f) { f.paused = true; });
    cancel(connection, "disconnect cancels immediately", [](Fixture& f) { f.transport = ConnectionType::Unknown; });
    cancel(connection, "transport change does not transfer old audio or start another backend", [](Fixture& f) {
        f.transport = f.transport == ConnectionType::Usb ? ConnectionType::Bluetooth : ConnectionType::Usb;
    });
    {
        Fixture f(connection);
        const bool started = f.startVoice();
        f.tick(true, 10ms);
        f.tick(true, 2099ms);
        const bool beforeTimeout = f.handoff.finishing();
        f.tick(true, 2101ms);
        check(started && beforeTimeout && f.stopped(), "watchdog bounds a stalled mixer to duration plus two seconds");
    }
    {
        Fixture f(connection);
        const bool started = f.startVoice();
        f.tick(true, 10ms);
        f.settings.speakerAutoMuteKeyboardMouse = false;
        f.tick(true, 20ms);
        check(started && !f.handoff.finishing() && f.manager->active() && f.current->renderMatches(0, 64) &&
              f.manager->submitCaptured(sound(), SpeakerCategory::Menu, {}),
              "opting out live restores ordinary controller playback while KB/M stays active");
    }
    {
        Fixture f(connection);
        f.settings.outputMode = SpeakerOutputMode::Both;
        f.tick(false, 0ms);
        const bool started = f.manager->submitCaptured(sound(), SpeakerCategory::Comms, {}, true);
        f.tick(true, 10ms);
        check(started && f.stopped(), "Both already has game audio and needs no controller tail");
    }
    {
        Fixture f(connection);
        const bool started = f.manager->submitCaptured(sound(), SpeakerCategory::Comms, {});
        f.tick(true, 10ms);
        check(started && f.stopped(), "untagged Comms alone cannot delay mute");
    }
    {
        Fixture f(connection);
        const bool finished = f.startVoice() && f.current->renderMatches(0, frames);
        f.tick(true, 105ms);
        check(finished && f.stopped(), "already completed audio never starts a new handoff");
    }
    {
        Fixture f(connection);
        const bool replaced = f.startVoice() &&
            f.manager->submitCaptured(sound(), SpeakerCategory::Comms, {}, true);
        f.tick(true, 25ms);
        check(replaced && f.stopped(), "a replaced slate cannot keep a different Comms cue alive");
    }
    {
        Fixture f(connection);
        f.settings.speakerComms = false;
        f.tick(false, 0ms);
        const bool started = f.startVoice(false);
        f.paused = true;
        f.tick(true, 10ms);
        check(started && f.handoff.finishing() && !f.handoff.finishingSlate() &&
              f.current->renderMatches(0, frames),
              "a slate pause cannot interrupt a separately routed radio voice");
    }
    {
        Fixture f(connection);
        const bool started = f.startVoice(false);
        f.settings.radioOutput = VoiceOutputChoice::NormalSpeakers;
        f.tick(true, 10ms);
        check(started && f.stopped(), "normal speakers cancels the radio handoff");
    }
    {
        Fixture f(connection);
        const bool started = f.startVoice();
        f.settings.radioOutput = VoiceOutputChoice::NormalSpeakers;
        f.tick(true, 10ms);
        check(started && f.handoff.finishingSlate() && f.current->renderMatches(0, frames),
              "a radio change leaves the current slate intact");
    }
}
}

int main()
{
    run(ConnectionType::Usb);
    run(ConnectionType::Bluetooth);
    return failures == 0 ? 0 : 1;
}
