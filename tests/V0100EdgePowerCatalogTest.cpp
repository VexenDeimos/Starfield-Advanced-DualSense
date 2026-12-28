#include <StarfieldDualSense/EdgeEditorDraft.h>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
using namespace sds;
static void check(bool ok,const char* what) {
    if(!ok){std::cerr<<"FAIL: "<<what<<"\n"; std::exit(1);}
}
int main() {
    check(kEdgePowerCatalog.size()==24 && kEdgeSpecificPowerActions.size()==24,"complete power catalog");
    std::set<std::string> names;
    std::set<std::uint32_t> spells,perks,actions;
    for(const auto& e:kEdgePowerCatalog) {
        const auto token=std::string("Power.")+e.token;
        check(names.insert(token).second && spells.insert(e.spellForm).second &&
              perks.insert(e.rankPerk).second &&
              actions.insert(static_cast<std::uint32_t>(e.action)).second,"unique power identities");
        check(edgeSpecificPower(e.action)==&e && edgeSpecificPowerForm(e.action)==e.spellForm
              && edgeSpecificPowerRankPerk(e.action)==e.rankPerk,"exact descriptor lookup");
        const auto binding=edgeParseBinding("\""+token+"\"");
        check(binding && edgeBindingText(*binding)==token && edgeBindingValid(*binding),"canonical binding roundtrip");
        check(binding->targets[0].code==static_cast<std::uint32_t>(e.action),"stable action identity");
        check(!edgePhase3MenuAction(e.action),"specific power is not menu action");
        auto draft=EdgeButtonDraft::fromBinding(*binding);
        check(draft.categories[0]==5 && !draft.error(),"Powers category is valid");
        check(!edgeParseBinding("\""+token+"+Native.UsePower\""),"cannot combine two native actions");
        check(!edgeParseTarget(std::string("Native.")+e.token),"native namespace isolation");
        auto config=parseEdgeMappingConfig("EdgeMappingsEnabled=true\nEdgeRightBack=\""+token+"\"\n");
        check(config.enabled && !config.invalidMask && config.bindings[3]==*binding,"TOML parser preserves all 24");
    }
    check(!edgeParseTarget("Power.Unknown")&&!edgeParseTarget("Power.AntiGravityFieldII"),"no invented or rank-specific mapping");
    check(edgeSpecificPowerForm(EdgeNativeAction::UsePower)==0,"equipped-power mapping unchanged");
    check(edgeParseTarget("Native.UsePower").has_value(),"native equipped-power mapping remains");
    for(const auto token:{"Power.PersonalAtmosphere","Power.AntiGravityField","Power.VoidForm"})
        check(edgeParseTarget(token).has_value(),"existing saved mapping remains valid");
    std::cout<<"PASS: 24 unique power identities, metadata, categories, saved mapping roundtrips, and native isolation\n";
}
