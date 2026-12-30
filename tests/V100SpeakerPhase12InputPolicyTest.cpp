#include <StarfieldDualSense/SpeakerInputActivity.h>
#include <StarfieldDualSense/ControllerSpeakerManager.h>
#include <StarfieldDualSense/EdgePcOutput.h>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
using namespace sds;
int failures=0;
void check(bool ok, std::string_view name) {
    std::cout << (ok?"PASS ":"FAIL ") << name << '\n';
    if (!ok) ++failures;
}
struct Fake final : IControllerSpeakerBackend {
    bool running=false; int starts=0,stops=0,submitted=0;
    mutable int probes=0;
    void start() override { running=true; ++starts; }
    void stop() noexcept override { running=false; ++stops; }
    bool active() const noexcept override { ++probes; return running; }
    bool enqueue(const SpeakerCommand&) noexcept override { ++submitted; return running; }
    bool enqueuePreparedPcm(const PreparedSpeakerPcm&) noexcept override { ++submitted; return running; }
    bool replacePreparedPcm(PreparedSpeakerPcm) noexcept override { ++submitted; return running; }
    bool setPersistentPreparedPcm(PersistentPreparedSpeakerPcm) noexcept override { ++submitted; return running; }
    bool clearPersistentPreparedPcm(std::uint64_t,bool) noexcept override { return running; }
};
void detectorTests() {
    SpeakerInputActivity a;
    SpeakerPhysicalInput d;
    auto state=TouchState{};
    auto report=[&](std::uint8_t edge=0,bool focus=true){const bool yes=d.observe(state,edge,focus);a.dualSense(yes,focus);return yes;};
    check(a.source()==SpeakerInputSource::DualSense && !a.suppressed(),"initial legacy speaker behavior");
    check(!report(),"first HID report establishes baseline");
    a.pc(true,true,true);
    const auto pcEpoch=a.epoch();
    check(a.suppressed(),"physical foreground keyboard/mouse switches to PC");
    for(int i=0;i<1000;i++) { state.leftX=static_cast<std::uint8_t>(124+i%9); report(); }
    check(a.suppressed() && a.epoch()==pcEpoch,"idle reports and small stick drift cannot restore");
    state.square=true;
    check(report() && !a.suppressed(),"physical button press restores speaker");
    a.pc(true,true,true);
    check(!report() && a.suppressed(),"held button cannot override fresh PC input");
    state.square=false;
    check(!report() && a.suppressed(),"button release cannot override PC input");
    state.dpad=2;
    check(report() && !a.suppressed(),"D-pad restores speaker");
    a.pc(true,true,true); state.dpad=8; report();
    state.leftX=137; report();
    state.leftX=145; report();
    state.leftX=156;
    check(report() && !a.suppressed(),"slow intentional stick displacement restores");
    a.pc(true,true,true);
    state.leftX=156;
    check(!report() && a.suppressed(),"steady deflected stick cannot override PC");
    state.leftX=149; report(); state.leftX=128;
    check(!report() && a.suppressed(),"stick recenter does not override PC");
    state.r2=80;
    check(report() && !a.suppressed(),"analog trigger press restores");
    a.pc(true,true,true); state.r2=35; report(); state.r2=0;
    check(!report() && a.suppressed(),"trigger release does not restore");
    state.first.down=true; state.first.x=200;
    check(report() && !a.suppressed(),"touchpad contact restores");
    a.pc(true,true,true); state.first.x=220;
    check(report() && !a.suppressed(),"touchpad swipe restores");
    a.pc(true,true,true);
    check(report(0x10) && !a.suppressed(),"raw Edge press restores independent of mapping");
    const auto self=edgePcOrigin(kEdgePcInputTag,true);
    const auto other=edgePcOrigin(0,true);
    const auto physical=edgePcOrigin(0,false);
    a.pc(self==EdgePcOrigin::Physical,true,true);
    a.pc(other==EdgePcOrigin::Physical,true,true);
    check(!a.suppressed(),"tagged Edge and other injected PC inputs do not mute");
    a.pc(physical==EdgePcOrigin::Physical,false,true);
    a.pc(true,true,false);
    check(!a.suppressed(),"release and unfocused PC input ignored");
    a.pc(true,true,true);
    d.reset(); check(!report(0x10) && a.suppressed(),"reconnect with held Edge button does not restore");
    check(!report(0) && a.suppressed(),"Edge release does not restore");
    check(report(0x20) && !a.suppressed(),"new Edge press after reconnect restores");
    a.pc(true,true,true);
    state.cross=true;
    check(!report(0,false) && a.suppressed(),"background controller ignored");
    check(!report(0,true) && a.suppressed(),"focus return establishes baseline");
    state.circle=true;
    check(report() && !a.suppressed(),"fresh physical controller input after focus regain restores");
    a.pc(true,true,true); a.setAutomatic(false);
    check(!a.suppressed() && a.source()==SpeakerInputSource::KeyboardMouse,"opt-out preserves tracked source but suppresses no audio");
    auto epoch=a.epoch(); a.dualSense(true,true); a.pc(true,true,true);
    check(a.epoch()==epoch,"opt-out does not invalidate speech on input switches");
    a.setAutomatic(true);
    check(a.suppressed(),"re-enable immediately respects last physical device");
}
void rawKeyboardTests() {
    SpeakerInputActivity a;
    check(!a.rawKeyboard(true,true,true,true) && !a.suppressed(),"tagged Edge raw packet cannot mute");
    check(!a.rawKeyboard(false,false,true,true) && !a.suppressed(),"device-less raw packet cannot mute");
    check(!a.rawKeyboard(true,false,false,true) && !a.suppressed(),"raw release or invalid key cannot mute");
    check(!a.rawKeyboard(true,false,true,false) && !a.suppressed(),"background raw keyboard cannot mute");
    const auto epoch=a.epoch();
    check(a.rawKeyboard(true,false,true,true) && a.suppressed() && a.epoch()==epoch+1,
        "device-backed raw keyboard make mutes without keyboard hook");
    const auto pcEpoch=a.epoch();
    a.pc(true,true,true);
    check(a.rawKeyboard(true,false,true,true) && a.epoch()==pcEpoch,
        "duplicate hook/raw keyboard activity does not reapply policy");
    a.dualSense(true,true);
    check(!a.suppressed() && !a.rawKeyboard(false,true,true,true) && !a.suppressed(),
        "genuine controller resumes and mapped keyboard still cannot mute");
    a.setAutomatic(false);
    check(a.rawKeyboard(true,false,true,true) && !a.suppressed(),"raw keyboard respects opt-out");
    a.setAutomatic(true);
    check(a.suppressed(),"re-enabled preference honors last raw keyboard activity");
}
void feedbackTests() {
    SpeakerInputActivity a;
    check(!a.hapticsSuppressed() && !a.triggersSuppressed(), "feedback available at controller startup");
    const auto start = a.hapticMuteEpoch();
    a.pc(true,true,true);
    check(a.hapticsSuppressed() && a.triggersSuppressed() && a.suppressed(), "physical PC activity mutes all three independently enabled routes");
    check(a.hapticMuteEpoch()==start+1, "physical takeover invalidates queued finite haptics");
    a.pc(true,true,true);
    check(a.hapticMuteEpoch()==start+1, "duplicate activity does not invalidate twice");
    a.setAutomatic(false);
    check(!a.suppressed() && a.hapticsSuppressed() && a.triggersSuppressed(), "speaker opt-out cannot bypass haptic/trigger switching");
    a.setFeedbackAutomatic(false,true);
    check(!a.hapticsSuppressed() && a.triggersSuppressed(), "haptic opt-out leaves trigger gate enabled");
    a.setFeedbackAutomatic(true,false);
    check(a.hapticsSuppressed() && !a.triggersSuppressed() && a.hapticMuteEpoch()==start+2, "trigger opt-out leaves haptic gate enabled and live haptic opt-in invalidates pending effects");
    a.dualSense(true,true);
    check(!a.hapticsSuppressed() && !a.triggersSuppressed(), "genuine controller input restores configured effects");
    a.pc(false,true,true); a.pc(true,true,false); a.pc(true,false,true);
    check(!a.hapticsSuppressed() && a.hapticMuteEpoch()==start+2, "synthetic, unfocused and non-meaningful input cannot mute feedback");
    a.pc(true,true,true); a.dualSense(true,true);
    check(a.hapticMuteEpoch()==start+3 && !a.hapticsSuppressed(), "rapid PC/controller switch still invalidates previous vibration");
    a.setFeedbackAutomatic(false,false); a.pc(true,true,true);
    check(!a.triggersSuppressed() && !a.hapticsSuppressed() && a.hapticMuteEpoch()==start+3, "both opt-outs preserve output and finite haptics");
    a.setFeedbackAutomatic(true,true);
    check(a.hapticsSuppressed() && a.triggersSuppressed(), "reenabling gates uses actual last source");
}
void managerTests() {
    auto& a=speakerInputActivity();
    a.setAutomatic(true); a.dualSense(true,true);
    Config cfg{}; cfg.controllerSpeaker=true; cfg.speakerOutputMode=SpeakerOutputMode::ControllerOnly;
    cfg.speakerMenuSounds=false;
    auto setting=controllerSpeakerLiveSettings(cfg);
    check(setting.speakerAutoMuteKeyboardMouse,"automatic setting defaults on");
    auto backend=std::make_unique<Fake>(); auto* raw=backend.get();
    ControllerSpeakerManager manager(cfg,std::move(backend)); manager.start();
    check(manager.active() && manager.outputMode()==SpeakerOutputMode::ControllerOnly,"initial master and voice mode retained");
    check(a.rawKeyboard(true,false,true,true), "raw key publishes immediate manager gate");
    const auto probes=raw->probes;
    // Gate closes on hook publication, even before game-thread policy update.
    for (auto c:kSpeakerCategories) check(!manager.categoryEnabled(c) && !manager.submitCaptured({},c,{}),"immediate physical PC admission gate");
    check(!manager.active() && !manager.setPersistentCaptured({},SpeakerCategory::Weapons) &&
          manager.outputMode()==SpeakerOutputMode::Both && probes==raw->probes,"PC gate rejects before backend probe and keeps original voices");
    manager.applyLiveSettings(effectiveSpeakerInputSettings(setting,true));
    check(raw->running && raw->stops==0 && !manager.active(),"PC mutes without stopping speaker worker");
    check(setting.controllerSpeaker && !setting.speakerMenuSounds,"transient mute preserves configured master and category");
    for(float value:{0.637F,0.240F,1.0F}) {
        check(freshUsbR2(true,10,"PrimaryAttack",false,value,0.0F,34049,false),"live USB first pull is eligible");
    }
    check(!freshUsbR2(true,10,"PrimaryAttack",false,1,0.014F,34049,false) &&
          !freshUsbR2(true,10,"PrimaryAttack",false,0,0,34049,false) &&
          !freshUsbR2(false,10,"PrimaryAttack",false,1,0,34049,false) &&
          !freshUsbR2(true,10,"PrimaryAttack",true,1,0,34049,false) &&
          !freshUsbR2(true,10,"PrimaryAttack",false,1,0,0,false) &&
          !freshUsbR2(true,10,"PrimaryAttack",false,1,0,34049,true) &&
          !freshUsbR2(true,9,"SecondaryAttack",false,1,0,34049,false) &&
          !freshUsbR2(true,10,"Accept",false,1,0,34049,false),
          "held, released, mouse, disabled, synthetic, BT replay and menu events are ignored");
    a.dualSense(true,true);
    check(manager.submitCaptured({},SpeakerCategory::Weapons,{}) && raw->submitted==1,
        "first attack is admitted before the game-thread settings tick");
    manager.applyLiveSettings(effectiveSpeakerInputSettings(setting,false));
    check(raw->running && raw->starts==1 && !manager.categoryEnabled(SpeakerCategory::Menu) &&
        manager.outputMode()==SpeakerOutputMode::ControllerOnly,"controller restores configured categories and voice mode");
    setting.controllerSpeaker=false;
    manager.applyLiveSettings(effectiveSpeakerInputSettings(setting,false));
    a.pc(true,true,true); manager.applyLiveSettings(effectiveSpeakerInputSettings(setting,true));
    a.dualSense(true,true); manager.applyLiveSettings(effectiveSpeakerInputSettings(setting,false));
    check(!raw->running && raw->starts==1,"explicit master OFF cannot be overridden by input");
    setting.controllerSpeaker=true; setting.speakerAutoMuteKeyboardMouse=false;
    a.setAutomatic(false); a.pc(true,true,true);
    manager.applyLiveSettings(effectiveSpeakerInputSettings(setting,true));
    check(raw->running && manager.outputMode()==SpeakerOutputMode::ControllerOnly &&
        manager.categoryEnabled(SpeakerCategory::Comms),"opt-out restores enabled speaker even under PC input");
    a.setAutomatic(true); setting.speakerAutoMuteKeyboardMouse=true;
    manager.applyLiveSettings(effectiveSpeakerInputSettings(setting,true));
    check(raw->running && !manager.active() && manager.outputMode()==SpeakerOutputMode::Both,"live opt-in while PC active stops playback");
    a.dualSense(true,true);
    manager.stop();
}
}
int main() {detectorTests(); rawKeyboardTests(); feedbackTests(); managerTests(); return failures?1:0;}
