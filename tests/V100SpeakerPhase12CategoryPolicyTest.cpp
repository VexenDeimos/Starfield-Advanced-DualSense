#include <StarfieldDualSense/ControllerSpeakerManager.h>
#include <StarfieldDualSense/DualModeSpeakerBackend.h>
#include <StarfieldDualSense/SpeakerMixer.h>
#include <StarfieldDualSense/ShipSpeakerPlayback.h>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>

namespace {
using namespace sds;
int failures = 0;
void check(bool ok, const char* label) {
    std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
    if (!ok) ++failures;
}
struct Fake final : IControllerSpeakerBackend {
    SpeakerMixer mixer{0.8F};
    bool running = false, available = true;
    mutable int probes = 0;
    int starts = 0, stops = 0, clears = 0;
    void start() override { running = true; ++starts; }
    void stop() noexcept override { running = false; mixer.clear(); ++stops; }
    void clearPlayback() noexcept override { mixer.clear(); }
    void setSpeakerVolume(float v) noexcept override { mixer.setGlobalVolume(v); }
    void clearCategory(SpeakerCategory c) noexcept override { ++clears; mixer.clearCategory(c); }
    bool active() const noexcept override { ++probes; return running && available; }
    bool enqueue(const SpeakerCommand& c) noexcept override { return mixer.add(c); }
    bool enqueuePreparedPcm(const PreparedSpeakerPcm& p) noexcept override { return mixer.addPrepared(p); }
    bool replacePreparedPcm(PreparedSpeakerPcm p) noexcept override {
        mixer.clearPrepared(p.category); return mixer.addPrepared(p);
    }
    bool setPersistentPreparedPcm(PersistentPreparedSpeakerPcm p) noexcept override {
        return mixer.setPersistentPrepared(std::move(p));
    }
    bool clearPersistentPreparedPcm(std::uint64_t owner, bool force) noexcept override {
        return mixer.clearPersistentPrepared(owner, force);
    }
    float sample() { std::array<StereoSpeakerFrame,1> f{}; mixer.render(f); return f[0].left; }
};
PreparedSpeakerPcm tone(float value) {
    PreparedSpeakerPcm pcm; pcm.frames.assign(32, {value,value}); return pcm;
}
bool near(float a, float b) { return std::abs(a-b)<0.0001F; }
void volumes(ControllerSpeakerManager& manager, Fake& active, const Config& original) {
    struct Channel { SpeakerCategory category; float Config::* volume; bool custom = false; };
    using enum SpeakerCategory;
    constexpr Channel channels[]{
        {Comms,&Config::speakerSlateVolume}, {Radio,&Config::speakerRadioVolume},
        {ShipSystems,&Config::speakerShipSystemsVolume}, {ScannerUI,&Config::speakerScannerUIVolume},
        {Menu,&Config::speakerMenuSoundsVolume}, {Weapons,&Config::speakerWeaponsVolume},
        {Weapons,&Config::speakerCustomWeaponsVolume,true}, {Digipick,&Config::speakerDigipickVolume},
        {Crafting,&Config::speakerCraftingVolume}, {LandVehicle,&Config::speakerLandVehicleVolume},
        {Boostpack,&Config::speakerBoostpackVolume}
    };
    const int starts=active.starts, stops=active.stops;
    auto cfg=original;
    auto apply=[&]{ manager.applyLiveSettings(controllerSpeakerLiveSettings(cfg)); };
    auto clip=tone(0.4F);
    clip.gain=0.5F;
    const auto play=[&](const Channel& c) {
        return manager.submitCaptured(clip, c.category, {.customWeapon=c.custom});
    };
    for (const auto& channel : channels) {
        cfg=original;
        cfg.*channel.volume=0.25F;
        apply();
        for (const auto& other : channels) {
            active.mixer.clear();
            check(play(other) && near(active.sample(), channel.volume==other.volume ? 0.05F : 0.2F),
                  "each volume scales only its assigned source");
        }
        active.mixer.clear();
        check(play(channel) && near(active.sample(),0.05F), "quarter gain on a fresh source");
        cfg.*channel.volume=0;
        apply();
        check(near(active.sample(),0) && manager.categoryEnabled(channel.category),
              "zero mutes a playing source and preserves the toggle");
        cfg.*channel.volume=0.5F;
        apply();
        manager.setSpeakerVolume(0.4F);
        check(near(active.sample(),0.05F), "master and live category gain each applied once");
        manager.setSpeakerVolume(0.8F);
    }
    active.mixer.clear();
    cfg=original;
    cfg.speakerSlateVolume=0.25F;
    cfg.speakerRadioVolume=0.5F;
    cfg.speakerShipSystemsVolume=0.75F;
    apply();
    auto slate=clip;
    slate.exclusiveVoice=std::make_shared<VoiceSegment>();
    check(manager.submitCommittedSlate(slate) && manager.submitCaptured(clip, Radio, {}, true) &&
          play(channels[2]) && near(active.sample(),0.30F), "committed slate, radio and ship mix at separate levels");
    cfg.speakerRadioVolume=0;
    apply();
    check(near(active.sample(),0.20F) && manager.radioOutputMode()==SpeakerOutputMode::ControllerOnly,
          "zero radio leaves the slate and ship audible without changing routing");
    active.mixer.clear();
    cfg.speakerWeaponsVolume=0.75F;
    cfg.speakerCustomWeaponsVolume=0.25F;
    apply();
    PersistentPreparedSpeakerPcm loop{};
    loop.owner=52;
    loop.pcm=std::make_shared<PreparedSpeakerPcm>(clip);
    check(manager.setPersistentCaptured(loop,Weapons,true) && play(channels[5]) && near(active.sample(),0.2F),
          "borrowed persistent and ordinary one-shot use independent levels");
    cfg.speakerCustomWeaponsVolume=0.5F;
    apply();
    check(near(active.sample(),0.25F) && active.mixer.persistentOwner()==52,
          "custom gain changes while the loop continues");
    active.mixer.clear();
    check(manager.setPersistentCaptured(loop,Weapons) && near(active.sample(),0.15F),
          "ordinary loop uses only ordinary weapon level");
    check(active.starts==starts && active.stops==stops && near(clip.gain,0.5F) && !clip.level.control,
          "volume changes preserve the transport and cached audio");
    active.mixer.clear();
    cfg=original;
    apply();
}
constexpr std::array flags {
    &ControllerSpeakerLiveSettings::speakerComms, &ControllerSpeakerLiveSettings::speakerScannerUI,
    &ControllerSpeakerLiveSettings::speakerMenuSounds, &ControllerSpeakerLiveSettings::speakerWeapons,
    &ControllerSpeakerLiveSettings::speakerDigipick, &ControllerSpeakerLiveSettings::speakerCrafting,
    &ControllerSpeakerLiveSettings::speakerShipSystems, &ControllerSpeakerLiveSettings::speakerLandVehicle,
    &ControllerSpeakerLiveSettings::speakerBoostpack
};
void run(bool bt) {
    Config cfg{}; cfg.controllerSpeaker = true; cfg.speakerOutputMode = SpeakerOutputMode::ControllerOnly;
    cfg.speakerLandVehicleVolume = 1; cfg.speakerBoostpackVolume = 1; cfg.speakerWeaponsVolume = 1;
    auto settings = controllerSpeakerLiveSettings(cfg);
    for (auto flag : flags) settings.*flag = true;
    auto usb = std::make_unique<Fake>(); auto wireless = std::make_unique<Fake>();
    auto* u=usb.get(); auto* b=wireless.get();
    auto* current = bt ? b : u; auto* other = bt ? u : b;
    int selections = 0;
    auto dual = std::make_unique<DualModeSpeakerBackend>(std::move(usb),std::move(wireless),
        [&] { ++selections; return bt; });
    ControllerSpeakerManager manager(cfg,std::move(dual),{});
    manager.start(); manager.applyLiveSettings(settings);
    volumes(manager, *current, cfg);
    ShipSpeakerPlayback ships;
    constexpr auto shotId = 0x7F83A79Bu;
    int observations = 0;
    auto log = [&observations](std::string_view line) {
        if (line.starts_with("SAD ship candidate")) ++observations;
    };
    check(!ships.shot(shotId, &manager, log), "unprepared shot stays on game audio");
    ShipSpeakerBank bank;
    bank.shots.emplace(shotId, tone(0.1F));
    bank.candidates.emplace(0xABCDu, "engine");
    ships.publish(std::move(bank));
    ships.observe(0xABCDu, log);
    ships.observe(0xABCDu, log);
    ships.observe(0x1234u, log);
    check(observations == 1 && !ships.shot(0xABCDu,&manager,log) && near(current->sample(),0.0F),
          "discovery logs each candidate once and cannot turn it into a shot");
    check(ships.shot(shotId,&manager,log) &&
          manager.submitCaptured(tone(0.2F),SpeakerCategory::Radio,{},true) &&
          manager.submitCaptured(tone(0.3F),SpeakerCategory::Comms,{},true) &&
          near(current->sample(),0.6F), "ship effects, radio and slates coexist");
    auto separate = settings;
    separate.speakerShipSystems = false;
    manager.applyLiveSettings(separate);
    check(!ships.shot(shotId,&manager,log) && near(current->sample(),0.5F),
          "ship effects off leaves both voice routes playing");
    separate.speakerComms = false;
    manager.applyLiveSettings(separate);
    check(near(current->sample(),0.2F) && manager.radioOutputMode() == SpeakerOutputMode::ControllerOnly &&
          manager.outputMode() == SpeakerOutputMode::Both, "slates off preserves controller-only radio");
    separate.radioOutput = VoiceOutputChoice::NormalSpeakers;
    separate.speakerShipSystems = true;
    manager.applyLiveSettings(separate);
    check(!manager.submitCaptured(tone(0.2F),SpeakerCategory::Radio,{},true) &&
          manager.radioOutputMode()==SpeakerOutputMode::Both && ships.shot(shotId,&manager,log) &&
          near(current->sample(),0.1F), "normal radio stops pad chatter while ship effects still play");
    separate.radioOutput = VoiceOutputChoice::Both;
    manager.applyLiveSettings(separate);
    check(manager.submitCaptured(tone(0.2F),SpeakerCategory::Radio,{},true) &&
          manager.radioOutputMode()==SpeakerOutputMode::Both && near(current->sample(),0.3F),
          "both enables pad radio without exclusive routing");
    manager.applyLiveSettings(settings);
    for (std::size_t i=0;i<flags.size();++i) {
        const auto target = kSpeakerCategories[i];
        const auto survivor = kSpeakerCategories[(i+1)%flags.size()];
        current->mixer.clear();
        check(manager.submitCaptured(tone(0.1F),target,{},false) &&
              manager.submitCaptured(tone(0.2F),survivor,{},false) && near(current->sample(),0.3F),
              "two distinct categories play together");
        auto disabled = settings; disabled.*flags[i] = false;
        const auto probes = current->probes; const auto choices = selections;
        manager.applyLiveSettings(disabled);
        check(near(current->sample(),0.2F) && !manager.categoryEnabled(target) &&
              manager.categoryEnabled(survivor), "category OFF clears only matching active audio");
        check(!manager.submitCaptured(tone(0.1F),target,{},false) &&
              current->probes == probes && selections == choices, "disabled category rejects before probing transport");
        check(manager.outputMode() == (i==0 ? SpeakerOutputMode::Both : SpeakerOutputMode::ControllerOnly),
              "effective voice route follows only Comms and master");
        manager.applyLiveSettings(settings);
        check(near(current->sample(),0.2F), "category ON never replays discarded audio");
    }
    current->mixer.clear();
    check(manager.submitCaptured(tone(0.1F),SpeakerCategory::Comms,{},false) &&
          manager.submitCaptured(tone(0.2F),SpeakerCategory::Menu,{},false) &&
          manager.submitCaptured(tone(0.3F),SpeakerCategory::Comms,{},true) &&
          near(current->sample(),0.5F), "replacing voice preserves menu audio");
    auto changed=settings; changed.outputMode=SpeakerOutputMode::Both;
    manager.applyLiveSettings(changed);
    check(near(current->sample(),0.2F), "voice mode change clears only Comms");
    manager.applyLiveSettings(settings);
    PersistentPreparedSpeakerPcm persistent{};
    persistent.owner=42; persistent.pcm=std::make_shared<PreparedSpeakerPcm>(tone(0.1F));
    check(manager.setPersistentCaptured(persistent,SpeakerCategory::Weapons), "weapon persistent loop accepted");
    auto menuOff=settings; menuOff.speakerMenuSounds=false; manager.applyLiveSettings(menuOff);
    check(current->mixer.persistentOwner()==42, "disabling Menu preserves weapon persistent loop");
    auto weaponsOff=menuOff; weaponsOff.speakerWeapons=false; manager.applyLiveSettings(weaponsOff);
    check(current->mixer.persistentOwner()==0, "disabling Weapons clears weapon persistent loop");
    manager.applyLiveSettings(settings);
    check(manager.submitCaptured(tone(0.1F),SpeakerCategory::Menu,{},false), "master OFF fixture has queued menu audio");
    current->available=false; bt=!bt;
    auto off=settings; off.controllerSpeaker=false;
    const auto probes=current->probes, choices=selections, starts=other->starts;
    manager.applyLiveSettings(off);
    check(!u->running && !b->running && u->mixer.empty() && b->mixer.empty(), "master OFF stops both transports and clears playback");
    check(current->probes==probes && selections==choices && other->starts==starts, "master OFF does not start another transport");
    for (auto category : kSpeakerCategories)
        check(!manager.submitCaptured(tone(0.1F),category,{},false), "master OFF rejects category");
    check(!manager.setPersistentCaptured(persistent,SpeakerCategory::Weapons) &&
          manager.outputMode()==SpeakerOutputMode::Both, "master OFF rejects persistent audio and restores normal voice routing");
    manager.applyLiveSettings(settings);
    check(other->running && other->mixer.empty() && manager.outputMode()==SpeakerOutputMode::ControllerOnly,
          "master ON restores saved preference on newly selected transport without replay");
}
}
int main() { run(false); run(true); return failures ? 1 : 0; }
