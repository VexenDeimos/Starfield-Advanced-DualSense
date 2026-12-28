#include <StarfieldDualSense/EdgePcPresentationFrame.h>
#include <StarfieldDualSense/EdgePcRestoreBranch.h>
#include <StarfieldDualSense/EdgeNativeActionMailbox.h>
#include <cassert>
#include <iostream>
#include <mutex>
#include <latch>
#include <thread>
int main() {
    using F=sds::EdgePcPresentationFrame;
    constexpr auto key=F::rawSelfKeyboard|F::hookSelfKeyboard;
    constexpr auto mouse=F::rawSelfMouse|F::hookSelfMouse;
    static_assert(F::preserve(key,F::keyboard,true));
    static_assert(F::preserve(mouse,F::mouse,true));
    static_assert(F::preserve(key|mouse,3,true));
    static_assert(!F::preserve(key,3,true));
    static_assert(!F::preserve(key|mouse,0,true));
    static_assert(!F::preserve(key,F::keyboard,false));
    static_assert(!F::preserve(F::hookSelfKeyboard,F::keyboard,true));
    static_assert(F::preserve(F::rawSelfKeyboard,F::keyboard,true));
    static_assert(F::preserve(F::rawSelfMouse,F::mouse,true));
    static_assert(F::preserve(F::rawSelfKeyboard|F::rawSelfMouse,3,true));
    // Observed B2 masks: only mouse hook confirmation arrived in this frame.
    static_assert(F::preserve(F::rawSelfKeyboard|F::rawSelfMouse|F::hookSelfMouse,3,true));
    static_assert(!F::preserve(F::hookSelfKeyboard|F::hookSelfMouse,3,true));
    static_assert(!F::preserve(F::rawSelfKeyboard|F::hookSelfMouse,3,true));
    static_assert(!F::preserve(F::rawSelfKeyboard|F::hookExternal,F::keyboard,true));
    static_assert(!F::preserve(F::rawSelfMouse|F::rawExternal,F::mouse,true));
    static_assert(!F::preserve(F::rawSelfKeyboard|F::rawSelfMouse|F::unknown,3,true));
    static_assert(!F::preserve(key|F::rawExternal,F::keyboard,true));
    static_assert(!F::preserve(key|F::hookExternal,F::keyboard,true));
    static_assert(!F::preserve(key|F::unknown,F::keyboard,true));
    static_assert(F::restoreNative(0,0,true,true));
    static_assert(!F::restoreNative(0,0,true,false));
    static_assert(!F::restoreNative(0,0,false,true));
    static_assert(!F::restoreNative(0,F::keyboard,true,true));
    static_assert(!F::restoreNative(0,F::mouse,true,true));
    static_assert(!F::restoreNative(F::rawExternal,0,true,true));
    static_assert(!F::restoreNative(F::hookExternal,0,true,true));
    static_assert(!F::restoreNative(F::unknown,0,true,true));
    F f;
    // Hook evidence consumed by a prior selection must not invalidate a later
    // exact raw tag. Conversely, old raw evidence must not leak forward.
    f.note(F::hookSelfKeyboard);
    assert(!F::preserve(f.take(),F::keyboard,true));
    f.note(F::rawSelfKeyboard);
    assert(F::preserve(f.take(),F::keyboard,true));
    assert(!F::preserve(f.take(),F::keyboard,true));
    f.note(F::rawSelfKeyboard); f.note(F::hookSelfKeyboard);
    assert(f.take()==key && f.clear());
    assert(!F::preserve(f.take(),F::keyboard,true));
    f.note(F::hookExternal); assert(!f.clear());
    assert(f.take()==F::hookExternal && f.clear());
    sds::EdgePcPresentationActivity activity;
    // Build 4 log lines 2949-2955: keyboard then mouse in different polls.
    auto e=activity.observe(F::rawSelfKeyboard,1,true,1,0,1);
    assert(F::preserve(e,1,true));
    e=activity.observe(0,1,true,1,0,1);
    assert(F::preserve(e,1,true));
    e=activity.observe(F::rawSelfMouse,3,true,1,0,1);
    assert(F::preserve(e,3,true));
    e=activity.observe(0,3,true,1,0,1);
    assert(F::preserve(e,3,true));
    assert(!F::restore(e,3,true,false));
    // Real input clears both lanes, even if another tagged event overlaps.
    e=activity.observe(F::rawExternal|F::rawSelfMouse,3,true,1,1,1);
    assert(!F::preserve(e,3,true));
    assert(!F::preserve(activity.observe(0,3,true,1,1,1),3,true));
    // No evidence crosses inactive lanes, a changed generation or manager.
    activity.observe(F::rawSelfKeyboard,1,true,1,1,1);
    activity.observe(0,0,true,1,1,1);
    assert(!F::preserve(activity.observe(0,1,true,1,1,1),1,true));
    activity.observe(F::rawSelfKeyboard,1,true,1,1,1);
    assert(!F::preserve(activity.observe(0,1,true,2,1,1),1,true));
    activity.observe(F::rawSelfKeyboard,1,true,2,1,1);
    assert(!F::preserve(activity.observe(0,1,true,2,2,1),1,true));
    activity.observe(F::rawSelfKeyboard,1,true,2,2,1);
    assert(!F::preserve(activity.observe(0,1,true,2,2,2),1,true));
    activity.observe(F::rawSelfKeyboard,1,true,2,2,2);
    activity.observe(0,1,false,2,2,2);
    assert(!F::preserve(activity.observe(0,1,true,2,2,2),1,true));
    // Fresh press with an already-attributed modifier can restore.
    activity.observe(F::rawSelfKeyboard,1,true,2,2,2);
    e=activity.observe(F::rawSelfMouse,3,true,2,2,2);
    assert(F::restore(e,3,true,true));
    // A live, validated Bluetooth shadow can carry the same raw provenance.
    // A transport handoff, replacement delegate, or reconnect epoch must
    // never inherit attribution, even when the manager address is reused.
    e=activity.observe(F::rawSelfKeyboard,1,true,3,3,1,2,100,1);
    assert(F::preserve(e,1,true));
    assert(F::preserve(activity.observe(0,1,true,3,3,1,2,100,1),1,true));
    e=activity.observe(F::rawSelfMouse,3,true,3,3,1,2,100,1);
    assert(F::restore(e,3,true,true));
    assert(!F::preserve(activity.observe(0,3,true,3,3,1,1,100,1),3,true));
    activity.observe(F::rawSelfKeyboard,1,true,3,3,1,2,100,1);
    assert(!F::preserve(activity.observe(0,1,true,3,3,1,2,101,1),1,true));
    activity.observe(F::rawSelfKeyboard,1,true,3,3,1,2,101,1);
    assert(!F::preserve(activity.observe(0,1,true,3,3,1,2,101,2),1,true));
    activity.observe(F::rawSelfKeyboard,1,true,3,3,1,2,101,2);
    assert(!F::preserve(activity.observe(F::rawExternal,1,true,3,4,1,2,101,2),1,true));
    assert(!F::preserve(activity.observe(0,1,false,3,4,1,2,101,2),1,true));
    // B4 BT and B5 USB hardware traces: a tagged raw packet is consumed
    // on one selector job, then another sees continuing native PC activity.
    // Reproduce both pad-active and PS-preservation cases on both transports.
    for(unsigned transport : {1u,2u}) for(auto lane : {F::keyboard,F::mouse,3u}) {
        for(bool padActive : {false,true}) {
            sds::EdgePcPresentationActivity shared;
            F raw;
            std::mutex lock;
            std::latch firstDone(1), nextDone(1);
            const auto shadowEpoch=transport==2u?3u:0u;
            const auto active=static_cast<std::uint8_t>(lane);
            raw.note(lane);
            std::thread first([&] {
                {
                    std::lock_guard guard(lock);
                    const auto a=shared.observe(raw.take(),active,true,15,raw.epoch(),1,transport,100,shadowEpoch);
                    assert(F::preserve(a,active,!padActive)==!padActive);
                }
                firstDone.count_down();
                nextDone.wait();
            });
            std::thread next([&] {
                firstDone.wait();
                std::lock_guard guard(lock);
                const auto a=shared.observe(raw.take(),active,true,15,raw.epoch(),1,transport,100,shadowEpoch);
                assert(F::preserve(a,active,true));
                assert(!F::restore(a,active,true,false));
                // A genuine input on a different job invalidates provenance.
                raw.note(F::hookExternal);
                assert(!F::preserve(shared.observe(raw.take(),active,true,15,raw.epoch(),1,transport,100,shadowEpoch),active,true));
                nextDone.count_down();
            });
            next.join();
            first.join();
            assert(!F::preserve(shared.observe(0,active,true,15,raw.epoch(),1,transport,100,shadowEpoch),active,true));
            shared.observe(lane,active,true,15,raw.epoch(),1,transport,100,shadowEpoch);
            // An intervening transport change must discard the old record,
            // including when returning to the same native delegate address.
            const auto other=transport==1u?2u:1u;
            assert(!F::preserve(shared.observe(0,active,true,15,raw.epoch(),1,other,100,0),active,true));
            assert(!F::preserve(shared.observe(0,active,true,15,raw.epoch(),1,transport,100,shadowEpoch),active,true));
            shared.observe(lane,active,true,15,raw.epoch(),1,transport,100,shadowEpoch);
            assert(!F::preserve(shared.observe(0,active,true,15,raw.epoch(),1,transport,100,shadowEpoch+1),active,true));
            shared.observe(lane,active,true,15,raw.epoch(),1,transport,100,shadowEpoch);
            shared.reset();
            assert(!F::preserve(shared.observe(0,active,true,15,raw.epoch(),1,transport,100,shadowEpoch),active,true));
        }
    }
    const auto ep=f.epoch();
    f.note(F::hookExternal); assert(f.epoch()==ep+1);
    sds::EdgePcPresentationPresses presses;
    std::array<std::uint64_t,6> serial{1,2,3,4,5,6};
    constexpr std::array<std::uint8_t,6> slots{0,1,2,3,4,5};
    assert(presses.take(F::pressBit(1)|F::pressBit(4),serial,true,slots));
    assert(!presses.take(F::pressBit(1)|F::pressBit(4),serial,true,slots));
    assert(!presses.take(F::rawSelfKeyboard,serial,true,slots));
    assert(!presses.take(F::pressBit(2),serial,false,slots));
    assert(presses.take(F::pressBit(2),serial,true,slots));
    serial[1]=7;
    assert(presses.take(F::pressBit(1),serial,true,slots));
    static_assert(F::restore(key,F::keyboard,true,true));
    static_assert(!F::restore(key,F::keyboard,true,false));
    static_assert(!F::restore(key|F::rawExternal,F::keyboard,true,true));
    static_assert(!F::restore(key,F::keyboard,false,true));
    constexpr auto trial=sds::edgePhase7Bindings();
    static_assert(trial[0].count==2 && trial[0].targets[1]==sds::kEdgePcTargets[1]);
    static_assert(trial[2].count==2 && trial[2].targets[1]==sds::kEdgePcTargets[2]);
    static_assert(trial[1].count==3 && trial[3].count==3);
    constexpr auto stub=sds::edgePcRestoreBranch(0x10000,0x20000,0x30000,0x1122334455667788ull,0x8877665544332211ull);
    static_assert(stub && (*stub)[61]==0xE9 && (*stub)[66]==0xE9);
    static_assert((*stub)[8]==0x88 && (*stub)[23]==0x11 && (*stub)[47]==0x88);
    static_assert(!sds::edgePcRestoreBranch(0x10000,0x900000000ull,0x30000,1,2));
    std::cout<<"PASS: exact raw-tag authority, asynchronous hook evidence, active-lane coverage, native safety gate, frame expiry, external veto\n";
}
