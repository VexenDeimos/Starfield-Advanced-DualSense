#pragma once

#include <StarfieldDualSense/SpeakerTypes.h>
#include <StarfieldDualSense/WwiseSoundBanksInfo.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace sds
{
    struct ShipSpeakerBank
    {
        std::unordered_map<std::uint32_t, PreparedSpeakerPcm> shots;
        std::vector<std::string> diagnostics;
        // Labels for observed events only. A name match cannot authorize playback.
        std::unordered_map<std::uint32_t, std::string> candidates;
    };

    namespace ship_speaker
    {
        struct FireEvent { std::uint32_t id; std::string_view family; };
        inline constexpr std::uint32_t horizonCannonId = 0x38DBBDF3u;
        inline constexpr std::string_view horizonCannonName = "WPNShip_Horizon_Cannon_A_Fire_PCSemi";

        // IDs also recognized by observeShipDualTriggerWwise. No inference from
        // a trigger press, a nearby ship, an unrelated sample or a similar name.
        inline constexpr FireEvent fireEvents[]{
            {horizonCannonId, "ballistic"}, {0x490502BDu, "ballistic"},
            {0x7F83A79Bu, "laser"},     {0xCE7B2EB1u, "laser"},
            {0xC8BBBCEAu, "particle"},  {0x6846C9ECu, "missile"}, {0x7A1A570Cu, "em"}
        };

        inline constexpr std::uint32_t systemProbes[]{
            0x59747D8Au, 0xED8BE7E7u, 0x89E658E8u, 0x06638D4Eu, 0xF401B1A9u,
            0xCC0A377Au, 0xD72F57B2u, 0x3C8300F3u, 0x50E4AE5Au, 0x22B8F8EFu,
            0x5AD69117u, 0x591EE9FFu, 0x456ED309u, 0x543090FEu
        };

        inline std::string label(std::string_view value, std::size_t limit = 160u)
        {
            if (value.size() > limit) value.remove_prefix(value.size() - limit);
            std::string result(value);
            for (auto& c : result) {
                if (static_cast<unsigned char>(c) < 32u || c == '"') c = ' ';
            }
            return result;
        }

        inline std::string folded(std::string_view value)
        {
            std::string result(value);
            for (auto& c : result) {
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
            }
            return result;
        }

        // Discovery covers both meaningful event names and anonymous event
        // aliases with a ship-specific referenced filename. Never read audio here.
        inline bool shipName(std::string_view name)
        {
            if (name.empty()) return false;
            const auto text = folded(name.substr(0, 512u));
            for (const auto term : {"ship", "cockpit", "gravdrive", "grav_drive", "gravjump",
                                    "grav_jump", "dogfight", "spaceflight", "docking", "shield",
                                    "missilelock", "missile_lock", "targetlock", "target_lock",
                                    "boost", "thruster", "takeoff", "touchdown", "warning", "alarm"})
                if (text.find(term) != std::string::npos) return true;
            return false;
        }

        inline void discover(const WwiseSoundBanksInfoIndex& index, ShipSpeakerBank& bank)
        {
            for (const auto& [id, records] : index.eventsById) {
                if (bank.candidates.size() >= 4096u) break;
                if (!id) continue;
                for (const auto& record : records) {
                    const bool named = shipName(record.eventName) || shipName(record.bankName);
                    std::string sample;
                    for (const auto mediaId : record.referencedMediaIds) {
                        const auto it = index.mediaById.find(mediaId);
                        if (it == index.mediaById.end()) continue;
                        const auto& m = it->second;
                        const bool byName = shipName(m.shortName);
                        const bool byPath = !byName && shipName(m.originalPath);
                        if (!named && !byName && !byPath) continue;
                        const auto& path = byPath || m.shortName.empty() ? m.originalPath : m.shortName;
                        sample = " media=" + std::to_string(mediaId) + " " + label(path, 96);
                        break;
                    }
                    if (!named && sample.empty()) continue;
                    bank.candidates.emplace(id, label(record.eventName, 96) + sample);
                    break;
                }
            }
        }

        // Some Horizon layers use a numbered source name instead of Fire_PC.
        // Restrict that form to the named player event, a ship weapon path
        // and a whole class-A Horizon cannon basename, never a partial match.
        inline bool numberedHorizonCannon(std::string_view name)
        {
            auto path = folded(name);
            std::replace(path.begin(), path.end(), '\\', '/');
            if ((!path.starts_with("wpn/ship/") && !path.starts_with("sfx/wpn/ship/")) ||
                !path.ends_with(".wav")) return false;
            auto stem = std::string_view(path).substr(path.find_last_of('/') + 1);
            stem.remove_suffix(4);
            for (const std::string_view prefix : {"wpn_ship_horizon_cannon_a_", "wpn_ship_cannon_a_horizon_",
                                                  "wpn_ship_cannon_horizon_a_"}) {
                if (!stem.starts_with(prefix)) continue;
                const auto number = stem.substr(prefix.size());
                return number.size() == 2 && number.find_first_not_of("0123456789") == std::string_view::npos;
            }
            return false;
        }

        // Only rank a player fire layer in the event's own media list.
        // Require whole tokens. In particular "NPC" does not establish "PC".
        inline int shotRank(const WwiseMediaMetadata& media, std::string_view family,
                            std::uint32_t eventId = 0, std::string_view eventName = {})
        {
            if (!media.mediaId || family.empty() || media.shortName.size() > 1024u ||
                media.originalPath.size() > 1024u) return 0;
            auto text = folded(media.shortName + " " + media.originalPath);
            for (auto& c : text) {
                if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9')) c = ' ';
            }
            text = " " + text + " ";
            const auto has = [&](std::string_view token) {
                return text.find(" " + std::string(token) + " ") != std::string::npos;
            };
            const bool horizon = eventId == horizonCannonId && family == "ballistic";
            if ((!has("wpn") || !has("ship")) && !(horizon && has("wpnship"))) return 0;
            bool numbered = false;
            if (horizon) {
                if (!has("cannon") && !has("ballistic") && !(has("projectile") && has("horizon"))) return 0;
                const bool explicitFire = (has("fire") && (has("pc") || has("pcsemi"))) ||
                                          has("firepc") || has("firepcsemi");
                if (!explicitFire) {
                    if (eventName != horizonCannonName || !numberedHorizonCannon(media.shortName)) return 0;
                    numbered = true;
                }
                for (const auto token : {"npcsemi", "firenpc", "firenpcsemi", "shake", "cockpitshake",
                                         "weaponsfire", "starborn", "flyby", "whizby"})
                    if (has(token)) return 0;
            } else if (!has("fire") || !has("pc") || !has(family)) return 0;
            for (const auto other : {"ballistic", "laser", "particle", "missile", "em"})
                if (other != family && has(other)) return 0;
            for (const auto reject : {"npc", "tail", "tails", "reload", "impact", "start", "stop",
                                      "end", "loop", "lp", "charge", "dry", "empty", "distant",
                                      "echo", "reverb", "debris", "rumble", "mechanical", "lfe"})
                if (has(reject)) return 0;
            if (numbered) return 1;
            const int view = has("1st") || has("cockpit") ? 3 : has("3rd") ? 2 : 1;
            return horizon ? view + (has("horizon") ? 4 : 1) : view;
        }

        inline constexpr float shotGain = 0.50F;
        inline constexpr std::size_t maxShotFrames = 14400u; // 300 ms at the mixer's 48 kHz.

        inline bool finishShot(PreparedSpeakerPcm& pcm)
        {
            if (pcm.frames.empty()) return false;
            if (pcm.frames.size() > maxShotFrames) {
                pcm.frames.resize(maxShotFrames);
                constexpr std::size_t fade = 480u;
                for (std::size_t i = 0; i < fade; ++i) {
                    auto& frame = pcm.frames[maxShotFrames - 1u - i];
                    const float scale = static_cast<float>(i) / static_cast<float>(fade);
                    frame.left *= scale;
                    frame.right *= scale;
                }
            }
            bool audible = false;
            for (const auto& frame : pcm.frames) {
                if (!std::isfinite(frame.left) || !std::isfinite(frame.right)) return false;
                if (std::abs(frame.left) > 0.0001F || std::abs(frame.right) > 0.0001F) audible = true;
            }
            if (!audible) return false;
            pcm.gain = shotGain;
            pcm.category = SpeakerCategory::ShipSystems;
            pcm.exclusiveVoice.reset();
            return true;
        }
    }
}
