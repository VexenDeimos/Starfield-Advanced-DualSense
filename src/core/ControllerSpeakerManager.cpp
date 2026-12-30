#include <StarfieldDualSense/ControllerSpeakerManager.h>
#include <StarfieldDualSense/SpeakerInputActivity.h>

#include <algorithm>
#include <StarfieldDualSense/SpeakerEventClassifier.h>

#include <utility>

sds::ControllerSpeakerManager::ControllerSpeakerManager(
    Config config,
    std::unique_ptr<IControllerSpeakerBackend> backend,
    LogCallback log) :
    _config(config),
    _live(controllerSpeakerLiveSettings(config)),
    _backend(std::move(backend)),
    _log(std::move(log))
{
    publishLevels(_live);
}

void sds::ControllerSpeakerManager::publishLevels(const ControllerSpeakerLiveSettings& live) noexcept
{
    const auto set = [this](SpeakerCategory category, float value) {
        (*_levels)[static_cast<std::size_t>(category)].store(clampedSpeakerLevel(value), std::memory_order_relaxed);
    };
    set(SpeakerCategory::Comms, live.speakerSlateVolume);
    set(SpeakerCategory::ScannerUI, live.speakerScannerUIVolume);
    set(SpeakerCategory::Weapons, live.speakerWeaponsVolume);
    set(SpeakerCategory::Digipick, live.speakerDigipickVolume);
    set(SpeakerCategory::Crafting, live.speakerCraftingVolume);
    set(SpeakerCategory::ShipSystems, live.speakerShipSystemsVolume);
    set(SpeakerCategory::Boostpack, live.speakerBoostpackVolume);
    set(SpeakerCategory::Menu, live.speakerMenuSoundsVolume);
    set(SpeakerCategory::LandVehicle, live.speakerLandVehicleVolume);
    set(SpeakerCategory::Radio, live.speakerRadioVolume);
    (*_levels)[customSlot].store(live.customWeaponSpeakerAudioEnabled ?
        clampedSpeakerLevel(live.speakerCustomWeaponsVolume) : 0.0F, std::memory_order_relaxed);
}

sds::SpeakerLevel sds::ControllerSpeakerManager::levelFor(
    SpeakerCategory category, bool customWeapon) const noexcept
{
    const auto i = customWeapon && category == SpeakerCategory::Weapons ?
        customSlot : static_cast<std::size_t>(category);
    if (i >= _levels->size()) return {};
    return { std::shared_ptr<const std::atomic<float>>(_levels, &(*_levels)[i]) };
}

sds::ControllerSpeakerManager::~ControllerSpeakerManager()
{
    stop();
}

void sds::ControllerSpeakerManager::log(std::string_view message) const noexcept
{
    if (!_log) {
        return;
    }

    try {
        _log(message);
    } catch (...) {
    }
}

void sds::ControllerSpeakerManager::start()
{
    std::scoped_lock lock(_stateMutex);
    if (_started) {
        return;
    }

    _started = true;
    if (!_backend || !_live.controllerSpeaker) {
        return;
    }

    try {
        _backend->start();
    } catch (...) {
        _live.controllerSpeaker = false;
        log("Controller speaker: backend startup failed; controller features unaffected");
    }
}

void sds::ControllerSpeakerManager::stop() noexcept
{
    std::scoped_lock lock(_stateMutex);
    if (!_started) {
        return;
    }

    // active() is not a passive query on the dual-mode backend: it can
    // switch transports and even start a new worker. A worker can also
    // be running while its HID/audio endpoint is unavailable. Stop the
    // owned backend directly, regardless of endpoint availability.
    _started = false;
    if (_backend) {
        _backend->stop();
    }
}

void sds::ControllerSpeakerManager::applyLiveSettings(
    ControllerSpeakerLiveSettings next) noexcept
{
    std::scoped_lock lock(_stateMutex);
    next.speakerWeaponsVolume = std::clamp(next.speakerWeaponsVolume, 0.0F, 1.0F);
    next.speakerBoostpackVolume = std::clamp(next.speakerBoostpackVolume, 0.0F, 1.0F);
    next.speakerLandVehicleVolume = std::clamp(next.speakerLandVehicleVolume, 0.0F, 1.0F);

    if (next == _live) {
        return;
    }

    const auto previous = _live;
    publishLevels(next);

    if (!_started || !_backend) {
        _live = next;
        return;
    }

    if (previous.controllerSpeaker && !next.controllerSpeaker) {
        _live.controllerSpeaker = false;
        // active() can start another transport or return false while a
        // worker is running. Always stop owned playback without probing.
        _backend->stop();
        _live = next;
        return;
    }

    if (!previous.controllerSpeaker && next.controllerSpeaker) {
        try {
            _backend->start();
            _live = next;
        } catch (...) {
            next.controllerSpeaker = false;
            _live = next;
            log("Controller speaker: live enable failed; controller features unaffected");
        }
        return;
    }

    // Drop ONLY the category being disabled. A voice-language or routing
    // change clears its own voice queue. Language affects both voice queues.
    if (previous.controllerSpeaker && next.controllerSpeaker) {
        for (const auto category : kSpeakerCategories) {
            const bool disabled = speakerCategoryEnabled(previous, category) &&
                !speakerCategoryEnabled(next, category);
            const bool commsPolicyChanged = category == SpeakerCategory::Comms &&
                (previous.speakerComms || next.speakerComms) &&
                (previous.outputMode != next.outputMode ||
                 previous.speakerVoiceLanguage != next.speakerVoiceLanguage);
            const bool radioPolicyChanged = category == SpeakerCategory::Radio &&
                (previous.radioOutput != next.radioOutput ||
                 previous.speakerVoiceLanguage != next.speakerVoiceLanguage);
            if (disabled || commsPolicyChanged || radioPolicyChanged) {
                _backend->clearCategory(category);
            }
        }
    }

    _live = next;
}

void sds::ControllerSpeakerManager::setSpeakerVolume(float volume) noexcept
{
    std::scoped_lock lock(_stateMutex);

    if (!_backend) {
        return;
    }

    _backend->setSpeakerVolume(
        std::clamp(
            volume,
            0.0F,
            1.0F));
}
sds::SpeakerOutputMode sds::ControllerSpeakerManager::outputMode() const noexcept
{
    std::scoped_lock lock(_stateMutex);
    return speakerInputActivity().suppressed() ? SpeakerOutputMode::Both : effectiveSpeakerOutputMode(_live);
}

sds::SpeakerOutputMode sds::ControllerSpeakerManager::radioOutputMode() const noexcept
{
    std::scoped_lock lock(_stateMutex);
    return speakerInputActivity().suppressed() ? SpeakerOutputMode::Both : effectiveRadioOutputMode(_live);
}

sds::SpeakerVoiceLanguage sds::ControllerSpeakerManager::voiceLanguage() const noexcept
{
    std::scoped_lock lock(_stateMutex);
    return _live.speakerVoiceLanguage;
}

bool sds::ControllerSpeakerManager::categoryEnabled(SpeakerCategory category) const noexcept
{
    std::scoped_lock lock(_stateMutex);
    return !speakerInputActivity().suppressed() && speakerCategoryEnabled(_live, category);
}

float sds::ControllerSpeakerManager::landVehicleVolume() const noexcept
{
    std::scoped_lock lock(_stateMutex);
    return _live.speakerLandVehicleVolume;
}

bool sds::ControllerSpeakerManager::handle(GameEvent event) noexcept
{
    std::scoped_lock lock(_stateMutex);
    const auto muteEpoch = speakerInputActivity().speakerMuteEpoch();
    if (!_started || !_backend || !_live.controllerSpeaker || speakerInputActivity().suppressed() || !_backend->active()) {
        return false;
    }

    Config effective = _config;
    effective.controllerSpeaker = _live.controllerSpeaker;
    effective.speakerOutputMode = _live.outputMode;
    effective.speakerComms = _live.speakerComms;
    effective.radioOutput = _live.radioOutput;
    effective.speakerScannerUI = _live.speakerScannerUI;
    effective.speakerMenuSounds = _live.speakerMenuSounds;
    effective.speakerWeapons = _live.speakerWeapons;
    effective.speakerWeaponsVolume = _live.speakerWeaponsVolume;
    effective.speakerDigipick = _live.speakerDigipick;
    effective.speakerCrafting = _live.speakerCrafting;
    effective.speakerShipSystems = _live.speakerShipSystems;
    effective.speakerLandVehicle = _live.speakerLandVehicle;
    effective.speakerLandVehicleVolume = _live.speakerLandVehicleVolume;
    effective.speakerBoostpack = _live.speakerBoostpack;
    effective.speakerBoostpackVolume = _live.speakerBoostpackVolume;

    auto command = classifySpeakerEvent(event, effective);
    if (!command) {
        return true;
    }
    command->level = levelFor(command->category);
    command->level.inputMuteEpoch = muteEpoch;
    return _backend->enqueue(*command);
}

bool sds::ControllerSpeakerManager::submitCaptured(
    PreparedSpeakerPcm pcm,
    SpeakerCategory category,
    CapturedSoundIdentity identity,
    bool replaceExisting) noexcept
{
    std::scoped_lock lock(_stateMutex);
    const auto muteEpoch = speakerInputActivity().speakerMuteEpoch();
    if (!_started || !_backend || speakerInputActivity().suppressed() || !speakerCategoryEnabled(_live, category) || !_backend->active()) {
        return false;
    }
    pcm.category = category;
    pcm.level = levelFor(category, identity.customWeapon);
    pcm.level.inputMuteEpoch = muteEpoch;
    return replaceExisting ?
        _backend->replacePreparedPcm(std::move(pcm)) :
        _backend->enqueuePreparedPcm(pcm);
}

bool sds::ControllerSpeakerManager::committedSlateAllowed() const noexcept
{
    std::scoped_lock lock(_stateMutex);
    return _started && _backend && effectiveSpeakerOutputMode(_live) == SpeakerOutputMode::ControllerOnly;
}

// Only for a dataslate that Starfield already posted to the silent emitter.
// All new posts and ordinary submissions still observe the immediate input gate.
bool sds::ControllerSpeakerManager::submitCommittedSlate(PreparedSpeakerPcm pcm) noexcept
{
    std::scoped_lock lock(_stateMutex);
    if (!pcm.exclusiveVoice || !_started || !_backend ||
        effectiveSpeakerOutputMode(_live) != SpeakerOutputMode::ControllerOnly) return false;
    pcm.category = SpeakerCategory::Comms;
    pcm.level = levelFor(pcm.category);
    return _backend->replacePreparedPcm(std::move(pcm));
}

bool sds::ControllerSpeakerManager::setPersistentCaptured(
    PersistentPreparedSpeakerPcm voice,
    SpeakerCategory category, bool customWeapon) noexcept
{
    std::scoped_lock lock(_stateMutex);
    const auto muteEpoch = speakerInputActivity().speakerMuteEpoch();
    if (!_started || !_backend || speakerInputActivity().suppressed() || !speakerCategoryEnabled(_live, category) || !_backend->active()) {
        return false;
    }
    voice.category = category;
    voice.level = levelFor(category, customWeapon);
    voice.level.inputMuteEpoch = muteEpoch;
    return _backend->setPersistentPreparedPcm(std::move(voice));
}

bool sds::ControllerSpeakerManager::clearPersistentCaptured(std::uint64_t owner, bool force) noexcept
{
    std::scoped_lock lock(_stateMutex);
    return _started && _live.controllerSpeaker && _backend && _backend->active() &&
        _backend->clearPersistentPreparedPcm(owner, force);
}

bool sds::ControllerSpeakerManager::active() const noexcept
{
    std::scoped_lock lock(_stateMutex);
    return _started && _live.controllerSpeaker && !speakerInputActivity().suppressed() && _backend && _backend->active();
}