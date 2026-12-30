#pragma once
#include <StarfieldDualSense/EdgeMappingConfig.h>

namespace sds {
inline int edgeTargetCategory(EdgeTarget t) noexcept {
    if(t.kind==EdgeTargetKind::NativeAction && EdgeCompanionActions::isCode(t.code))
        return edgeCompanionActions().row(t.code).category;
    if(t.kind==EdgeTargetKind::NativeAction && edgeGyroAction(static_cast<EdgeNativeAction>(t.code))) return 6;
    return t.kind==EdgeTargetKind::NativeAction && edgeSpecificPowerForm(static_cast<EdgeNativeAction>(t.code))?5:static_cast<int>(t.kind)+1;
}
inline constexpr bool edgeSemanticCategory(int category) noexcept {return category>=4;}
// The editor owns draft state separately from the saved/active mapping.
struct EdgeButtonDraft {
    std::array<std::optional<EdgeTarget>,3> targets{};
    std::array<int,3> categories{};
    friend bool operator==(const EdgeButtonDraft&,const EdgeButtonDraft&)=default;
    static EdgeButtonDraft fromBinding(const EdgeBinding& b) {
        EdgeButtonDraft out;
        for(std::size_t i=0;i<b.count && i<out.targets.size();++i) {
            out.targets[i]=b.targets[i];out.categories[i]=edgeTargetCategory(b.targets[i]);
        }
        return out;
    }
    EdgeBinding binding() const {
        EdgeBinding b{};
        for(const auto& t:targets) if(t) b.targets[b.count++]=*t;
        return b;
    }
    const char* error() const {
        unsigned native=0,directions=0;
        for(std::size_t i=0;i<targets.size();++i) {
            if(!targets[i]) {if(categories[i]) return "Select a target for every non-None category.";continue;}
            const auto t=*targets[i];
            if(categories[i]!=edgeTargetCategory(t)) return "Target category does not match its assignment.";
            for(std::size_t j=0;j<i;++j) if(targets[j]==targets[i]) return "Duplicate targets are not allowed.";
            if(t.kind==EdgeTargetKind::NativeAction && ++native>1) return "Only one Native Starfield, Power, Gyro or mod action is allowed per button.";
            if(t.kind==EdgeTargetKind::Controller) {
                const auto index=edgeControllerIndex(t.code);
                if(index && edgeControllerDpad(*index) && ++directions>1) return "Only one D-pad direction is allowed per button.";
            }
        }
        return edgeBindingValid(binding())?nullptr:"Unsupported assignment.";
    }
    bool canChoose(std::size_t slot,EdgeTarget t) const {
        for(std::size_t i=0;i<targets.size();++i) if(i!=slot && targets[i]) {
            const auto other=*targets[i];
            if(t==other) return false;
            if(t.kind==EdgeTargetKind::NativeAction && other.kind==t.kind) return false;
            if(t.kind==EdgeTargetKind::Controller && other.kind==t.kind) {
                const auto a=edgeControllerIndex(t.code),b=edgeControllerIndex(other.code);
                if(a && b && edgeControllerDpad(*a) && edgeControllerDpad(*b)) return false;
            }
        }
        return true;
    }
};
struct EdgeEditorDraft {
    EdgeMappingConfig saved{};
    std::array<EdgeButtonDraft,4> buttons{};
    bool enabled{};
    explicit EdgeEditorDraft(const EdgeMappingConfig& c):saved(c),enabled(c.enabled) {
        for(std::size_t i=0;i<buttons.size();++i) buttons[i]=EdgeButtonDraft::fromBinding(c.bindings[i]);
    }
    bool dirty(std::size_t i) const {return buttons[i]!=EdgeButtonDraft::fromBinding(saved.bindings[i]);}
    bool dirty() const {if(enabled!=saved.enabled) return true;for(std::size_t i=0;i<buttons.size();++i) if(dirty(i)) return true;return false;}
    unsigned duplicateCompanions() const noexcept {
        EdgeBindings b{};
        for(std::size_t i=0;i<buttons.size();++i) b[i]=buttons[i].binding();
        return edgeDuplicateCompanions(b);
    }
    std::optional<EdgeMappingConfig> candidate() const {
        if(duplicateCompanions()) return std::nullopt;
        EdgeMappingConfig out{};out.enabled=enabled;
        for(std::size_t i=0;i<buttons.size();++i) {if(buttons[i].error()) return std::nullopt;out.bindings[i]=buttons[i].binding();}
        return out;
    }
};
inline EdgeMappingConfig edgeSadDefaults() {
    EdgeMappingConfig c{};c.enabled=true;
    c.bindings[0]=*edgeParseBinding("\"Native.Inventory\"");
    c.bindings[1]=*edgeParseBinding("\"Native.Map\"");
    c.bindings[2]=*edgeParseBinding("\"Controller.Cross\"");
    c.bindings[3]=*edgeParseBinding("\"Controller.Square\"");
    return c;
}
}
