#pragma once
#include <StarfieldDualSense/EdgeMappingEngine.h>
#include <optional>

namespace sds {
// Internal Build 3 combination profile. Keep the original lane indices so
// Build 2 ownership regressions still exercise the same four single targets.
inline constexpr bool kEdgePhase5PcTest = true;
inline constexpr std::array<EdgeTarget,83> kEdgePcTargets{{
    {EdgeTargetKind::Keyboard,0x76}, // F7
    {EdgeTargetKind::Keyboard,0x09}, // Tab
    {EdgeTargetKind::Mouse,0x02}, // MouseRight
    {EdgeTargetKind::Mouse,0x01}, // MouseLeft
    {EdgeTargetKind::Keyboard,0xA2}, // LeftCtrl
    {EdgeTargetKind::Keyboard,0xA0}, // LeftShift
    {EdgeTargetKind::Keyboard,0xA3}, // RightCtrl
    {EdgeTargetKind::Keyboard,0xA1}, // RightShift
    {EdgeTargetKind::Mouse,0x04}, // MouseMiddle
    {EdgeTargetKind::Mouse,0x05}, // MouseX1
    {EdgeTargetKind::Mouse,0x06}, // MouseX2
    {EdgeTargetKind::Keyboard,0x41}, // A
    {EdgeTargetKind::Keyboard,0x42}, // B
    {EdgeTargetKind::Keyboard,0x43}, // C
    {EdgeTargetKind::Keyboard,0x44}, // D
    {EdgeTargetKind::Keyboard,0x45}, // E
    {EdgeTargetKind::Keyboard,0x46}, // F
    {EdgeTargetKind::Keyboard,0x47}, // G
    {EdgeTargetKind::Keyboard,0x48}, // H
    {EdgeTargetKind::Keyboard,0x49}, // I
    {EdgeTargetKind::Keyboard,0x4A}, // J
    {EdgeTargetKind::Keyboard,0x4B}, // K
    {EdgeTargetKind::Keyboard,0x4C}, // L
    {EdgeTargetKind::Keyboard,0x4D}, // M
    {EdgeTargetKind::Keyboard,0x4E}, // N
    {EdgeTargetKind::Keyboard,0x4F}, // O
    {EdgeTargetKind::Keyboard,0x50}, // P
    {EdgeTargetKind::Keyboard,0x51}, // Q
    {EdgeTargetKind::Keyboard,0x52}, // R
    {EdgeTargetKind::Keyboard,0x53}, // S
    {EdgeTargetKind::Keyboard,0x54}, // T
    {EdgeTargetKind::Keyboard,0x55}, // U
    {EdgeTargetKind::Keyboard,0x56}, // V
    {EdgeTargetKind::Keyboard,0x57}, // W
    {EdgeTargetKind::Keyboard,0x58}, // X
    {EdgeTargetKind::Keyboard,0x59}, // Y
    {EdgeTargetKind::Keyboard,0x5A}, // Z
    {EdgeTargetKind::Keyboard,0x30}, // 0
    {EdgeTargetKind::Keyboard,0x31}, // 1
    {EdgeTargetKind::Keyboard,0x32}, // 2
    {EdgeTargetKind::Keyboard,0x33}, // 3
    {EdgeTargetKind::Keyboard,0x34}, // 4
    {EdgeTargetKind::Keyboard,0x35}, // 5
    {EdgeTargetKind::Keyboard,0x36}, // 6
    {EdgeTargetKind::Keyboard,0x37}, // 7
    {EdgeTargetKind::Keyboard,0x38}, // 8
    {EdgeTargetKind::Keyboard,0x39}, // 9
    {EdgeTargetKind::Keyboard,0x70}, // F1
    {EdgeTargetKind::Keyboard,0x71}, // F2
    {EdgeTargetKind::Keyboard,0x72}, // F3
    {EdgeTargetKind::Keyboard,0x73}, // F4
    {EdgeTargetKind::Keyboard,0x74}, // F5
    {EdgeTargetKind::Keyboard,0x75}, // F6
    {EdgeTargetKind::Keyboard,0x77}, // F8
    {EdgeTargetKind::Keyboard,0x78}, // F9
    {EdgeTargetKind::Keyboard,0x79}, // F10
    {EdgeTargetKind::Keyboard,0x7A}, // F11
    {EdgeTargetKind::Keyboard,0x7B}, // F12
    {EdgeTargetKind::Keyboard,0x08}, // Backspace
    {EdgeTargetKind::Keyboard,0x0D}, // Enter
    {EdgeTargetKind::Keyboard,0x1B}, // Escape
    {EdgeTargetKind::Keyboard,0x20}, // Space
    {EdgeTargetKind::Keyboard,0x21}, // PageUp
    {EdgeTargetKind::Keyboard,0x22}, // PageDown
    {EdgeTargetKind::Keyboard,0x23}, // End
    {EdgeTargetKind::Keyboard,0x24}, // Home
    {EdgeTargetKind::Keyboard,0x25}, // Left
    {EdgeTargetKind::Keyboard,0x26}, // Up
    {EdgeTargetKind::Keyboard,0x27}, // Right
    {EdgeTargetKind::Keyboard,0x28}, // Down
    {EdgeTargetKind::Keyboard,0x2D}, // Insert
    {EdgeTargetKind::Keyboard,0x2E}, // Delete
    {EdgeTargetKind::Keyboard,0xBA}, // Semicolon
    {EdgeTargetKind::Keyboard,0xBB}, // Equals
    {EdgeTargetKind::Keyboard,0xBC}, // Comma
    {EdgeTargetKind::Keyboard,0xBD}, // Minus
    {EdgeTargetKind::Keyboard,0xBE}, // Period
    {EdgeTargetKind::Keyboard,0xBF}, // Slash
    {EdgeTargetKind::Keyboard,0xC0}, // Grave
    {EdgeTargetKind::Keyboard,0xDB}, // LeftBracket
    {EdgeTargetKind::Keyboard,0xDC}, // Backslash
    {EdgeTargetKind::Keyboard,0xDD}, // RightBracket
    {EdgeTargetKind::Keyboard,0xDE}, // Quote
}};
inline constexpr auto kEdgePcTargetCount=kEdgePcTargets.size();
inline constexpr std::size_t kEdgePcCtrl=4, kEdgePcShift=5;
inline constexpr std::array<std::size_t,4> kEdgePcModifiers{4,5,6,7};
constexpr bool edgePcModifier(std::size_t i) noexcept { return i>=4 && i<=7; }
// Modifier-first, stable catalog order; reverse for release.
inline constexpr auto kEdgePcPressOrder=[] {
    std::array<std::size_t,kEdgePcTargetCount> order{};std::size_t n=0;
    for(auto i:kEdgePcModifiers) order[n++]=i;
    for(std::size_t i=0;i<kEdgePcTargetCount;++i) if(!edgePcModifier(i)) order[n++]=i;
    return order;
}();
constexpr EdgeBindings edgePhase5SingleBindings() noexcept {
    EdgeBindings b{};
    for(std::size_t i=0;i<b.size();++i) { b[i].count=1; b[i].targets[0]=kEdgePcTargets[i]; }
    return b;
}
constexpr EdgeBindings edgePhase5Bindings() noexcept {
    EdgeBindings b{};
    b[0]={{kEdgePcTargets[kEdgePcCtrl],kEdgePcTargets[0]},2};
    b[1]={{kEdgePcTargets[kEdgePcCtrl],kEdgePcTargets[1]},2};
    b[2]={{kEdgePcTargets[kEdgePcShift],kEdgePcTargets[2]},2};
    b[3]={{kEdgePcTargets[kEdgePcCtrl],kEdgePcTargets[kEdgePcShift],kEdgePcTargets[3]},3};
    return b;
}
constexpr std::optional<std::size_t> edgePcIndex(EdgeTarget t) noexcept {
    for(std::size_t i=0;i<kEdgePcTargets.size();++i) if(kEdgePcTargets[i]==t) return i;
    return std::nullopt;
}
inline constexpr std::array<const char*,kEdgePcTargetCount> kEdgePcNames{
    "F7","Tab","MouseRight","MouseLeft","LeftCtrl","LeftShift","RightCtrl","RightShift","MouseMiddle","MouseX1","MouseX2","A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z","0","1","2","3","4","5","6","7","8","9","F1","F2","F3","F4","F5","F6","F8","F9","F10","F11","F12","Backspace","Enter","Escape","Space","PageUp","PageDown","End","Home","Left","Up","Right","Down","Insert","Delete","Semicolon","Equals","Comma","Minus","Period","Slash","Grave","LeftBracket","Backslash","RightBracket","Quote"};
// Use a tag representable even through a 32-bit extra-info path. Treat the
// injected flag independently: a lost tag must not turn our own DOWN into
// a physical ownership transfer. Other synthetic input is not physical proof.
inline constexpr std::uint32_t kEdgePcInputTag=0x53414435u;
enum class EdgePcOrigin { Physical, Self, OtherInjected };
constexpr EdgePcOrigin edgePcOrigin(std::uintptr_t extra,bool injected) noexcept {
    if(extra==kEdgePcInputTag) return EdgePcOrigin::Self;
    return injected ? EdgePcOrigin::OtherInjected : EdgePcOrigin::Physical;
}
// B4: cancel before the usual Alt+Tab foreground transition. A physical
// Alt DOWN observed between polls must invalidate at least one ledger tick,
// even if Alt is already up when the worker next evaluates eligibility.
// Only the existing output worker uses this state; no keyboard interception.
class EdgePcFocusGuard {
public:
    void noteAltDown() noexcept { _pending=true; }
    bool blocksDown(bool altHeld) const noexcept { return _pending || altHeld; }
    bool takeBlocked(bool altHeld) noexcept {
        const bool blocked=blocksDown(altHeld);
        _pending=false;
        return blocked;
    }
private:
    bool _pending{};
};
struct EdgePcSample {
    std::array<bool,kEdgePcTargetCount> held{};
    std::array<std::uint64_t,kEdgePcTargetCount> serial{};
};
// Single worker ledger. Only a successful UP or a confirmed physical DOWN
// can discharge a successful synthetic DOWN. A failed UP is sticky, even if
// a fresh mapped press arrives before the retry. Never swallow physical input.
class EdgePcOutput {
public:
    void external(std::size_t i,bool down) noexcept {
        if(i>=kEdgePcTargetCount) return;
        _upSeen[i]=false;
        _external[i]=down;
        if(down) {
            // The physical owner will release this shared OS input lane.
            _owned[i]=false;
            _releasePending[i]=false;
            _ownedSerial[i]=0;
        } else if(_owned[i]) {
            // An unmatched physical UP may have cleared the OS bit. Still
            // honor our release obligation, then reassert if mapping is held.
            _releasePending[i]=true;
        }
    }
    EdgePcOrigin observe(std::size_t i,bool down,std::uintptr_t extra,bool injected) noexcept {
        const auto origin=edgePcOrigin(extra,injected);
        if(origin==EdgePcOrigin::Physical) external(i,down);
        return origin;
    }
    template<class Emit,class AlreadyDown>
    void tick(const EdgePcSample& s,bool eligible,unsigned transport,Emit&& emit,AlreadyDown&& alreadyDown) {
        const bool rebaseline=transport!=_transport || !_eligible;
        _transport=transport;
        _eligible=eligible;
        std::array<bool,kEdgePcTargetCount> want{};
        for(std::size_t i=0;i<kEdgePcTargetCount;++i) {
            // A missing physical UP used to block this target until remap.
            // A hook DOWN can precede the OS state update. Require UP on two
            // successive worker polls, even while idle, so a later tap works
            // immediately. Never synthesize an UP for someone else's key.
            if(_external[i]) {
                if(!eligible || rebaseline || alreadyDown(i)) {
                    _upSeen[i]=false;
                } else if(_upSeen[i]) {
                    _external[i]=false;
                    _upSeen[i]=false;
                    ++_recovered;
                } else {
                    _upSeen[i]=true;
                }
            }
            if(!eligible || rebaseline) _blocked[i]=s.serial[i];
            want[i]=eligible && s.held[i] && s.serial[i]!=0 && s.serial[i]!=_blocked[i];
            if(_owned[i] && (!want[i] || rebaseline || _ownedSerial[i]!=s.serial[i]))
                _releasePending[i]=true;
        }
        // Release action keys/buttons first. If an action UP fails, retain
        // modifier ownership until its outstanding release debt is cleared.
        for(auto it=kEdgePcPressOrder.rbegin();it!=kEdgePcPressOrder.rend();++it) {
            const auto i=*it;
            if(edgePcModifier(i)) {
                bool actionDebt=false;
                for(std::size_t j=0;j<kEdgePcTargetCount;++j)
                    if(!edgePcModifier(j) && _releasePending[j]) actionDebt=true;
                for(auto mod:kEdgePcModifiers) if(mod>i && _releasePending[mod]) actionDebt=true;
                if(actionDebt) break;
            }
            if(_owned[i] && _releasePending[i] && !_external[i]) {
                if(emit(i,false)) {
                    _owned[i]=false;
                    _releasePending[i]=false;
                    _ownedSerial[i]=0;
                }
            }
        }
        for(bool pending:_releasePending) if(pending) return;
        for(const auto i:kEdgePcPressOrder) {
            if(!edgePcModifier(i)) {
                // A failed modifier DOWN must not degrade a chord into an
                // unmodified action. Physical/pre-existing held modifiers
                // satisfy the chord without becoming synthetic ownership.
                for(const auto mod:kEdgePcModifiers)
                    if(s.held[mod] && (!want[mod] || (!_owned[mod] && !alreadyDown(mod)))) return;
            }
            if(!_external[i] && !_owned[i] && want[i] && !alreadyDown(i)) {
                if(emit(i,true) && !_external[i]) {
                    _owned[i]=true;
                    _ownedSerial[i]=s.serial[i];
                }
            }
        }
    }
    bool ownsAny() const noexcept { for(bool b:_owned) if(b) return true; return false; }
    bool owns(std::size_t i) const noexcept { return i<kEdgePcTargetCount && _owned[i]; }
    unsigned takeRecovered() noexcept { const auto count=_recovered; _recovered=0; return count; }
private:
    std::array<bool,kEdgePcTargetCount> _external{},_upSeen{},_owned{},_releasePending{};
    std::array<std::uint64_t,kEdgePcTargetCount> _blocked{},_ownedSerial{};
    unsigned _recovered{};
    unsigned _transport{};
    bool _eligible{};
};
} // namespace sds
