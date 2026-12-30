#pragma once
#include <StarfieldDualSense/EdgeNativeActionMailbox.h>
#include <string_view>
#include <string>

namespace sds {
// Phase 8 B4: native actions may share a binding with PC/controller targets.
// Keep one semantic target per binding: discrete requests use a single pending slot.
inline constexpr std::array<std::string_view,4> kEdgeBindingKeys{
    "EdgeLeftFn", "EdgeRightFn", "EdgeLeftBack", "EdgeRightBack"};
struct EdgeMappingConfig {
    bool enabled{};
    EdgeBindings bindings{};
    unsigned invalidMask{}; // bits 0..3 = mapping, bit 4 = master switch
    friend constexpr bool operator==(const EdgeMappingConfig&,const EdgeMappingConfig&)=default;
    constexpr EdgeBindings effectiveBindings() const noexcept {
        return enabled && !(invalidMask&16u) ? bindings : EdgeBindings{};
    }
};
inline constexpr std::string_view edgeTrim(std::string_view s) noexcept {
    constexpr std::string_view ws=" \t\r\n";
    const auto first=s.find_first_not_of(ws);
    if(first==s.npos) return {};
    return s.substr(first,s.find_last_not_of(ws)-first+1);
}
inline std::optional<EdgeTarget> edgeParseTarget(std::string_view s) noexcept {
    const auto dot=s.find('.');
    if(dot==s.npos) return std::nullopt;
    const auto kind=s.substr(0,dot), name=s.substr(dot+1);
    if(kind=="Keyboard" || kind=="Mouse") {
        const auto targetKind=kind=="Keyboard"?EdgeTargetKind::Keyboard:EdgeTargetKind::Mouse;
        for(std::size_t i=0;i<kEdgePcTargets.size();++i)
            if(kEdgePcTargets[i].kind==targetKind && name==kEdgePcNames[i]) return kEdgePcTargets[i];
    } else if(kind=="Controller") {
        for(auto b:kEdgeControllerButtons) {
            const auto id=static_cast<std::uint32_t>(b);
            if(name==edgeControllerName(id)) return EdgeTarget{EdgeTargetKind::Controller,id};
        }
    } else if(kind=="Power") {
        for(auto a:kEdgeSpecificPowerActions)
            if(name==edgeNativeActionName(a)) return EdgeTarget{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(a)};
    } else if(kind=="Gyro") {
        for(auto a:kEdgeGyroActions)
            if(name==edgeNativeActionName(a)) return EdgeTarget{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(a)};
    } else if(kind=="Mod") {
        if(const auto code=edgeCompanionActions().resolve(name))
            return EdgeTarget{EdgeTargetKind::NativeAction,code};
    } else if(kind=="Native") {
        for(auto a:kEdgeNativeActions)
            if(name==edgeNativeActionName(a)) return EdgeTarget{EdgeTargetKind::NativeAction,static_cast<std::uint32_t>(a)};
    }
    return std::nullopt;
}
inline std::optional<EdgeBinding> edgeParseBinding(std::string_view value) noexcept {
    value=edgeTrim(value);
    if(value.size()<2 || (value.front()!='"' && value.front()!='\'') || value.back()!=value.front()) return std::nullopt;
    value=edgeTrim(value.substr(1,value.size()-2));
    EdgeBinding b{};
    if(value.empty() || value=="None") return b;
    for(;;) {
        const auto plus=value.find('+');
        const auto target=edgeParseTarget(edgeTrim(value.substr(0,plus)));
        if(!target || b.count>=b.targets.size()) return std::nullopt;
        for(std::size_t i=0;i<b.count;++i) if(b.targets[i]==*target) return std::nullopt;
        b.targets[b.count++]=*target;
        if(plus==value.npos) break;
        value=value.substr(plus+1);
    }
    unsigned directions=0, nativeActions=0;
    for(std::size_t i=0;i<b.count;++i) {
        if(b.targets[i].kind==EdgeTargetKind::NativeAction && ++nativeActions>1) return std::nullopt;
        if(b.targets[i].kind==EdgeTargetKind::Controller) {
            const auto idx=edgeControllerIndex(b.targets[i].code);
            if(idx && edgeControllerDpad(*idx) && ++directions>1) return std::nullopt;
        }
    }
    return b;
}
// Canonical names shared by menu, TOML writer and parser.
inline std::string edgeTargetName(EdgeTarget target) {
    if(const auto i=edgePcIndex(target))
        return std::string(target.kind==EdgeTargetKind::Keyboard?"Keyboard.":"Mouse.")+kEdgePcNames[*i];
    if(target.kind==EdgeTargetKind::Controller && edgeControllerIndex(target.code))
        return std::string("Controller.")+edgeControllerName(target.code);
    if(target.kind==EdgeTargetKind::NativeAction) {
        if(EdgeCompanionActions::isCode(target.code)) {
            const auto row=edgeCompanionActions().row(target.code);
            return row.id ? std::string("Mod.")+row.id : std::string{};
        }
        for(auto a:kEdgeGyroActions) if(static_cast<std::uint32_t>(a)==target.code)
            return std::string("Gyro.")+edgeNativeActionName(a);
        for(auto a:kEdgeNativeActions) if(static_cast<std::uint32_t>(a)==target.code)
            return std::string("Native.")+edgeNativeActionName(a);
        for(auto a:kEdgeSpecificPowerActions) if(static_cast<std::uint32_t>(a)==target.code)
            return std::string("Power.")+edgeNativeActionName(a);
    }
    return {};
}
inline std::string edgeBindingText(const EdgeBinding& binding) {
    if(!binding.count) return "None";
    std::string text;
    for(std::size_t i=0;i<binding.count && i<binding.targets.size();++i) {
        if(i) text += "+";
        text += edgeTargetName(binding.targets[i]);
    }
    return text;
}
inline bool edgeBindingValid(const EdgeBinding& b) {
    if(b.count>b.targets.size()) return false;
    const auto parsed=edgeParseBinding("\""+edgeBindingText(b)+"\"");
    if(!parsed || parsed->count!=b.count) return false;
    for(std::size_t i=0;i<b.count;++i) if(parsed->targets[i]!=b.targets[i]) return false;
    return true;
}
// Match SAD's scalar TOML subset, but only consume root-level Edge keys.
// Duplicate keys fail closed even when a later duplicate is syntactically valid.
inline EdgeMappingConfig parseEdgeMappingConfig(std::string_view text) noexcept {
    EdgeMappingConfig out{};
    unsigned seen=0;
    bool root=true;
    if(text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    while(!text.empty()) {
        const auto end=text.find('\n');
        auto line=text.substr(0,end);
        text=end==text.npos?std::string_view{}:text.substr(end+1);
        line=edgeTrim(line.substr(0,line.find('#')));
        if(line.empty()) continue;
        if(line.front()=='[') {root=false;continue;}
        if(!root) continue;
        const auto eq=line.find('=');
        if(eq==line.npos) continue;
        const auto key=edgeTrim(line.substr(0,eq)), value=edgeTrim(line.substr(eq+1));
        if(key=="EdgeMappingsEnabled") {
            if((seen&16u) || (value!="true" && value!="false")) out.invalidMask|=16u;
            seen|=16u;out.enabled=value=="true" && !(out.invalidMask&16u);
            continue;
        }
        for(std::size_t i=0;i<kEdgeBindingKeys.size();++i) {
            if(key!=kEdgeBindingKeys[i]) continue;
            const unsigned bit=1u<<i;
            const auto binding=edgeParseBinding(value);
            if((seen&bit) || !binding) {out.invalidMask|=bit;out.bindings[i]={};}
            else out.bindings[i]=*binding;
            seen|=bit;
        }
    }
    const auto duplicates=edgeDuplicateCompanions(out.bindings);
    out.invalidMask|=duplicates;
    for(std::size_t i=0;i<out.bindings.size();++i)
        if(duplicates&(1u<<i)) out.bindings[i]={};
    return out;
}
// Startup snapshot for diagnostics only; active bindings live in the mailbox.
inline EdgeBindings edgeStartupBindings{};
// Up to 12 distinct configured targets plus the six legacy evidence slots.
// Preserve the Phase 7 atomic single-frame design; never truncate catalog lanes.
inline constexpr std::size_t kEdgePcPressSlotCount=18;
inline constexpr std::uint8_t kEdgePcNoPressSlot=0xFF;
constexpr auto edgePcPressSlots(const EdgeBindings& bindings) noexcept {
    std::array<std::uint8_t,kEdgePcTargetCount> slots{};slots.fill(kEdgePcNoPressSlot);
    for(std::size_t i=0;i<6;++i) slots[i]=static_cast<std::uint8_t>(i);
    std::uint8_t next=6;
    for(const auto& binding:bindings) for(std::size_t j=0;j<binding.count && j<binding.targets.size();++j)
        if(const auto i=edgePcIndex(binding.targets[j]); i && slots[*i]==kEdgePcNoPressSlot && next<kEdgePcPressSlotCount)
            slots[*i]=next++;
    return slots;
}
}
