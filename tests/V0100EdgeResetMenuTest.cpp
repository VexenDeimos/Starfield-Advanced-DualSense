// Exercise the production menu callback with a small, deterministic SFSE Menu Framework mock.
// No game code or actual SFSE API is linked into this test.
#ifndef _WIN32
#define __stdcall
#endif
#include "../src/starfield/SettingsMenu.cpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <chrono>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
namespace {
std::string click;
std::string comboLabel, comboChoice;
using Labels=std::vector<std::string>;
std::map<std::string,Labels> comboItems;
std::map<std::string,std::string> comboCurrent;
std::map<std::string,float> sliderCurrent;
std::string editSlider;
float sliderValue{};
bool sliderReleased{};
float sds::Config::* editedVolume{};
float appliedVolume{};
std::vector<std::string> visible, logs, tabs, red;
Labels controlOrder;
int colorDepth=0, tabDepth=0, barDepth=0;
bool colorAvailable=true;
std::string activeTab="Edge";
unsigned applied=0;
sds::EdgeMappingConfig last;
unsigned speakerApplies=0;
bool appliedMaster=false, appliedComms=false;
sds::SpeakerOutputMode appliedVoiceMode{};
sds::VoiceOutputChoice appliedRadio{};
void captureSpeaker(const sds::Config& c) noexcept {
    ++speakerApplies;
    appliedMaster=c.controllerSpeaker;
    appliedComms=c.speakerComms;
    appliedVoiceMode=c.speakerOutputMode;
    appliedRadio=sds::resolvedRadioOutput(c);
    if(editedVolume) appliedVolume=c.*editedVolume;
}
void check(bool ok,const char* why){if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
void logCapture(std::string_view s) noexcept {logs.emplace_back(s);}
void applyCapture(const sds::Config& c) noexcept {++applied;last=c.edgeMappings;}
bool shown(std::string_view text) {return std::find(visible.begin(),visible.end(),text)!=visible.end();}
bool colored(std::string_view text) {return std::any_of(red.begin(),red.end(),[&](const auto& line){return line.find(text)!=line.npos;});}
void frame(const char* button="") {
    const bool wasConfirm=sds::g_edgeResetChoice!=sds::EdgeResetChoice::None;
    click=button;controlOrder.clear();visible.clear();tabs.clear();red.clear();comboItems.clear();comboCurrent.clear();
    sliderCurrent.clear();
    sds::renderSettingsMenu();
    check(click.empty(),"requested button visible and consumed");
    check(colorDepth==0&&tabDepth==0&&barDepth==0,"balanced text color and tab stacks");
    const bool confirm=wasConfirm||sds::g_edgeResetChoice!=sds::EdgeResetChoice::None;
    for(const auto* label:{"Save to TOML","Reload from TOML","Reset to Defaults"})
        check(shown(label)!=confirm,"global footer only visible outside confirmation");
    if(wasConfirm) check(tabs.empty(),"confirmation does not expose settings tabs");
    else check(tabs==std::vector<std::string>({"General","Haptics","Weapons","Music","Triggers","Speaker","Features","Gyro","Edge","Diagnostics","About"}),"compact labels and Edge before Diagnostics and About");
}
void choose(const char* label,const char* item) {
    comboLabel=label;comboChoice=item;frame();check(comboLabel.empty(),item);
}
void checkAlphabeticalTargets(std::size_t count) {
    const auto& items=comboItems.at("Target 1");
    check(items.size()==count+1 && items.front()=="Select target..." &&
        std::is_sorted(items.begin()+1,items.end()) &&
        std::adjacent_find(items.begin()+1,items.end())==items.end(),"sorted, unique action choices");
}
void captureText(const char* s){visible.emplace_back(s);if(colorDepth)red.emplace_back(s);}
void pushColor(ImGuiMCP::ImGuiCol c,const ImGuiMCP::ImVec4 color){check(c==ImGuiMCP::ImGuiCol_Text&&color.x==1.0F&&color.y<0.5F&&color.z<0.5F&&color.w==1.0F,"red text color");++colorDepth;}
void popColor(int n){check(n==1&&colorDepth==1,"matching style pop");--colorDepth;}
bool seen(std::string_view s) {return std::any_of(logs.begin(),logs.end(),[&](const auto& line){return line.find(s)!=line.npos;});}
}
namespace ImGuiMCP {
void TextUnformatted(const char* s,const char*){captureText(s);}
void TextWrapped(const char* fmt,...){char buf[4096];va_list args;va_start(args,fmt);std::vsnprintf(buf,sizeof(buf),fmt,args);va_end(args);captureText(buf);}
bool Checkbox(const char* label, bool* value){
    controlOrder.emplace_back(label);
    visible.emplace_back(label);
    if (click != label) return false;
    *value = !*value;
    click.clear();
    return true;
}
bool SliderFloat(const char* label,float* value,float lower,float upper,const char*,int){
    controlOrder.emplace_back(label);
    sliderCurrent[label]=*value;
    if(editSlider!=label)return false;
    check(lower==0.0F && upper==1.0F,"speaker slider has unit range");
    *value=sliderValue;
    editSlider.clear();
    sliderReleased=true;
    return true;
}
bool IsItemDeactivatedAfterEdit(){
    const bool result=sliderReleased;
    sliderReleased=false;
    return result;
}
bool Combo(const char* label,int* selected,const char* const choices[],int count,int){
    controlOrder.emplace_back(label);
    check(*selected>=0 && *selected<count,"current selection in range");
    comboItems[label].assign(choices,choices+count);
    comboCurrent[label]=choices[*selected];
    for(int i=0;i<count;++i) {
        if(comboLabel==label && comboChoice==choices[i]) {
            *selected=i;comboLabel.clear();comboChoice.clear();return true;
        }
    }
    return false;
}
void Separator(){}
bool Button(const char* s){visible.emplace_back(s);if(click==s){click.clear();return true;}return false;}
void SameLine(float,float){}
bool BeginTabBar(const char*,int){++barDepth;return true;}
bool BeginTabItem(const char* label,bool*,int){tabs.emplace_back(label);if(activeTab!=label)return false;++tabDepth;return true;}
void EndTabBar(){--barDepth;}
void EndTabItem(){--tabDepth;}
}
namespace SFSEMenuFramework {
bool IsInstalled(){return true;}
unsigned GetMenuFrameworkAPIVersion(){return 1;}
void SetSection(const char*){}
void AddSectionItem(const char*,void(*)()){}
}
MockMenuFunction ResolveMockMenuFunction(const char* name){
    if(!colorAvailable)return nullptr;
    if(std::strcmp(name,"igPushStyleColor_Vec4")==0)return reinterpret_cast<MockMenuFunction>(&pushColor);
    if(std::strcmp(name,"igPopStyleColor")==0)return reinterpret_cast<MockMenuFunction>(&popColor);
    return nullptr;
}
int main(int argc,char** argv){
    colorAvailable=!(argc>1&&std::string_view(argv[1])=="--no-color");
    using namespace sds;
    const auto dir=std::filesystem::temp_directory_path()/("sad-edge-reset-menu-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    const auto path=dir/"settings.toml";
    {std::ofstream out(path);out<<"TriggerStrength = 0.42 # keep\nEdgeMappingsEnabled = true\nEdgeLeftFn = \"Native.Missions\"\nEdgeRightFn = \"Native.TogglePOV\"\nEdgeLeftBack = \"Native.Aim\"\nEdgeRightBack = \"Native.Fire\"\n";}
    auto read=[&]{std::ifstream in(path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(in)),{});};
    g_settings=std::make_unique<SettingsService>(path);check(g_settings->load(),"initial config load");
    g_log=logCapture;g_applyEdge=applyCapture;
    const auto original=g_settings->current().edgeMappings;const auto originalText=read();
    frame();
    g_edgeDraft->buttons[0].categories[0]=static_cast<int>(EdgeTargetKind::Keyboard)+1;
    g_edgeDraft->buttons[0].targets[0].reset();
    frame("Apply and Save All");
    check(shown("ERROR: Left Fn: Select a target for every non-None category.")&&shown("ERROR: Invalid or incomplete Edge assignment. Nothing saved or applied."),"validation errors are explicitly labelled");
    check(colored("ERROR: Left Fn:")==colorAvailable&&colored("WARNING: Unsaved changes")==colorAvailable,"red validation and warning or plain text fallback");
    check(applied==0&&read()==originalText,"invalid draft never saved");
    frame("Discard All Edits");check(shown("Unsaved Edge edits discarded.")&&!colored("Unsaved Edge edits discarded."),"ordinary success/info does not inherit red");
    frame();g_edgeDraft->buttons[0]=EdgeButtonDraft::fromBinding(*edgeParseBinding("\"Keyboard.A\""));
    frame("Restore SAD Defaults");check(applied==0&&read()==originalText,"first click never commits");
    frame("Cancel Edge Reset");check(applied==0&&g_edgeDraft->dirty(0)&&g_settings->current().edgeMappings==original&&read()==originalText,"cancel preserves draft and saved file");
    frame("Restore SAD Defaults");frame();check(shown("Confirm Restore SAD Defaults"),"specific confirmation visible");
    check(shown("WARNING: This replaces all four saved Edge mappings and any unsaved Edge edits. Other SAD settings are preserved.")&&colored("WARNING: This replaces")==colorAvailable,"confirmation warning red or readable fallback");
    std::filesystem::create_directory(path.string()+".edge-tmp");
    frame("Confirm Restore SAD Defaults");check(applied==0&&read()==originalText&&g_edgeDraft->dirty(0)&&g_edgeResetChoice==EdgeResetChoice::Defaults&&seen("result=SAVE_FAILED"),"failed save preserves draft and permits retry");
    check(shown("ERROR: Edge mapping not saved or applied. Check the TOML and file permissions.")&&colored("ERROR: Edge mapping not saved")==colorAvailable,"save error shown in isolated confirmation");
    std::filesystem::remove(path.string()+".edge-tmp");
    frame("Confirm Restore SAD Defaults");check(applied==1&&last==edgeSadDefaults()&&parseEdgeMappingConfig(read())==last,"default confirmation writes and submits exact approved profile");
    check(!g_edgeDraft&&g_edgeResetChoice==EdgeResetChoice::None&&read().find("TriggerStrength = 0.42 # keep")!=std::string::npos,"successful reset clears drafts only");
    frame();check(!g_edgeDraft->dirty(),"default summary refreshed");
    frame("Clear All Assignments");check(applied==1,"clear requires explicit confirmation");
    frame();check(shown("Confirm Clear All Assignments")&&shown("Cancel Edge Reset"),"clear screen only has reset controls");
    frame("Confirm Clear All Assignments");check(applied==2&&last==EdgeMappingConfig{}&&parseEdgeMappingConfig(read())==last,"clear confirmation writes disabled unassigned profile");
    frame("Restore SAD Defaults");frame("Confirm Restore SAD Defaults");check(applied==3&&last==edgeSadDefaults(),"restore again");
    check(seen("operation=restore-defaults result=AWAITING_CONFIRMATION")&&seen("operation=clear-all result=AWAITING_CONFIRMATION")&&seen("result=CANCELLED")&&seen("EdgeRightBack=Controller.Square result=SAVED"),"operation and profile logged");
    frame();
    choose("Edit button","Right Back");
    check(comboItems.at("Target 1 category")==Labels{"None","Controller","Gyro","Keyboard","Mouse","Native Starfield","Powers"},"Edge category order");
    check(comboItems.at("Target 1")==Labels{"Select target...","Controller.Circle","Controller.Cross","Controller.Square",
        "Controller.Triangle","Controller.DpadUp","Controller.DpadDown","Controller.DpadLeft","Controller.DpadRight",
        "Controller.L1","Controller.R1","Controller.L3","Controller.R3","Controller.Options"} &&
        comboCurrent.at("Target 1")=="Controller.Square","controller groups and saved selection");
    choose("Target 1 category","Mouse");
    check(comboItems.at("Target 1")==Labels{"Select target...","Mouse.MouseLeft","Mouse.MouseRight","Mouse.MouseMiddle","Mouse.MouseX1","Mouse.MouseX2"},"mouse order");
    choose("Target 1 category","Native Starfield");checkAlphabeticalTargets(11);
    choose("Target 1","Native.UsePower");
    check(comboItems.at("Target 2 category")==Labels{"None","Controller","Keyboard","Mouse"},"semantic choices filtered");
    frame("Apply and Save All");
    check(applied==4 && edgeBindingText(last.bindings[3])=="Native.UsePower" && parseEdgeMappingConfig(read())==last,"power draft saves and applies");
    frame();comboLabel="Target 1 category";comboChoice="Powers";frame();check(comboLabel.empty(),"select Powers category");
    comboLabel="Target 1";comboChoice="Power.VoidForm";frame();check(comboLabel.empty(),"specific Power choice");
    frame("Apply and Save All");check(applied==5 && edgeBindingText(last.bindings[3])=="Power.VoidForm" && parseEdgeMappingConfig(read())==last,"specific power draft save");
    frame();checkAlphabeticalTargets(24);
    check(comboCurrent.at("Target 1")=="Power.VoidForm","saved power selection");
    comboLabel="Target 1";comboChoice="Power.GravityWell";frame();check(comboLabel.empty(),"new power choice selectable");
    frame("Apply and Save All");check(applied==6 && edgeBindingText(last.bindings[3])=="Power.GravityWell" && parseEdgeMappingConfig(read())==last,"new power saves and applies");
    frame();comboLabel="Target 1 category";comboChoice="Gyro";frame();check(comboLabel.empty(),"Gyro category selectable");
    check(comboItems.at("Target 1")==Labels{"Select target...","Gyro Hold","Gyro Toggle"},"gyro order");
    comboLabel="Target 1";comboChoice="Gyro Toggle";frame();check(comboLabel.empty(),"Gyro Toggle selectable");
    frame("Apply and Save All");check(applied==7 && edgeBindingText(last.bindings[3])=="Gyro.Toggle","Gyro Toggle saved");
    frame();comboLabel="Target 1";comboChoice="Gyro Hold";frame();check(comboLabel.empty(),"Gyro Hold selectable");
    frame("Apply and Save All");check(applied==8 && edgeBindingText(last.bindings[3])=="Gyro.Hold","Gyro Hold saved");
    choose("Edit button","Left Back");choose("Target 1 category","Keyboard");
    Labels keys{"Select target..."};
    for(char c:std::string_view("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")) keys.push_back(std::string("Keyboard.")+c);
    for(int i=1;i<=12;++i) keys.push_back("Keyboard.F"+std::to_string(i));
    for(const auto* key:{"Backspace","Enter","Escape","Space","Tab","LeftCtrl","RightCtrl","LeftShift","RightShift",
        "Up","Down","Left","Right","Home","End","PageUp","PageDown","Insert","Delete",
        "Backslash","Comma","Equals","Grave","LeftBracket","RightBracket","Minus","Period","Quote","Semicolon","Slash"})
        keys.push_back(std::string("Keyboard.")+key);
    check(comboItems.at("Target 1")==keys,"keyboard groups including F1-F12 in numeric order");
    choose("Target 1","Keyboard.Space");
    choose("Target 2 category","Keyboard");
    std::erase(keys,"Keyboard.Space");
    check(comboItems.at("Target 2")==keys,"duplicate key removed without changing order");
    choose("Target 2","Keyboard.F7");frame();
    check(comboCurrent.at("Target 1")=="Keyboard.Space" && comboCurrent.at("Target 2")=="Keyboard.F7","selection follows identity after filter");
    frame("Apply and Save All");
    check(applied==9 && last.bindings[2].count==2 && last.bindings[2].targets[0]==EdgeTarget{EdgeTargetKind::Keyboard,0x20} &&
        last.bindings[2].targets[1]==EdgeTarget{EdgeTargetKind::Keyboard,0x76} && parseEdgeMappingConfig(read())==last,"Space and F7 retain key codes");
    frame("Reload from TOML");frame();
    check(applied==10 && !g_edgeDraft->dirty() && comboCurrent.at("Target 1")=="Keyboard.Space" &&
        comboCurrent.at("Target 2")=="Keyboard.F7","saved keys reselected after reload");
    activeTab="Features";frame();
    check(comboItems.at("Swipe Up")==Labels{"Disabled","Data Menu","Inventory","Map","Missions","Photo Mode","Powers","Skills","Toggle POV"},
        "touchpad actions alphabetized with Disabled first");
    choose("Swipe Up","Photo Mode");frame();
    check(comboCurrent.at("Swipe Up")=="Photo Mode" && loadConfig(read()).swipeUpAction==TouchpadShortcut::PhotoMode,"touchpad ID survives reordering");
    activeTab="Speaker";frame();
    check(controlOrder==Labels{"Controller Speaker","Auto Mute on KB/M","Speaker Volume",
        "Slate Output","Slate Volume","Radio / Comms Output","Radio / Comms Volume",
        "Voice Language","Ship Effects","Ship Effects Volume",
        "Scanner Speaker Sounds","Scanner Volume","Menu Speaker Sounds","Menu Volume",
        "Weapon Speaker Audio","Weapon Speaker Volume","Custom Weapon Speaker Audio","Custom Weapon Volume",
        "Digipick Speaker Audio","Digipick Volume","Crafting Speaker Audio","Crafting Volume",
        "Land Vehicle Speaker Audio","Land Vehicle Volume","Boostpack Speaker Audio","Boostpack Speaker Volume"},
        "master and each category slider follow their own controls with Ship Effects below Voice Language");
    check(comboItems.contains("Slate Output") &&
        comboItems.at("Slate Output")==Labels{"Normal Speakers","Controller Only","Both"} &&
        comboItems.at("Radio / Comms Output")==comboItems.at("Slate Output") &&
        !comboItems.contains("Voice Output") && !shown("Radio / Comms Voice"),
        "separate slate and radio dropdowns replace shared voice control");
    check(std::count_if(visible.begin(),visible.end(),[](const auto& text){
        return text.find("At zero, Controller Only is silent.")!=std::string::npos;
    })==2,"one zero-volume warning per voice group");
    g_apply=captureSpeaker;
    const auto verifyVoice=[&](const char* label, bool master, bool comms, SpeakerOutputMode mode) {
        const auto before=speakerApplies;
        choose("Slate Output",label);
        check(speakerApplies==before+1 && appliedMaster==master && appliedComms==comms &&
            appliedVoiceMode==mode,"live callback sees one complete voice selection");
        const auto saved=loadConfig(read());
        check(saved.controllerSpeaker==master && saved.speakerComms==comms && saved.speakerOutputMode==mode &&
            saved.speakerMenuSounds && saved.speakerScannerUI && saved.edgeMappings==last,
            "voice preference saved without changing the master, categories or Edge assignments");
        frame("Reload from TOML");frame();
        check(comboCurrent.at("Slate Output")==label,"saved voice selection after reload");
    };
    verifyVoice("Controller Only",true,true,SpeakerOutputMode::ControllerOnly);
    verifyVoice("Normal Speakers",true,false,SpeakerOutputMode::ControllerOnly);
    verifyVoice("Both",true,true,SpeakerOutputMode::Both);
    frame("Controller Speaker");frame();
    check(!appliedMaster && comboCurrent.at("Slate Output")=="Both","master off preserves voice preference");
    verifyVoice("Normal Speakers",false,false,SpeakerOutputMode::Both);
    verifyVoice("Controller Only",false,true,SpeakerOutputMode::ControllerOnly);
    frame("Controller Speaker");frame();
    check(appliedMaster && appliedComms && appliedVoiceMode==SpeakerOutputMode::ControllerOnly &&
        comboCurrent.at("Slate Output")=="Controller Only","master on restores selected voice preference");
    const auto verifyRadio=[&](const char* label, VoiceOutputChoice choice) {
        const auto before=speakerApplies;
        choose("Radio / Comms Output",label);
        check(speakerApplies==before+1 && appliedRadio==choice &&
            appliedVoiceMode==SpeakerOutputMode::ControllerOnly && appliedComms && appliedMaster,
            "radio selection applies independently of slate and master");
        frame("Reload from TOML");frame();
        check(comboCurrent.at("Radio / Comms Output")==label && comboCurrent.at("Slate Output")=="Controller Only",
            "independent radio preference survives reload");
    };
    verifyRadio("Normal Speakers", VoiceOutputChoice::NormalSpeakers);
    verifyRadio("Controller Only", VoiceOutputChoice::ControllerOnly);
    verifyRadio("Both", VoiceOutputChoice::Both);
    frame("Ship Effects");frame();
    check(!loadConfig(read()).speakerShipSystems && comboCurrent.at("Radio / Comms Output")=="Both" &&
        comboCurrent.at("Slate Output")=="Controller Only","ship effects toggle is independent of both voice outputs");
    frame("Ship Effects");frame();
    struct Volume { const char* label; float Config::* field; };
    const Volume volumes[]{
        {"Speaker Volume",&Config::speakerVolume},
        {"Slate Volume",&Config::speakerSlateVolume},
        {"Radio / Comms Volume",&Config::speakerRadioVolume},
        {"Ship Effects Volume",&Config::speakerShipSystemsVolume},
        {"Scanner Volume",&Config::speakerScannerUIVolume},
        {"Menu Volume",&Config::speakerMenuSoundsVolume},
        {"Weapon Speaker Volume",&Config::speakerWeaponsVolume},
        {"Custom Weapon Volume",&Config::speakerCustomWeaponsVolume},
        {"Digipick Volume",&Config::speakerDigipickVolume},
        {"Crafting Volume",&Config::speakerCraftingVolume},
        {"Land Vehicle Volume",&Config::speakerLandVehicleVolume},
        {"Boostpack Speaker Volume",&Config::speakerBoostpackVolume}
    };
    auto expectedVolumes=sliderCurrent;
    unsigned step=0;
    for(const auto& volume:volumes) {
        const auto before=speakerApplies;
        editSlider=volume.label;
        editedVolume=volume.field;
        sliderValue=static_cast<float>(++step)/20.0F;
        expectedVolumes[volume.label]=sliderValue;
        frame();
        check(editSlider.empty() && speakerApplies==before+1 && appliedVolume==sliderValue,
            "each slider applies only its own value through the live callback");
        check(loadConfig(read()).*editedVolume==sliderValue,"slider release writes the selected value");
        frame("Reload from TOML");frame();
        check(sliderCurrent==expectedVolumes,"volume edit survives reload and leaves other sliders alone");
    }
    editedVolume=nullptr;
    check(appliedMaster && appliedComms && appliedVoiceMode==SpeakerOutputMode::ControllerOnly &&
        appliedRadio==VoiceOutputChoice::Both,"volume edits retain voice routing");
    g_apply=nullptr;
    check(comboItems.at("Voice Language")==Labels{"Auto (Game Language)","English","French","German","Japanese","Spanish"},
        "language names sorted with Auto first");
    choose("Voice Language","Japanese");frame();
    check(comboCurrent.at("Voice Language")=="Japanese" && loadConfig(read()).speakerVoiceLanguage==SpeakerVoiceLanguage::Japanese,"Japanese retains its ID");
    choose("Voice Language","Auto (Game Language)");
    check(loadConfig(read()).speakerVoiceLanguage==SpeakerVoiceLanguage::Auto,"Auto persists as a language token");
    activeTab="Haptics";frame();
    check(comboItems.at("Ship Engine Haptics")==Labels{"Accelerating Only","Boost Only","Continuous","Off"},"ship mode order");
    choose("Ship Engine Haptics","Boost Only");frame();
    check(comboCurrent.at("Ship Engine Haptics")=="Boost Only" && loadConfig(read()).shipEngineHapticsMode==ShipEngineHapticsMode::BoostOnly,"boost mode retains its ID");
    activeTab="Gyro";frame();
    check(comboItems.at("Activation Mode")==Labels{"Always On","Weapon Drawn","While Aiming (L2)"} &&
        comboCurrent.at("Activation Mode")=="While Aiming (L2)","gyro activation sorted with unchanged default");
    comboLabel="Activation Mode";comboChoice="Always On";frame();
    check(comboLabel.empty()&&g_settings->current().gyro.activation==GyroActivationMode::Always,"Gyro activation UI edits live setting");
    comboLabel="Activation Mode";comboChoice="Weapon Drawn";frame();
    check(comboLabel.empty()&&g_settings->current().gyro.activation==GyroActivationMode::WeaponDrawn,"Weapon Drawn activation retains its ID");
    check(loadConfig(read()).gyro.activation==GyroActivationMode::WeaponDrawn,"Weapon Drawn saved in TOML");
    comboLabel="Aiming Space";comboChoice="Gravity-relative";frame();
    check(comboLabel.empty()&&g_settings->current().gyro.aimingSpace==GyroAimingSpace::Gravity,"Gyro aiming space UI edits live setting");
    check(loadConfig(read()).gyro==g_settings->current().gyro,"Gyro UI edits persisted");
    const auto beforeRecenter=read();
    frame("Recenter Land Tilt");
    check(read()==beforeRecenter,"recentering has no TOML side effects");
    frame("Enable Gyro");
    frame("Ship Gyro");
    frame("Land Vehicle Gyro");
    const auto edited = loadConfig(read()).gyro;
    check(edited.enabled && !edited.shipGyro && !edited.landVehicleGyro,
        "opposite gyro preferences are saved before reset");
    static std::optional<GyroSettings> liveGyro;
    g_apply = [](const Config& c) noexcept { liveGyro = c.gyro; };
    frame("Reset Gyro to SAD Defaults");
    g_apply = nullptr;
    const auto reset = g_settings->current().gyro;
    check(!reset.enabled && reset.shipGyro && reset.landVehicleGyro &&
        reset == GyroSettings{} && liveGyro == reset, "reset immediately applies all gyro defaults");
    const auto savedGyro = read();
    check(loadConfig(savedGyro).gyro == reset && savedGyro.find("GyroEnabled = false") != std::string::npos &&
        savedGyro.find("GyroShipEnabled = true") != std::string::npos &&
        savedGyro.find("GyroLandVehicleEnabled = true") != std::string::npos,
        "reset writes all three gyro switches");
    frame("Reload from TOML");
    check(g_settings->current().gyro == reset && parseEdgeMappingConfig(read()) == last &&
        g_settings->current().shipEngineHapticsMode == ShipEngineHapticsMode::BoostOnly,
        "gyro-only reset persists and preserves Edge mappings and ship haptics");
    activeTab="Diagnostics";frame();
    check(shown("Debug Logging") && shown("Keep Log History"),"Diagnostics has both logging controls");
    const bool debug = g_settings->current().debugLogging;
    frame("Keep Log History");
    check(g_settings->restartRequired() && loadConfig(read()).keepLogHistory &&
        loadConfig(read()).debugLogging == debug,"history auto-saves without changing log detail");
    frame("Keep Log History");
    check(!g_settings->restartRequired() && !loadConfig(read()).keepLogHistory,"history can return to overwrite");
    activeTab="About";frame();
    check(shown("Starfield Advanced DualSense (SAD) v1.0.2"),"About shows the release version");
    activeTab="Edge";
    auto missing=last;
    missing.bindings[3]=*edgeParseBinding("\"Mod.Sample.ToggleFocus\"");
    check(g_settings->saveEdgeMappings(missing),"missing provider ID survives a save before plugin load");
    choose("Edit button","Right Back");frame();
    check(comboCurrent.at("Target 1 category")=="Unavailable mod" &&
          comboCurrent.at("Target 1")=="Mod.Sample.ToggleFocus (unavailable)" &&
          !g_edgeDraft->dirty(),"missing provider does not erase assignment");
    auto& mods=edgeCompanionActions();
    check(mods.registerAction("Sample.ToggleFocus","Sample","Toggle Focus"),"companion registers late");
    frame();
    check(comboCurrent.at("Target 1 category")=="Sample" &&
          comboCurrent.at("Target 1")=="Toggle Focus" && !g_edgeDraft->dirty(),"saved selection resolves when provider arrives");
    check(mods.registerAction("Sample.Adjust","Sample","Adjust") &&
          mods.registerAction("Example.Focus","Example","Focus"),"another action and provider");
    frame();
    check(comboItems.at("Target 1 category")==Labels{"None","Controller","Example","Gyro","Keyboard","Mouse","Native Starfield","Powers","Sample"} &&
          comboItems.at("Target 1")==Labels{"Select target...","Adjust","Toggle Focus"} &&
          comboCurrent.at("Target 1")=="Toggle Focus","distinct sorted providers, action groups and stable ID");
    const auto beforeDuplicate=read();const auto beforeCount=applied;
    choose("Edit button","Left Fn");choose("Target 1 category","Sample");choose("Target 1","Toggle Focus");
    frame("Apply and Save All");
    check(shown("ERROR: Assign each mod action to only one Edge button. Check [Left Fn] [Right Back]") &&
        colored("Assign each mod action")==colorAvailable && applied==beforeCount && read()==beforeDuplicate,
        "duplicate action blocks both commit and apply, with the two affected buttons shown");
    choose("Edit button","Right Back");frame("Unassign Selected Button");frame("Apply and Save All");
    check(applied==beforeCount+1 && edgeBindingText(last.bindings[0])=="Mod.Sample.ToggleFocus" &&
        !last.bindings[3].count && parseEdgeMappingConfig(read())==last,"reassignment saves and applies without a duplicate");
    frame("Reload from TOML");choose("Edit button","Left Fn");frame();
    check(comboCurrent.at("Target 1")=="Toggle Focus" && !g_edgeDraft->dirty(),"companion survives reload");
    std::cout<<"PASS: companion Edge menu registration, missing provider, late load, duplicate prevention and apply/reload\n";
    std::filesystem::remove_all(dir);std::cout<<"PASS: full settings callback, tab order, warning/error colors or fallback, isolated confirmation, cancel, failed-save retry, default/clear/default and exact TOML/callback values\n";
}
