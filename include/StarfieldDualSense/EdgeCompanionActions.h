#pragma once

#include <array>
#include <cstdint>
#include <mutex>
#include <string_view>
#include <vector>

namespace sds {
// Stored as Mod.Provider.Action in TOML. Codes are process-local indices only.
// Resolve a saved ID even before its plugin registers, without exposing inactive
// actions as new choices. Slots never move or get reused during this process.
class EdgeCompanionActions {
public:
    static constexpr std::uint32_t base=0x40000000u;
    static constexpr std::uint32_t capacity=128;
    static constexpr int firstCategory=7;
    static constexpr bool isCode(std::uint32_t code) noexcept {
        return code>=base && code-base<capacity;
    }
    struct Row {
        std::uint32_t code{};
        int category{};
        const char* id{};
        const char* mod{};
        const char* action{};
        std::uint32_t padMask{};
    };
    std::uint32_t resolve(std::string_view id) noexcept {
        if(!validId(id)) return 0;
        std::scoped_lock lock(mutex_);
        return resolveLocked(id);
    }
    bool registerAction(const char* id,const char* mod,const char* action,std::uint32_t padMask=0) {
        // Zero preserves the original consume-once protocol. Pad actions
        // select exactly one direction or one of 16 provider-private bits.
        if((padMask & 0xFFF0u) || (padMask & (padMask-1u))) return false;
        if(!id || !mod || !action || !validId(id) || !label(mod) || !label(action)) return false;
        const std::string_view provider=prefix(id);
        std::scoped_lock lock(mutex_);
        for(std::uint32_t i=0;i<count_;++i) {
            const auto& entry=slots_[i];
            if(!entry.mod[0]) continue;
            const bool sameProvider=prefix(entry.id)==provider;
            const bool sameMod=std::string_view(entry.mod)==mod;
            if(sameProvider!=sameMod) return false;
            if(sameProvider && (std::string_view(entry.action)==action || std::string_view(entry.id)==id ||
                (padMask && entry.padMask==padMask)))
                return std::string_view(entry.action)==action && std::string_view(entry.id)==id && entry.padMask==padMask;
        }
        const auto code=resolveLocked(id);
        if(!code) return false;
        auto& slot=slots_[code-base];
        slot.padMask=padMask;
        copy(slot.mod,mod);
        copy(slot.action,action);
        return true;
    }
    std::uint32_t padProvider(std::string_view name) const {
        std::scoped_lock lock(mutex_);
        for(std::uint32_t i=0;i<count_;++i)
            if(slots_[i].padMask && prefix(slots_[i].id)==name)
                return static_cast<std::uint32_t>(slots_[i].category-firstCategory);
        return capacity;
    }
    std::uint32_t lookup(const char* id) const {
        if(!id) return 0;
        std::scoped_lock lock(mutex_);
        for(std::uint32_t i=0;i<count_;++i)
            if(slots_[i].mod[0] && std::string_view(slots_[i].id)==id) return base+i;
        return 0;
    }
    // All returned strings have immutable, process-lifetime storage. Do not
    // return pointers to labels until the provider has actually registered.
    Row row(std::uint32_t code) const {
        std::scoped_lock lock(mutex_);
        if(!isCode(code) || code-base>=count_) return {};
        return rowLocked(code-base);
    }
    std::vector<Row> menu() const {
        std::scoped_lock lock(mutex_);
        std::vector<Row> rows;
        for(std::uint32_t i=0;i<count_;++i)
            if(slots_[i].mod[0]) rows.push_back(rowLocked(i));
        return rows;
    }
private:
    static constexpr std::size_t idSize=96, labelSize=64;
    struct Slot {
        char id[idSize+1]{},mod[labelSize+1]{},action[labelSize+1]{};
        int category{};
        std::uint32_t padMask{};
    };
    static std::string_view prefix(std::string_view id) noexcept { return id.substr(0,id.find('.')); }
    static bool validId(std::string_view id) noexcept {
        const auto dot=id.find('.');
        if(id.size()>idSize || dot==id.npos || dot==0 || dot+1==id.size() || id.find('.',dot+1)!=id.npos) return false;
        for(const char c:id) if(!((c>='A' && c<='Z') || (c>='a' && c<='z') ||
            (c>='0' && c<='9') || c=='_' || c=='-' || c=='.')) return false;
        return true;
    }
    static bool label(std::string_view s) noexcept {
        if(s.empty() || s.size()>labelSize || s.front()==' ' || s.back()==' ') return false;
        for(unsigned char c:s) if(c<32 || c==127 || c=='#') return false;
        return true;
    }
    static void copy(char* buffer,std::string_view s) noexcept {
        s.copy(buffer,s.size());
        buffer[s.size()]=0;
    }
    std::uint32_t resolveLocked(std::string_view id) noexcept {
        int category=firstCategory+static_cast<int>(count_);
        const auto provider=prefix(id);
        for(std::uint32_t i=0;i<count_;++i) {
            if(id==slots_[i].id) return base+i;
            if(provider==prefix(slots_[i].id)) category=slots_[i].category;
        }
        if(count_==capacity) return 0;
        auto& entry=slots_[count_];
        copy(entry.id,id);
        entry.category=category;
        return base+count_++;
    }
    Row rowLocked(std::uint32_t i) const noexcept {
        const auto& entry=slots_[i];
        return {base+i,entry.category,entry.id,entry.mod[0]?entry.mod:nullptr,entry.mod[0]?entry.action:nullptr,entry.padMask};
    }
    mutable std::mutex mutex_;
    std::array<Slot,capacity> slots_{};
    std::uint32_t count_{};
};
inline EdgeCompanionActions& edgeCompanionActions() noexcept {
    static EdgeCompanionActions registry;
    return registry;
}
}
