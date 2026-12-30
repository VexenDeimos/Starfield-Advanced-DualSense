#include <StarfieldDualSense/ControllerManager.h>
#include <StarfieldDualSense/CompanionLed.h>
#include <StarfieldDualSense/BluetoothDualSenseReports.h>
#include <StarfieldDualSense/DualSenseReports.h>
#include <StarfieldDualSense/SpeakerInputActivity.h>
#include "../src/windows/TriggerSuppression.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <type_traits>

extern "C" std::uint32_t SAD_AcquireTriggerClientV1() noexcept;
extern "C" std::uint32_t SAD_SetTriggerSuppressionV1(
    std::uint32_t, std::uint32_t, std::uint32_t) noexcept;

namespace {
using namespace sds;
using namespace std::chrono_literals;
using namespace sds::trigger_api;
static_assert(std::is_same_v<decltype(&SAD_AcquireTriggerClientV1), Acquire>);
static_assert(std::is_same_v<decltype(&SAD_SetTriggerSuppressionV1), Set>);

void require(bool ok, const char* detail)
{
    if (!ok) throw std::runtime_error(detail);
}

template<class Predicate>
void eventually(Predicate pred, const char* detail)
{
    const auto end = std::chrono::steady_clock::now() + 1500ms;
    while (!pred()) {
        if (std::chrono::steady_clock::now() >= end) throw std::runtime_error(detail);
        std::this_thread::sleep_for(3ms);
    }
}

void policy()
{
    Registry r;
    require(!r.active(10) && !r.set(1,both,1,10), "no clients");
    auto a = r.acquire(), b = r.acquire();
    require(a && b && a != b, "unique tokens");
    require(!r.set(0,left,1,0) && !r.set(3,left,1,0), "unknown tokens");
    require(r.set(a,left,600,10) && r.set(b,right,500,30), "separate requests");
    require(!r.set(a,4,20,40) && !r.set(a,0,5,40) && !r.set(a,left,0,40) &&
        !r.set(a,left,maxLifetimeMs+1,40) && r.active(40)==both, "invalid updates preserve requests");
    require(r.active(529)==both && r.active(530)==left, "independent expiry");
    require(r.set(a,both,600,590) && r.active(610)==both && !r.active(1190), "renew and expire");
    require(r.set(b,both,600,1200) && r.set(a,left,500,1210) &&
        r.set(b,0,0,1300) && r.active(1300)==left, "clear only one client");
    require(r.set(a,right,1,1350) && r.active(1350)==right && !r.active(1351), "replace mask");
    for (unsigned i=2; i<maxClients; ++i) require(r.acquire()==i+1, "unique capacity");
    require(!r.acquire() && !r.acquire() && r.set(b,both,maxLifetimeMs,1400), "capacity and timeout");
    require(!r.active(3400), "max lifetime");
    Registry threaded;
    std::array<Token,maxClients> clients{};
    std::array<std::thread,maxClients> threads;
    for (unsigned i=0; i<threads.size(); ++i) {
        threads[i]=std::thread([&,i] {
            clients[i]=threaded.acquire();
            for (unsigned j=0; j<500; ++j)
                (void)threaded.set(clients[i],(i%2u)+1,500,50);
        });
    }
    for (auto& thread : threads) thread.join();
    std::sort(clients.begin(),clients.end());
    for(unsigned i=0;i<clients.size();++i) require(clients[i]==i+1, "concurrent tokens");
    require(threaded.active(100)==both && !threaded.active(550), "concurrent clients");
}

void reports()
{
    for (std::uint32_t mask=0; mask<=both; ++mask) {
        OutputState output{};
        output.lightbar={16,32,48};
        output.playerLeds=3;
        output.muteLed=MuteLed::On;
        output.leftTrigger.mode=TriggerEffectMode::PositionalResistance;
        output.leftTrigger.resistanceZones[3]=6;
        output.rightTrigger.mode=TriggerEffectMode::WeaponBreak;
        output.rightTrigger.startPosition=3;
        output.rightTrigger.endPosition=7;
        output.rightTrigger.force=5;
        suppress(output,mask);
        auto usb=buildUsbOutputReport(output);
        auto bt=buildBluetoothOutputReport(output,7);
        applyBluetoothCompatibleVibration(bt,35,54);
        const auto l=(mask & left) ? 0x05 : 0x21;
        const auto r=(mask & right) ? 0x05 : 0x25;
        require((usb[1]&12)==12 && usb[11]==r && usb[22]==l, "USB trigger encoding");
        require((bt[3]&12)==12 && bt[13]==r && bt[24]==l, "Bluetooth trigger encoding");
        require((bt[4]&3)==1 && bt[11]==1 && bt[12]==0, "Bluetooth Mute light remains on without mic command");
        require(bt[5]==54 && bt[6]==35, "Bluetooth rumble unchanged");
        applyUsbInternalSpeakerRouting(usb);
        require(usb[11]==r && usb[22]==l, "USB speaker on");
        require((usb[2]&3)==1 && usb[9]==1 && usb[10]==0, "USB Mute light remains on without mic command");
        applyUsbInternalSpeakerRoutingDisabled(usb);
        require(usb[11]==r && usb[22]==l, "USB speaker off");
        require((usb[2]&3)==1 && usb[9]==1 && usb[10]==0, "USB speaker setting leaves Mute light unchanged");
        require(output.lightbar==Color{16,32,48} && output.playerLeds==3, "preserve LEDs");
    }
}

struct Device {
    std::mutex mutex;
    OutputState out{};
    std::atomic_bool online{false}, failNext{false};
    std::atomic_uint connections{0}, failures{0}, accepted{0};
    OutputState read() { std::scoped_lock lock(mutex); return out; }
};

class Backend final : public IControllerBackend {
    std::shared_ptr<Device> pad;
    bool bt;
    bool split;
public:
    Backend(std::shared_ptr<Device> d, bool transport, bool separate) :
        pad(std::move(d)), bt(transport), split(separate) {}
    bool connect() override { ++pad->connections; pad->online=true; return true; }
    bool connected() const noexcept override { return pad->online; }
    void disconnect() noexcept override { pad->online=false; }
    DeviceIdentity identity() const override {
        return {.type=ControllerType::DualSenseEdge,.connection=bt?ConnectionType::Bluetooth:ConnectionType::Usb};
    }
    Capabilities capabilities() const noexcept override {
        return {.adaptiveTriggers=true,.lightbar=!split,.bluetoothTransport=bt};
    }
    std::optional<TouchState> pollTouch() override { return std::nullopt; }
    bool setLightbar(Color) override { return true; }
    bool setTriggers(const TriggerEffect& l, const TriggerEffect& r) override {
        auto frame=pad->read(); frame.leftTrigger=l; frame.rightTrigger=r;
        return setOutputState(frame);
    }
    bool setOutputState(const OutputState& frame) override {
        if (pad->failNext.exchange(false)) { ++pad->failures; return false; }
        std::scoped_lock lock(pad->mutex); pad->out=frame; ++pad->accepted; return true;
    }
    void resetOutputs() noexcept override { std::scoped_lock lock(pad->mutex); pad->out={}; }
};

void workerTest(bool bt, bool split)
{
    auto& input=speakerInputActivity();
    input.setFeedbackAutomatic(true,true);
    input.dualSense(true,true);
    auto pad=std::make_shared<Device>();
    Config config{};
    ControllerManager worker(config, [=] { return std::make_unique<Backend>(pad,bt,split); }, {},20ms,5ms);
    worker.start();
    eventually([&]{return worker.connected();}, "attach");
    GameEvent close{.type=GameEventType::MenuClosed};
    constexpr std::string_view menu="MainMenu";
    std::copy(menu.begin(),menu.end(),close.text.begin());
    require(worker.enqueue(close) && worker.enqueue({.type=GameEventType::WeaponEquipped,.formId=7}), "queue equip");
    auto matches=[&](std::uint32_t off){
        auto s=pad->read();
        return ((s.leftTrigger.mode==TriggerEffectMode::Off)==bool(off & left)) &&
            ((s.rightTrigger.mode==TriggerEffectMode::Off)==bool(off & right));
    };
    eventually([&]{return matches(0);},"standalone resistance");
    auto initial=pad->read();
    auto a=SAD_AcquireTriggerClientV1(), b=SAD_AcquireTriggerClientV1();
    auto send=[](Token id,std::uint32_t mask, std::uint32_t lifetime){
        require(SAD_SetTriggerSuppressionV1(id,mask,lifetime)==1,"API refused valid request");
    };
    pad->failNext=true;
    send(a,both,2000);
    eventually([&]{return matches(both) && pad->failures==1;},"retry first failed output");
    require(pad->read().lightbar==initial.lightbar,"preserve lightbar");
    if (!split) {
        companionMuteLed(2);
        eventually([&]{return pad->read().muteLed==MuteLed::On && matches(both);},
                   "indicator on during suppression");
    }
    send(b,left,2000);
    send(a,0,0);
    eventually([&]{return matches(left);},"other client retains L2");
    if (!split) {
        require(pad->read().muteLed==MuteLed::On,"mask change preserves light");
        companionMuteLed(1);
        eventually([&]{return pad->read().muteLed==MuteLed::Off && matches(left);},
                   "indicator off with one trigger suppressed");
        companionMuteLed(0);
        eventually([&]{return pad->read().muteLed==MuteLed::Unmanaged && matches(left);},
                   "releasing light leaves trigger request intact");
    }
    send(b,0,0);
    eventually([&]{return matches(0);},"normal release");
    send(a,right,250);
    eventually([&]{return matches(right);},"R2-only request");
    eventually([&]{return matches(0);},"abandoned request expires");
    send(a,both,2000);
    eventually([&]{return matches(both);},"re-enter");
    const auto sent=pad->accepted.load();
    pad->online=false;
    eventually([&]{return pad->connections>1 && pad->accepted>sent && matches(both);},"reconnect during request");
    send(a,0,0);
    eventually([&]{return matches(0);},"restore after reconnect");
    send(a,both,2000);
    eventually([&]{return matches(both);},"request before keyboard handoff");
    input.pc(true,true,true);
    send(a,0,0);
    std::this_thread::sleep_for(50ms);
    require(matches(both),"PC policy wins");
    input.dualSense(true,true);
    eventually([&]{return matches(0);},"profile returns on controller handoff");
    send(a,both,2000);
    eventually([&]{return matches(both);},"request before master switch");
    config.adaptiveTriggers=false;
    worker.applyLiveSettings(controllerLiveSettings(config));
    std::this_thread::sleep_for(30ms);
    send(a,0,0);
    std::this_thread::sleep_for(50ms);
    require(matches(both),"master switch wins");
    worker.stop();
}
}
int main()
{
    try {
        policy();
        reports();
        workerTest(false,false);
        workerTest(true,false);
        workerTest(false,true);
        std::cout << "PASS: trigger API V1, concurrency, expiry, overlap, USB/BT reports, Mute indicator, worker, retries, reconnect and settings\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
