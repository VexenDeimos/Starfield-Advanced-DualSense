#include <StarfieldDualSense/ControllerManager.h>
#include <StarfieldDualSense/SpeakerInputActivity.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <string_view>
#include <thread>

namespace {
using namespace sds;
using namespace std::chrono_literals;
int failures=0;
void check(bool ok, const char* name) {
    std::cout << (ok?"PASS ":"FAIL ") << name << '\n';
    if (!ok) ++failures;
}
template<class F> bool wait(F pred) {
    const auto end=std::chrono::steady_clock::now()+1s;
    do { if(pred()) return true; std::this_thread::sleep_for(5ms); }
    while(std::chrono::steady_clock::now()<end);
    return pred();
}
struct State {
    std::atomic_bool connected{false};
    std::atomic_bool bt{false};
    std::mutex mutex;
    OutputState output{};
    std::atomic<unsigned> motor{0};
    std::atomic_bool speaker{false};
    std::atomic_bool fireOnMutedFrame{false}, firstShotQueued{false};
    std::atomic<unsigned> hardTargetKicks{0};
    std::function<bool()> firstShot;
    OutputState snapshot() { std::scoped_lock lock(mutex); return output; }
};
GameEvent confirmedShot() {
    GameEvent event{.type=GameEventType::WeaponFired};
    constexpr std::string_view marker="WeaponFire";
    std::copy(marker.begin(),marker.end(),event.text.begin());
    return event;
}
class Backend final : public IControllerBackend {
public:
    explicit Backend(std::shared_ptr<State> state) : state(std::move(state)) {}
    bool connect() override { state->connected=true; return true; }
    void disconnect() noexcept override { state->connected=false; }
    bool connected() const noexcept override { return state->connected; }
    DeviceIdentity identity() const override {
        return {.type=ControllerType::DualSenseEdge,.connection=state->bt?ConnectionType::Bluetooth:ConnectionType::Usb};
    }
    Capabilities capabilities() const noexcept override {
        return {.adaptiveTriggers=true,.lightbar=true,.controllerSpeaker=true,.bluetoothTransport=state->bt};
    }
    std::optional<TouchState> pollTouch() override { return std::nullopt; }
    bool setLightbar(Color c) override { std::scoped_lock lock(state->mutex); state->output.lightbar=c; return true; }
    bool setTriggers(const TriggerEffect& l,const TriggerEffect& r) override {
        std::scoped_lock lock(state->mutex); state->output.leftTrigger=l; state->output.rightTrigger=r; return true;
    }
    bool setOutputState(const OutputState& output) override {
        const bool fireNow=output.rightTrigger.mode==TriggerEffectMode::Off &&
            state->fireOnMutedFrame.exchange(false);
        {
            std::scoped_lock lock(state->mutex);
            const auto& r2=output.rightTrigger;
            if (r2.mode==TriggerEffectMode::EffectEx && r2.frequency==38 &&
                state->output.rightTrigger!=r2) ++state->hardTargetKicks;
            state->output=output;
        }
        // Publish the handoff and the real marker together between worker passes.
        // No timing race between two test threads and no polling for a short pulse.
        if (fireNow) state->firstShotQueued=state->firstShot();
        return true;
    }
    bool setCompatibleRumble(std::uint8_t left,std::uint8_t right) override {
        state->motor=static_cast<unsigned>(left)+static_cast<unsigned>(right); return true;
    }
    bool setControllerSpeakerRoutingEnabled(bool enabled) noexcept override { state->speaker=enabled; return true; }
    void resetOutputs() noexcept override { state->motor=0; std::scoped_lock lock(state->mutex); state->output={}; }
private:
    std::shared_ptr<State> state;
};
void transport(bool bluetooth) {
    auto& activity=speakerInputActivity();
    activity.setAutomatic(false); // Speaker opt-out should not affect feedback.
    activity.setFeedbackAutomatic(true,true);
    activity.dualSense(true,true);
    auto state=std::make_shared<State>();
    state->bt=bluetooth;
    Config cfg{};
    std::atomic_bool mouseFirst{true};
    ControllerManager worker(cfg,[state]{return std::make_unique<Backend>(state);},{},20ms,5ms);
    state->firstShot=[&]{
        if (mouseFirst.load()) {
            const bool accepted = worker.enqueue(confirmedShot());
            activity.dualSense(true,true);
            return accepted;
        }
        activity.dualSense(true,true);
        return worker.enqueue(confirmedShot());
    };
    worker.start();
    check(wait([&]{return worker.connected();}),"worker attaches fake transport");
    worker.setControllerSpeakerRoutingEnabled(true);
    GameEvent closeMenu{.type=GameEventType::MenuClosed};
    constexpr std::string_view menu="MainMenu";
    std::copy(menu.begin(),menu.end(),closeMenu.text.begin());
    check(worker.enqueue(closeMenu),"main menu close accepted");
    check(worker.enqueue({.type=GameEventType::PlayerHealthChanged,.value=0.7F}),"health event accepted");
    GameEvent equip{.type=GameEventType::WeaponEquipped};
    constexpr std::string_view weapon="Hard Target";
    std::copy(weapon.begin(),weapon.end(),equip.text.begin());
    check(worker.enqueue(equip),"equip event accepted");
    check(wait([&]{return state->snapshot().rightTrigger.mode!=TriggerEffectMode::Off && state->speaker;}),"enabled trigger and speaker route applied");
    const auto original=state->snapshot();
    if(bluetooth) {
        check(worker.pulseBluetoothRumble(140,100,800ms),"finite Bluetooth pulse admitted");
        check(wait([&]{return state->motor>0;}),"finite Bluetooth pulse reaches output");
    }
    activity.pc(true,true,true);
    check(wait([&]{auto out=state->snapshot();return out.leftTrigger.mode==TriggerEffectMode::Off && out.rightTrigger.mode==TriggerEffectMode::Off && state->motor==0;}),"PC input neutralizes trigger and rumble outputs");
    check(state->snapshot().lightbar==original.lightbar && state->speaker,"lightbar and independent speaker route preserved");
    if(bluetooth) {
        check(!worker.pulseBluetoothRumble(140,100,800ms),"muted Bluetooth rejects finite pulse");
        check(worker.setBluetoothContinuousRumble(50,40),"muted continuous update remains available for restoration");
        std::this_thread::sleep_for(30ms);
        check(state->motor==0,"continuous Bluetooth remains silent while PC active");
        check(worker.setBluetoothContinuousRumble(0,0),"continuous stop recorded while muted");
    }
    activity.dualSense(true,true);
    check(wait([&]{return state->snapshot().rightTrigger==original.rightTrigger;}),"controller restores configured trigger profile");
    if(bluetooth) {
        std::this_thread::sleep_for(30ms);
        check(state->motor==0,"cancelled finite pulse does not replay");
        check(worker.pulseBluetoothRumble(100,80,800ms),"new controller pulse accepted");
        check(wait([&]{return state->motor>0;}),"new controller pulse reaches output");
    }
    activity.pc(true,true,true);
    check(wait([&]{return state->snapshot().rightTrigger.mode==TriggerEffectMode::Off;}),"PC mute established before first-shot test");
    state->fireOnMutedFrame=true;
    check(worker.enqueue({.type=GameEventType::PlayerHealthChanged,.value=0.5F}),"queue mouse shot immediately before pad wake");
    check(wait([&]{return state->firstShotQueued && state->snapshot().rightTrigger==original.rightTrigger;}) &&
        state->hardTargetKicks==0, "a queued mouse shot cannot kick on controller return");
    mouseFirst=false;
    state->firstShotQueued=false;
    activity.pc(true,true,true);
    check(wait([&]{return state->snapshot().rightTrigger.mode==TriggerEffectMode::Off;}),"mute again before R2");
    state->fireOnMutedFrame=true;
    check(worker.enqueue({.type=GameEventType::PlayerHealthChanged,.value=0.4F}),"request a worker frame while muted");
    check(wait([&]{return state->firstShotQueued && state->snapshot().rightTrigger==original.rightTrigger;}),
        "first shot queued and normal trigger resistance restored");
    check(state->hardTargetKicks==1,bluetooth ? "BT first shot after mouse gives one Hard Target kick" :
                                               "USB first shot after mouse gives one Hard Target kick");
    const auto firstCount=state->hardTargetKicks.load();
    check(worker.enqueue(confirmedShot()) && wait([&]{return state->hardTargetKicks==firstCount+1 &&
            state->snapshot().rightTrigger==original.rightTrigger;}),"next shot kicks once and returns to resistance");
    activity.pc(true,true,true);
    activity.setFeedbackAutomatic(false,false);
    check(wait([&]{return state->snapshot().rightTrigger==original.rightTrigger;}),"live trigger opt-out preserves configured trigger");
    if(bluetooth) {
        check(worker.pulseBluetoothRumble(50,50,500ms),"live haptic opt-out accepts PC vibration");
        check(wait([&]{return state->motor>0;}),"haptic opt-out reaches Bluetooth output");
    }
    cfg.adaptiveTriggers=false; worker.applyLiveSettings(controllerLiveSettings(cfg));
    activity.dualSense(true,true);
    check(wait([&]{return state->snapshot().rightTrigger.mode==TriggerEffectMode::Off;}),"controller input cannot override trigger master OFF");
    worker.stop();
}
}
int main() {
    transport(false);
    transport(true);
    return failures?1:0;
}
