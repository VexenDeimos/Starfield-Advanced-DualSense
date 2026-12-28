#include <StarfieldDualSense/WeaponAudioPipeline.h>
#include <StarfieldDualSense/ShipSpeakerPlayback.h>
#include <StarfieldDualSense/MusicSelectionRecon.h>

#include <StarfieldDualSense/WeaponSpeakerPlayback.h>
#include <StarfieldDualSense/UiAudioCandidateCatalog.h>
#include <StarfieldDualSense/WeaponSfxMediaCorrelation.h>
#include <StarfieldDualSense/WeaponSpeakerWemDecode.h>
#include <StarfieldDualSense/WwisePcmWemDecode.h>
#include <StarfieldDualSense/WwiseWemSmplLoop.h>

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <string_view>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <unordered_map>

namespace
{
    [[nodiscard]] bool containsMusicToken(std::string_view text) noexcept
    {
        constexpr std::string_view tokens[]{ "music", "score", "mus_", "_mus" };
        for (const auto token : tokens) {
            if (text.size() < token.size()) {
                continue;
            }
            for (std::size_t offset = 0; offset + token.size() <= text.size(); ++offset) {
                bool match = true;
                for (std::size_t index = 0; index < token.size(); ++index) {
                    const auto lhs = static_cast<unsigned char>(text[offset + index]);
                    const auto rhs = static_cast<unsigned char>(token[index]);
                    if (std::tolower(lhs) != std::tolower(rhs)) {
                        match = false;
                        break;
                    }
                }
                if (match) {
                    return true;
                }
            }
        }
        return false;
    }

    class RealWeaponAudioPipelineBackend final : public sds::IWeaponAudioPipelineBackend
    {
    public:
        RealWeaponAudioPipelineBackend(
            std::filesystem::path dataPath,
            sds::AudioPipelineStartupOptions options) :
            resolver_(std::move(dataPath)),
            options_(options)
        {}

        [[nodiscard]] bool hasDeferredPriorityPrewarm() const noexcept override
        {
            return options_.prepareMainMenuUiOnly;
        }

        sds::WeaponAudioStartupBatch resolvePriorityPrewarm() override
        {
            if (!options_.prepareMainMenuUiOnly) return {};

            // Reuse this worker's already prepared archive resolver. Do not
            // start another worker or modify the native Bluetooth transport.
            const auto original = options_;
            options_.prepareMainMenuUiOnly = false;
            options_.prepareUi = true;
            options_.prepareWeapons = false;
            options_.resolveUiDiagnostics = false;
            options_.prepareShipWeaponSemantics = false;
            options_.prepareMusicRecon = false;
            options_.prepareBoostpackSpeaker = true;
            options_.prepareLandVehicleSpeaker = true;
            try {
                auto batch = resolveStartup();
                options_ = original;
                return batch;
            } catch (...) {
                options_ = original;
                throw;
            }
        }

        [[nodiscard]] bool hasDeferredWeaponPrewarm() const noexcept override
        {
            return options_.prepareMainMenuUiOnly && options_.existingWeaponCache != nullptr;
        }

        sds::WeaponAudioStartupBatch resolveWeaponPrewarm() override
        {
            if (!hasDeferredWeaponPrewarm()) return {};
            const auto saved = options_;
            options_.prepareMainMenuUiOnly = false;
            options_.prepareUi = false;
            options_.prepareWeapons = true;
            options_.resolveUiDiagnostics = false;
            options_.prepareShipWeaponSemantics = false;
            options_.prepareMusicRecon = false;
            options_.prepareBoostpackSpeaker = false;
            options_.prepareLandVehicleSpeaker = false;
            try {
                auto batch = resolveStartup();
                options_ = saved;
                return batch;
            } catch (...) {
                options_ = saved;
                throw;
            }
        }

        sds::WeaponAudioStartupBatch resolveStartup() override
        {
            const auto prepared = resolver_.prepare(false);
            if (!prepared.ready) {
                throw std::runtime_error(
                    prepared.error.empty() ? "Wwise resolver preparation failed" : prepared.error);
            }

            sds::WeaponAudioStartupBatch batch{};
            batch.weaponPreparationRequested = options_.prepareWeapons;
            batch.boostpackPreparationRequested = options_.prepareBoostpackSpeaker;
            batch.landVehiclePreparationRequested = options_.prepareLandVehicleSpeaker;

            if (options_.prepareMusicRecon) {
                const auto targets = resolver_.musicSelectionReconTargetEvents();
                const bool published = sds::publishMusicSelectionReconTargets(targets);
                std::ostringstream line;
                if (published) {
                    line << "Music selection catalog: READY source=SoundBanksInfo bank=Starfield_MUS"
                         << " mediaPolicy=multi-only targets=" << targets.size()
                         << " capacity=" << sds::kMusicSelectionReconMaxTargetEvents;
                } else {
                    line << "Music selection catalog: INACTIVE reason=publish-rejected"
                         << " source=SoundBanksInfo bank=Starfield_MUS"
                         << " mediaPolicy=multi-only targets=" << targets.size()
                         << " capacity=" << sds::kMusicSelectionReconMaxTargetEvents;
                }
                batch.diagnostics.push_back(line.str());
            }

            // Runtime worker only. Prepare once regardless of live settings.
            // The menu prewarm worker has no ship destination.
            if (options_.shipSpeaker) {
                try {
                    auto bank = resolver_.prepareShipSpeakerAudio();
                    for (auto& line : bank.diagnostics)
                        batch.diagnostics.push_back(std::move(line));
                    batch.diagnostics.push_back("SAD ship bank shots=" + std::to_string(bank.shots.size()) +
                        " candidates=" + std::to_string(bank.candidates.size()));
                    options_.shipSpeaker->publish(std::move(bank));
                } catch (...) {
                    batch.diagnostics.push_back("SAD ship bank unavailable. Native game output retained.");
                }
            }

            if (options_.prepareShipWeaponSemantics) {
                batch.shipWeaponCatalog = resolver_.shipWeaponSemanticCatalog();
                std::ostringstream line;
                line << "Ship weapon semantic catalog: prepared ballisticFireEvents="
                     << batch.shipWeaponCatalog.size()
                     << " source=SoundBanksInfo behavior=read-only";
                batch.diagnostics.push_back(line.str());
            }

            if (options_.prepareLandVehicleSpeaker) {
                const auto engine = resolver_.resolveObservedEventInMemory(
                    "rover-engine-speaker", sds::kRoverEngineEventId);
                const auto gun = resolver_.resolveObservedEventInMemory(
                    "rover-gun-speaker", sds::kRoverMountedLaserEventId);
                const auto boost = resolver_.resolveObservedEventInMemory(
                    "rover-boost-speaker", sds::kRoverVerticalBoostEventId);
                // SoundBanksInfo supplies a directory-qualified shortName. Match
                // exactly the final filename, never just a substring.
                auto prepare = [&](const auto& resolved, std::string_view exactName,
                                   bool looping, sds::LandVehicleSpeakerClip& clip,
                                   std::string_view label,
                                    std::uint32_t exactMediaId = 0u) -> bool {
                    // Deimog's Creation JSON gives event-level media names, but the
                    // shared resolver may surface only numeric WEM names. Its four
                    // verified firing media IDs are the exact identity. Keep the
                    // original filename policy unchanged for every other sound.
                    std::string reason = exactMediaId ? "media-id-not-found" : "filename-not-found";
                    for (const auto& media : resolved.media) {
                        if (exactMediaId != 0u) {
                            if (media.mediaId != exactMediaId) continue;
                            // Never borrow a colliding media ID from the base game.
                            auto archive = media.archivePath.filename().string();
                            std::transform(archive.begin(), archive.end(), archive.begin(),
                                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                            if (archive != "sfbgs019 - main.ba2") {
                                reason = "unexpected-media-archive";
                                break;
                            }
                        } else {
                            const std::string_view path = media.originalName;
                            const auto lastSlash = path.find_last_of("\\/");
                            const auto filename = path.substr(lastSlash == std::string_view::npos ? 0u : lastSlash + 1u);
                            if (filename != exactName) continue;
                        }
                        if (media.wemPayload.empty()) { reason = "payload-empty"; break; }
                        auto decoded = sds::decodeWeaponSpeakerWemToSpeakerPcm(media.wemPayload, 1.0F);
                        if (!decoded.prepared || decoded.pcm.frames.empty()) {
                            reason = "WEM-decode-failed";
                            break;
                        }
                        if (decoded.pcm.frames.size() > 480000u) decoded.pcm.frames.resize(480000u);
                        std::size_t resume = 0u;
                        if (looping && !sds::prepareWeaponSpeakerSustainedLoopPcm(
                                decoded.pcm, 1.0F, 720u, resume)) {
                            reason = "loop-preparation-failed";
                            break;
                        }
                        clip.pcm = std::make_shared<const sds::PreparedSpeakerPcm>(std::move(decoded.pcm));
                        clip.loopResumeFrame = resume;
                        std::ostringstream line;
                        line << "Rover speaker clip: READY role=" << label << " media=" << media.mediaId
                             << " frames=" << clip.pcm->frames.size();
                        batch.diagnostics.push_back(line.str());
                        return true;
                    }
                    std::ostringstream line;
                    line << "Rover speaker clip: INACTIVE role=" << label << " reason=" << reason
                         << " eventFound=" << (resolved.found ? "yes" : "no")
                         << " bank=" << resolved.bankName << " event=" << resolved.eventName
                         << " resolvedMedia=" << resolved.media.size()
                         << " resolverError=" << resolved.error;
                    batch.diagnostics.push_back(line.str());
                    return false;
                };
                sds::LandVehicleSpeakerSounds sounds{};
                const bool engineEventOk = engine.found &&
                    engine.eventName == "SFBGS004_CreationsVehicle_Engine_Play";
                const bool gunEventOk = gun.found &&
                    gun.eventName == "SFBGS004_CreationsVehicle_WPN_MountedLaser_PC";
                const bool boostEventOk = boost.found &&
                    boost.eventName == "SFBGS004_CreationsVehicle_BoostJump_Play";
                if (engineEventOk) {
                    (void)prepare(engine, "SFBGS004_Vehicle_Rev8_Engine_1st_Idle.wav", true, sounds.idle, "engine-idle");
                    (void)prepare(engine, "SFBGS004_Vehicle_Rev8_Engine_1st_B.wav", true, sounds.low, "engine-slow");
                    (void)prepare(engine, "SFBGS004_Vehicle_Rev8_Engine_1st_E.wav", true, sounds.high, "engine-fast");
                } else {
                    batch.diagnostics.emplace_back("Rover speaker: engine event not resolved as expected");
                }
                if (gunEventOk) {
                    sds::LandVehicleSpeakerClip laser{};
                    if (prepare(gun, "SFBGS004_CreationsVehicle_WPN_MountedLaser_01.wav", false, laser, "mounted-laser"))
                        sounds.laser = std::move(laser.pcm);
                } else {
                    batch.diagnostics.emplace_back("Rover speaker: mounted-laser event not resolved as expected");
                }
                // Deimog is optional, and its audio is read from the user's own
                // installed Creation. Never ship these WEMs or treat them as prerequisites.
                const auto deimog = resolver_.resolveObservedEventInMemory(
                    "deimog-rocket-speaker", sds::kDeimogRocketLaunchEventId);
                int deimogReady = 0;
                if (deimog.found && deimog.bankName == "SFBGS019" &&
                    deimog.eventName == "SFBGS0019_DeimogVehicle_WPN_RocketLauncher_PC") {
                    constexpr std::array<std::string_view, 4> kRocketFilenames{{
                        "SFBGS0019_Vehicle_Deimog_WPN_RocketLauncher_Fire_01.wav",
                        "SFBGS0019_Vehicle_Deimog_WPN_RocketLauncher_Fire_02.wav",
                        "SFBGS0019_Vehicle_Deimog_WPN_RocketLauncher_Fire_03.wav",
                        "SFBGS0019_Vehicle_Deimog_WPN_RocketLauncher_Fire_04.wav",
                    }};
                    constexpr std::array<std::uint32_t, 4> kRocketMediaIds{{
                        872335090u, 530932654u, 1007612472u, 564989739u,
                    }};
                    for (std::size_t index = 0; index < kRocketFilenames.size(); ++index) {
                        sds::LandVehicleSpeakerClip shot{};
                        if (prepare(deimog, kRocketFilenames[index], false, shot,
                                    "deimog-rocket", kRocketMediaIds[index])) {
                            sounds.deimogRocketShots[index] = std::move(shot.pcm);
                            ++deimogReady;
                        }
                    }
                } else {
                    batch.diagnostics.emplace_back(
                        "Deimog rocket speaker: INACTIVE optional-Creation-absent-or-event-unavailable");
                }
                if (boostEventOk) {
                    (void)prepare(boost, "SFBGS004_CreationsVehicle_Boost_Horizontal_Lp.wav", true,
                                  sounds.forwardThrust, "forward-thrust");
                    (void)prepare(boost, "SFBGS004_CreationsVehicle_BoostJump_Loop.wav", true,
                                  sounds.verticalThrust, "vertical-thrust");
                } else {
                    batch.diagnostics.emplace_back("Rover speaker: boost-jump event not resolved as expected");
                }
                const int ready = int(bool(sounds.idle.pcm)) + int(bool(sounds.low.pcm)) +
                    int(bool(sounds.high.pcm)) + int(bool(sounds.laser)) +
                    int(bool(sounds.forwardThrust.pcm)) + int(bool(sounds.verticalThrust.pcm));
                batch.landVehicleSounds = std::move(sounds);
                std::ostringstream line;
                line << "Land vehicle speaker preparation: " << (ready ? "READY" : "INACTIVE")
                     << " readyClips=" << ready << "/6 source=exact-Starfield-WEM"
                      << " optionalDeimogClips=" << deimogReady << "/4"
                     << " engineMedia=" << engine.media.size() << " gunMedia=" << gun.media.size()
                     << " boostMedia=" << boost.media.size() << " extraction=disabled";
                batch.diagnostics.push_back(line.str());
            }

            if (options_.prepareBoostpackSpeaker) {
                const auto resolved = resolver_.resolveObservedEventInMemory(
                    "boostpack-speaker",
                    sds::BoostpackFeedbackAuthority::kThrustEventId);

                if (!resolved.found ||
                    resolved.eventName != sds::kBoostpackSpeakerEventName ||
                    resolved.media.size() != sds::kBoostpackSpeakerVariantCount) {
                    std::ostringstream line;
                    line << "Boostpack speaker preparation: INACTIVE event=0x"
                         << std::uppercase << std::hex
                         << sds::BoostpackFeedbackAuthority::kThrustEventId
                         << std::dec
                         << " expected=\"" << sds::kBoostpackSpeakerEventName << "\""
                         << " found=" << (resolved.found ? "yes" : "no")
                         << " media=" << resolved.media.size()
                         << " extraction=disabled";
                    batch.diagnostics.push_back(line.str());
                } else {
                    sds::PreparedBoostpackSpeakerCue cue{};
                    cue.eventId = sds::BoostpackFeedbackAuthority::kThrustEventId;
                    cue.eventName = resolved.eventName;
                    bool ready = true;

                    for (const auto& media : resolved.media) {
                        if (media.mediaId == 0u ||
                            media.wemPayload.empty() ||
                            !sds::isBoostpackSpeakerMediaPath(media.originalPath)) {
                            ready = false;
                            std::ostringstream line;
                            line << "Boostpack speaker preparation: REJECTED mediaId="
                                 << media.mediaId
                                 << " path=\"" << media.originalPath << "\""
                                 << " reason=non-boostpack-or-empty-WEM";
                            batch.diagnostics.push_back(line.str());
                            break;
                        }

                        auto decoded =
                            sds::decodeWeaponSpeakerWemToSpeakerPcm(media.wemPayload, 1.0F);
                        if (!decoded.prepared || decoded.pcm.frames.empty()) {
                            ready = false;
                            std::ostringstream line;
                            line << "Boostpack speaker preparation: REJECTED mediaId="
                                 << media.mediaId
                                 << " path=\"" << media.originalPath << "\""
                                 << " reason=decode-failed";
                            if (!decoded.error.empty()) {
                                line << " error=\"" << decoded.error << "\"";
                            }
                            batch.diagnostics.push_back(line.str());
                            break;
                        }

                        cue.variants.push_back({
                            .mediaId = media.mediaId,
                            .originalPath = media.originalPath,
                            .pcm = std::make_shared<const sds::PreparedSpeakerPcm>(
                                std::move(decoded.pcm)),
                        });
                    }

                    if (ready &&
                        cue.variants.size() == sds::kBoostpackSpeakerVariantCount) {
                        batch.boostpackCue = std::move(cue);
                        std::ostringstream line;
                        line << "Boostpack speaker preparation: READY event=0x"
                             << std::uppercase << std::hex
                             << sds::BoostpackFeedbackAuthority::kThrustEventId
                             << std::dec
                             << " eventName=\"" << resolved.eventName << "\""
                             << " bank=\"" << resolved.bankName << "\""
                             << " media=" << batch.boostpackCue.variants.size()
                             << " source=" << resolved.metadataSource
                             << " decode=existing-Wwise-WEM"
                             << " extraction=disabled";
                        batch.diagnostics.push_back(line.str());
                    }
                }
            }
            if (options_.prepareUi) {
                const auto uiTargets = options_.prepareMainMenuUiOnly
                    ? sds::mainMenuUiSpeakerCueDefinitions()
                    : sds::uiSpeakerCueDefinitions();
                for (const auto& target : uiTargets) {
                    const auto resolved = resolver_.resolveObservedUiEventInMemory(
                        target.expectedEventName, target.eventId);
                    if (!resolved.found || resolved.eventName != target.expectedEventName ||
                        resolved.media.empty()) {
                        std::ostringstream line;
                        line << "UI speaker cache: event=0x" << std::uppercase << std::hex
                             << std::setw(8) << std::setfill('0') << target.eventId
                             << std::dec << std::setfill(' ')
                             << " expected=\"" << target.expectedEventName << "\""
                             << " status=unavailable";
                        batch.diagnostics.push_back(line.str());
                        continue;
                    }

                    sds::PreparedUiSpeakerCue cue{};
                    cue.eventId = target.eventId;
                    cue.eventName = resolved.eventName;
                    for (const auto& media : resolved.media) {
                        if (media.mediaId == 0u || media.wemPayload.empty()) {
                            continue;
                        }
                        auto decoded = sds::decodeWeaponSpeakerWemToSpeakerPcm(
                            media.wemPayload, 1.0F);
                        if (!decoded.prepared || decoded.pcm.frames.empty()) {
                            std::ostringstream line;
                            line << "UI speaker cache: event=0x" << std::uppercase << std::hex
                                 << std::setw(8) << std::setfill('0') << target.eventId
                                 << std::dec << std::setfill(' ')
                                 << " eventName=\"" << resolved.eventName << "\""
                                 << " mediaId=" << media.mediaId
                                 << " status=variant-skipped reason=decode-failed";
                            batch.diagnostics.push_back(line.str());
                            continue;
                        }
                        cue.variants.push_back(sds::PreparedUiSpeakerVariant{
                            .mediaId = media.mediaId,
                            .pcm = std::move(decoded.pcm),
                        });
                    }

                    if (cue.variants.empty()) {
                        std::ostringstream line;
                        line << "UI speaker cache: event=0x" << std::uppercase << std::hex
                             << std::setw(8) << std::setfill('0') << target.eventId
                             << std::dec << std::setfill(' ')
                             << " eventName=\"" << resolved.eventName << "\""
                             << " status=unavailable reason=no-decodable-media";
                        batch.diagnostics.push_back(line.str());
                        continue;
                    }

                    batch.uiCues.push_back(std::move(cue));
                }
            }

            if (options_.resolveUiDiagnostics) {
                for (const auto& target : sds::v0359UiAudioResolutionTargets()) {
                    const auto resolved = resolver_.resolveObservedUiEventInMemory(
                        target.label, target.eventId);
                    std::ostringstream line;
                    line << "UI diagnostic resolution: label=" << target.label
                         << " event=0x" << std::uppercase << std::hex
                         << std::setw(8) << std::setfill('0') << target.eventId
                         << std::dec << std::setfill(' ');
                    if (!resolved.found) {
                        line << " status=not-found extraction=disabled";
                        if (!resolved.error.empty()) {
                            line << " error=\"" << resolved.error << "\"";
                        }
                        batch.diagnostics.push_back(line.str());
                        continue;
                    }
                    line << " status=resolved"
                         << " media=" << resolved.media.size()
                         << " eventName=\"" << resolved.eventName << "\""
                         << " bank=\"" << resolved.bankName << "\""
                         << " metadata=" << resolved.metadataSource
                         << " extraction=disabled";
                    batch.diagnostics.push_back(line.str());
                    for (const auto& media : resolved.media) {
                        std::ostringstream mediaLine;
                        mediaLine << "UI diagnostic media: label=" << target.label
                                  << " event=0x" << std::uppercase << std::hex
                                  << std::setw(8) << std::setfill('0') << target.eventId
                                  << std::dec << std::setfill(' ')
                                  << " mediaId=" << media.mediaId
                                  << " codec=" << media.structure.codecLabel
                                  << " channels=" << media.structure.channels
                                  << " sampleRate=" << media.structure.sampleRate
                                  << " archive=\"" << media.archivePath.filename().string() << "\""
                                  << " extraction=disabled";
                        batch.diagnostics.push_back(mediaLine.str());
                    }
                }
            }

            if (options_.prepareWeapons) {
                correlation_ = std::make_unique<sds::WeaponSfxMediaCorrelation>(resolver_);
                // If the early SFSE worker completed the full validated cache,
                // reuse it. If still incomplete, run the original exhaustive
                // resolver unchanged as a reliable runtime fallback.
                const auto existing = options_.existingWeaponCache
                    ? options_.existingWeaponCache->stats()
                    : sds::WeaponSpeakerPreparedCacheStats{};
                if (existing.readyFamilies == sds::weaponSpeakerAudioFamilyCount() &&
                    existing.preparedVariants == sds::weaponSpeakerPhysicalVariantCount()) {
                    batch.weaponPreparationAlreadyReady = true;
                    batch.diagnostics.push_back(
                        "Weapon audio startup: REUSED complete early prewarm 495/495; no second weapon scan");
                } else {
                    auto run = resolver_.run(false);
                    if (!run.attempted) {
                        throw std::runtime_error(
                            run.error.empty() ? "Wwise weapon resolver run was not attempted" : run.error);
                    }
                    batch.diagnostics.push_back(sds::formatWwiseResolverRunHeader(run));
                    {
                        std::ostringstream line;
                        line << "Weapon audio pipeline: startup resolver complete physicalVariants="
                             << run.weaponVariants.size()
                             << " expectedPhysicalVariants=" << sds::weaponSpeakerPhysicalVariantCount()
                             << " physicalFamilies=" << sds::weaponSpeakerAudioFamilyCount()
                             << " logicalProfiles=" << sds::weaponSpeakerProfiles().size();
                        batch.diagnostics.push_back(line.str());
                    }
                    batch.variants = std::move(run.weaponVariants);
                }
            }
            return batch;
        }

        bool prepareVariant(
            const sds::WwisePcmWeaponVariantCandidate& candidate,
            const sds::WeaponSpeakerPcmPreparation& preparation,
            sds::PreparedWeaponSpeakerVariant& prepared,
            std::string& diagnostic) override
        {
            auto decoded = sds::decodeWeaponSpeakerWemToSpeakerPcm(candidate.wemPayload, preparation.gain);
            std::size_t loopResumeFrame = 0u;
            sds::WwiseSmplLoopRegion authoredLoop{};
            bool ready = decoded.prepared;
            if (ready && preparation.loopCrossfadeFrames != 0u) {
                if (preparation.useAuthoredLoop) {
                    authoredLoop = sds::probeWwiseSmplLoop(candidate.wemPayload);
                    ready = authoredLoop.found && sds::prepareWeaponSpeakerAuthoredSustainedLoopPcm(
                        decoded.pcm, preparation.gain, preparation.loopCrossfadeFrames,
                        decoded.sampleRate, authoredLoop.startFrame, authoredLoop.endFrameInclusive, loopResumeFrame);
                } else {
                    ready = sds::prepareWeaponSpeakerSustainedLoopPcm(
                        decoded.pcm, preparation.gain, preparation.loopCrossfadeFrames, loopResumeFrame);
                }
            } else if (ready) {
                ready = sds::prepareWeaponSpeakerPcm(
                    decoded.pcm, preparation.gain, preparation.maxFrames, preparation.fadeFrames);
            }

            std::ostringstream line;
            line << "Weapon speaker cache:"
                 << " family=" << candidate.weaponIdentity
                 << " action=" << candidate.action
                 << " mediaEvent=0x" << std::uppercase << std::hex
                 << std::setw(8) << std::setfill('0') << candidate.eventId
                 << std::dec << std::setfill(' ')
                 << " variant=" << std::setw(2) << std::setfill('0')
                 << static_cast<unsigned int>(candidate.variant)
                 << std::setfill(' ')
                 << " mediaId=" << candidate.mediaId
                 << " archive=\"" << candidate.archivePath.filename().string() << "\""
                 << " patchPreferred=" << (candidate.patchPreferred ? "yes" : "no")
                 << " decode=" << (decoded.prepared ? "prepared" : "rejected")
                 << " codec=" << (decoded.usedVorbis ? "WwiseVorbis" : (decoded.usedPcm ? "WwisePCM16" : "unknown"))
                 << " prepared=" << (ready ? "yes" : "no")
                 << " frames=" << (ready ? decoded.pcm.frames.size() : 0u)
                 << " gain=" << std::fixed << std::setprecision(2)
                 << (ready ? decoded.pcm.gain : 0.0F)
                 << " maxFrames=" << preparation.maxFrames
                 << " fadeFrames=" << preparation.fadeFrames
                 << " loopCrossfadeFrames=" << preparation.loopCrossfadeFrames
                 << " loopResumeFrame=" << loopResumeFrame
                 << " authoredLoop=" << (preparation.useAuthoredLoop ? "yes" : "no");
            if (preparation.useAuthoredLoop) {
                line << " sourceLoopStart=" << authoredLoop.startFrame
                     << " sourceLoopEndInclusive=" << authoredLoop.endFrameInclusive;
            }
            line << " fullPcm=" << (preparation.maxFrames == 0u && preparation.fadeFrames == 0u &&
                        preparation.loopCrossfadeFrames == 0u ? "yes" : "no");
            if (!decoded.error.empty()) {
                line << " error=\"" << decoded.error << "\"";
            }
            diagnostic = line.str();

            if (!ready) {
                return false;
            }

            prepared.variant = candidate.variant;
            prepared.mediaId = candidate.mediaId;
            prepared.originalName = candidate.originalName;
            prepared.pcm = std::move(decoded.pcm);
            prepared.loopResumeFrame = loopResumeFrame;
            return true;
        }

        sds::MusicReconResolvedEvent resolveMusicRecon(
            const sds::MusicReconResolveRequest& request) override
        {
            const auto resolved = resolver_.resolveObservedEventInMemory("music-recon", request.eventId);
            sds::MusicReconResolvedEvent out{};
            out.eventId = request.eventId;
            out.found = resolved.found;
            out.eventName = resolved.eventName;
            out.bankName = resolved.bankName;
            out.metadataSource = resolved.metadataSource;
            out.error = resolved.error;

            bool musicNameCandidate = containsMusicToken(out.eventName) || containsMusicToken(out.bankName);
            for (const auto& candidate : resolved.media) {
                musicNameCandidate = musicNameCandidate || containsMusicToken(candidate.originalName) ||
                    containsMusicToken(candidate.originalPath);
            }
            out.musicNameCandidate = musicNameCandidate;

            out.media.reserve(resolved.media.size());
            for (const auto& candidate : resolved.media) {
                sds::MusicReconResolvedMedia media{};
                media.mediaId = candidate.mediaId;
                media.shortName = candidate.originalName;
                media.originalPath = candidate.originalPath;
                media.structure = sds::inspectWemStructure(candidate.wemPayload);
                if (out.musicNameCandidate) {
                    media.decodeAttempted = true;
                    auto decoded = sds::decodeWeaponSpeakerWemToSpeakerPcm(candidate.wemPayload, 1.0F);
                    media.decodeReady = decoded.prepared;
                    media.decodedFrames = decoded.prepared ? decoded.pcm.frames.size() : 0u;
                    if (!decoded.prepared && !decoded.error.empty()) {
                        if (!out.error.empty()) {
                            out.error += "; ";
                        }
                        out.error += "media " + std::to_string(candidate.mediaId) + " decode: " + decoded.error;
                    }
                }
                out.media.push_back(std::move(media));
            }
            return out;
        }

        sds::MusicHapticsPreparedVoice resolveMusicHaptics(
            const sds::MusicHapticsPrepareRequest& request) override
        {
            sds::MusicHapticsPreparedVoice out{};
            out.eventId = request.eventId;
            out.mediaId = request.mediaId;
            out.playingId = request.playingId;
            out.selectedAt = request.selectedAt;

            const std::uint64_t cacheKey =
                (static_cast<std::uint64_t>(request.eventId) << 32u) | request.mediaId;
            if (const auto cached = musicPcmCache_.find(cacheKey); cached != musicPcmCache_.end()) {
                if (auto pcm = cached->second.lock()) {
                    out.pcm = std::move(pcm);
                    out.ready = true;
                    return out;
                }
            }

            const auto resolved = resolver_.resolveSelectedMusicMedia(request.eventId, request.mediaId);
            if (!resolved.found || resolved.bankName != "Starfield_MUS" || resolved.media.size() != 1u ||
                resolved.media.front().mediaId != request.mediaId || resolved.media.front().wemPayload.empty()) {
                out.error = resolved.error.empty() ? "selected Starfield_MUS media unavailable" : resolved.error;
                return out;
            }

            auto decoded = sds::decodeWeaponSpeakerWemToSpeakerPcm(
                resolved.media.front().wemPayload, 1.0F);
            if (!decoded.prepared || decoded.pcm.frames.empty()) {
                out.error = decoded.error.empty() ? "selected music WEM decode failed" : decoded.error;
                return out;
            }

            auto pcm = std::make_shared<const sds::PreparedSpeakerPcm>(std::move(decoded.pcm));
            out.pcm = pcm;
            out.ready = true;

            if (musicPcmCache_.size() >= kMusicPcmWeakCacheCapacity) {
                std::erase_if(musicPcmCache_, [](const auto& item) {
                    return item.second.expired();
                });
            }
            if (musicPcmCache_.size() < kMusicPcmWeakCacheCapacity) {
                musicPcmCache_[cacheKey] = pcm;
            }
            return out;
        }

        sds::WeaponAudioDiscoveryBatch resolveDiscovery(
            const sds::WeaponSfxDiscoveryReport& report) override
        {
            sds::WeaponAudioDiscoveryBatch batch{};
            batch.diagnostics.push_back(sds::formatWeaponSfxDiscoveryHeader(report));
            for (const auto& summary : report.eventSummaries) {
                batch.diagnostics.push_back(sds::formatWeaponSfxDiscoveryEventSummary(report, summary));
            }
            for (const auto& candidate : report.candidates) {
                batch.diagnostics.push_back(sds::formatWeaponSfxDiscoveryCandidate(report, candidate));
            }

            if (!correlation_) {
                batch.diagnostics.push_back(
                    "Weapon SFX resolved event: skipped reason=resolver-correlation-unavailable");
                return batch;
            }

            for (const auto& resolved : correlation_->correlate(report)) {
                batch.diagnostics.push_back(sds::formatWeaponSfxResolvedEvent(resolved));
                for (const auto& media : resolved.media) {
                    batch.diagnostics.push_back(sds::formatWeaponSfxResolvedMedia(resolved, media));
                }
            }
            return batch;
        }

    private:
        sds::WwiseEventMediaResolver resolver_;
        sds::AudioPipelineStartupOptions options_{};
        std::unique_ptr<sds::WeaponSfxMediaCorrelation> correlation_{};
        static constexpr std::size_t kMusicPcmWeakCacheCapacity = 256u;
        std::unordered_map<std::uint64_t, std::weak_ptr<const sds::PreparedSpeakerPcm>> musicPcmCache_{};
    };
}

std::unique_ptr<sds::IWeaponAudioPipelineBackend> sds::makeRealWeaponAudioPipelineBackend(
    std::filesystem::path dataPath,
    AudioPipelineStartupOptions options)
{
    return std::make_unique<RealWeaponAudioPipelineBackend>(std::move(dataPath), options);
}
