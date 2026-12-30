#pragma once
#include <StarfieldDualSense/EdgeCompanionActions.h>
#include <StarfieldDualSense/EdgeControllerDispatch.h>
#include <array>
#include <chrono>
#include <optional>

namespace sds {
// Access only under EdgeNativeActionMailbox's lock. Each transport has a
// different set of live readers. A saved id alone cannot drive a game button.
class EdgeCompanionPad {
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    struct Hold {
        std::uint32_t code{},mask{},provider{};
        std::uint64_t serial{};
    };
    std::array<Hold,4> holds_{};
    std::array<Time,EdgeCompanionActions::capacity> readers_{};
    static constexpr auto lease=std::chrono::milliseconds(200);
    static constexpr std::uint32_t directions=15u;
    bool allowed_{};
    void expire(Time now) noexcept {
        for(auto& h:holds_) if(h.code && now>=readers_[h.provider]) h={};
    }
public:
    void context(bool allowed) noexcept {
        if(!allowed) holds_={};
        allowed_=allowed;
    }
    void stop(std::uint32_t provider) noexcept {
        if(provider>=readers_.size()) return;
        readers_[provider]={};
        for(auto& h:holds_) if(h.code && h.provider==provider) h={};
    }
    void conflict() noexcept {
        for(auto& h:holds_) if(h.mask & directions) h={};
    }
    bool transition(const EdgeCompanionActions::Row& action,bool down,
                    Time now,std::uint64_t serial,bool dpadBusy) noexcept {
        expire(now);
        const auto provider=static_cast<std::uint32_t>(action.category-EdgeCompanionActions::firstCategory);
        if(!down) {
            for(auto& h:holds_) if(h.code==action.code) h={};
            return false;
        }
        if(!allowed_ || provider>=readers_.size() || now>=readers_[provider]) return false;
        const bool dpad=(action.padMask & directions)!=0;
        if(dpad && dpadBusy) return false;
        Hold* blank=nullptr;
        for(auto& h:holds_) {
            if(h.code==action.code || (dpad && (h.mask & directions))) return false;
            if(!h.code) blank=&h;
        }
        if(!blank) return false;
        *blank={action.code,action.padMask,provider,serial};
        return true;
    }
    std::uint32_t poll(std::uint32_t provider,Time now,bool fresh) noexcept {
        if(provider>=readers_.size()) return 0;
        expire(now); // Expired holds must never come back on the next heartbeat.
        if(!fresh) holds_={};
        readers_[provider]=now+lease;
        std::uint32_t result{};
        for(const auto& h:holds_) if(h.code && h.provider==provider) result|=h.mask;
        return result;
    }
    void merge(EdgeControllerSample& sample,Time now) const noexcept {
        // The low four bits opt into native Favorites delivery. Private
        // actions are only visible to their provider, never to the game.
        for(const auto& h:holds_) {
            if(!(h.mask & directions) || now>=readers_[h.provider]) continue;
            for(std::size_t i=0;i<kEdgeControllerCount;++i) {
                if(edgeControllerDpad(i) && kEdgeControllerXInput[i]==h.mask) {
                    sample.held[i]=true;
                    sample.serial[i]=h.serial;
                    return;
                }
            }
        }
    }
};
} // namespace sds
