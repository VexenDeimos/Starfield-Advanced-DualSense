#include <StarfieldDualSense/L2TriggerEffects.h>
#include <StarfieldDualSense/NativeUsbBackend.h>
#include <StarfieldDualSense/NativeBluetoothBackend.h>
#include <array>
#include <chrono>
#include <string>
#include <iostream>
#include <memory>
#include <string_view>
#include <thread>
using namespace sds;
using P = L2TriggerProfile;
int main(int argc, char** argv) {
    if (argc != 2 || (std::string_view(argv[1])!="usb" && std::string_view(argv[1])!="bt")) {
        std::cerr << "Usage: sds-v090-l2-hardware-test usb|bt\n"; return 1;
    }
    const bool usb=std::string_view(argv[1])=="usb";
    auto log=[](std::string_view line){std::cout<<line<<'\n';};
    std::unique_ptr<IControllerBackend> backend;
    if(usb) backend=std::make_unique<NativeUsbBackend>(log);
    else backend=std::make_unique<NativeBluetoothBackend>(log);
    if(!backend->connect()){std::cerr<<"FAIL: controller connection\n";return 2;}
    struct Cleanup { IControllerBackend& b; ~Cleanup(){(void)b.setTriggers({},{}); b.resetOutputs(); b.disconnect();} } cleanup{*backend};
    const auto id=backend->identity();
    if(id.connection!=(usb?ConnectionType::Usb:ConnectionType::Bluetooth) || !backend->capabilities().adaptiveTriggers){std::cerr<<"FAIL: unexpected controller transport or capabilities\n";return 3;}
    std::cout<<"Controller PID="<<std::hex<<id.productId<<std::dec<<". R2 remains neutral.\n";
    if(!backend->setTriggers({},{})){std::cerr<<"FAIL: initial neutral write\n";return 4;}
    // Phase 2 R4: diagnostic only. Keep the proven start zone fixed.
    const auto wall=[](std::uint8_t force, std::uint8_t end) {
        TriggerEffect e{};
        e.mode=TriggerEffectMode::WeaponBreak;
        e.startPosition=2;
        e.endPosition=end;
        e.force=force;
        return e;
    };
    struct Trial {const char* name; TriggerEffect effect;};
    const Trial trials[]={
        {"A - Weapon break (force 4, zones 2 to 3) - reference",wall(4,3)},
        {"B - Weapon break (force 1, zones 2 to 3)",wall(1,3)},
        {"C - Weapon break (force 8, zones 2 to 3)",wall(8,3)},
        {"D - Weapon break (force 4, zones 2 to 4)",wall(4,4)},
        {"E - Weapon break (force 4, zones 2 to 5)",wall(4,5)},
        {"F - Weapon break (force 4, zones 2 to 8)",wall(4,8)},
        {"G - Weapon break (force 8, zones 2 to 5)",wall(8,5)}
    };
    for(const auto& t:trials){
        bool repeat=true;
        while(repeat){
            repeat=false;
            std::cout<<"\n"<<t.name<<": release L2, ENTER = 12 seconds, s = skip, q = quit: "<<std::flush;
            std::string line;
            if(!std::getline(std::cin,line)||line=="q"||line=="Q")return 0;
            if(line=="s"||line=="S")break;
            if(!backend->setTriggers(t.effect,{})){std::cerr<<"FAIL: effect write\n";return 5;}
            std::cout<<"ACTIVE: slowly pull and fully release L2 several times now.\n"<<std::flush;
            std::this_thread::sleep_for(std::chrono::seconds(12));
            if(!backend->setTriggers({},{})){std::cerr<<"FAIL: neutral write\n";return 6;}
            std::cout<<"L2 neutral. ENTER = next, r = repeat, q = quit: "<<std::flush;
            if(!std::getline(std::cin,line)||line=="q"||line=="Q")return 0;
            repeat=(line=="r"||line=="R");
        }
    }
    std::cout<<"PASS: HID writes completed; physical feel requires user confirmation.\n";
}
