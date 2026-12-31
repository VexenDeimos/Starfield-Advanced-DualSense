#ifdef NDEBUG
#undef NDEBUG
#endif
#include <StarfieldDualSense/GyroAimMailbox.h>
#include <StarfieldDualSense/EdgeEditorDraft.h>
#include <StarfieldDualSense/SettingsMenu.h>
#include <fstream>
#include <filesystem>
#include <limits>
#include <cassert>
#include <iostream>

using namespace sds;
using namespace std::chrono_literals;
constexpr GyroSettings kEnabledGyro{.enabled=true};
struct Rig {
    GyroAimMailbox local;
    GyroAimMailbox& box;
    explicit Rig(GyroAimMailbox* shared=nullptr):box(shared?*shared:local) {}
    std::array<std::int16_t,3> accel{0,8192,0};
    GyroAimMailbox::Clock::time_point time{};
    std::uint32_t tick = 0xffff0000u;
    TouchState input{};
    ConnectionType transport = ConnectionType::Usb;
    GyroWeaponState weapon=GyroWeaponState::Unknown;
    GyroControlContext context=GyroControlContext::OnFoot;
    template<std::size_t N>
    void send(std::array<std::uint8_t,N>& b, std::size_t off, int pitch, int yaw, int roll) {
        std::array<std::int16_t,3> values{static_cast<std::int16_t>(pitch),
            static_cast<std::int16_t>(yaw),static_cast<std::int16_t>(roll)};
        for (int i=0;i<3;++i) {
            const auto u=static_cast<std::uint16_t>(values[i]);
            b[off+15+2*i]=static_cast<std::uint8_t>(u);
            b[off+16+2*i]=static_cast<std::uint8_t>(u>>8);
        }
        for(int i=0;i<3;++i) {
            const auto u=static_cast<std::uint16_t>(accel[i]);
            b[off+21+2*i]=static_cast<std::uint8_t>(u);
            b[off+22+2*i]=static_cast<std::uint8_t>(u>>8);
        }
        for(int i=0;i<4;++i) b[off+27+i]=static_cast<std::uint8_t>(tick>>(8*i));
        box.report(ControllerType::DualSenseEdge,transport,b,input,time);
    }
    void sample(int pitch=0,int yaw=0,int roll=0,int millis=4) {
        time+=std::chrono::milliseconds(millis);
        tick+=static_cast<std::uint32_t>(millis)*3000u;
        if(transport==ConnectionType::Usb) {
            std::array<std::uint8_t,64> b{}; b[0]=1; send(b,1,pitch,yaw,roll);
        } else {
            std::array<std::uint8_t,78> b{}; b[0]=0x31; send(b,2,pitch,yaw,roll);
        }
    }
    GyroAimFrame rate(int pitch,int yaw,int roll=0,int n=40) {
        GyroAimFrame f{};
        for(int i=0;i<n;++i) {sample(pitch,yaw,roll);f=frame();}
        return f;
    }
    GyroAimFrame frame(bool eligible=true) { return box.frame(transport,eligible,time,weapon,context); }
    void arm() { input.l2=0; sample(); (void)frame(); sample(); (void)frame(); }
    GyroAimFrame motion(int pitch,int yaw,int roll=0,int millis=4,int n=60) {
        input.l2=255;
        GyroAimFrame f{};
        for(int i=0;i<n;++i) { sample(pitch,yaw,roll,millis); f=frame(); }
        return f;
    }
};
void gyroDefaultsTests() {
    constexpr GyroSettings defaults{};
    static_assert(!defaults.enabled && defaults.shipGyro && defaults.landVehicleGyro);
    static_assert(defaults.activation==GyroActivationMode::Aim && defaults.landTiltDrive);
    assert(loadConfig("").gyro==defaults);
    assert(loadConfig("GyroEnabled = true\n").gyro==kEnabledGyro);
    for (auto transport:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        for (auto context:{GyroControlContext::OnFoot,GyroControlContext::ShipFlight,GyroControlContext::LandVehicle}) {
            Rig r;
            r.transport=transport;
            r.context=context;
            auto move=[&] {
                r.accel={0,8192,0};
                r.arm();
                if (context==GyroControlContext::OnFoot) return r.motion(400,-500).moving();
                if (context==GyroControlContext::ShipFlight) return r.rate(400,-500).moving();
                r.rate(0,0,0,150);
                r.accel={-4096,7094,0};
                return r.rate(0,0,0,150).moving();
            };
            assert(!move());
            r.box.configure(kEnabledGyro);
            assert(move());
            r.box.configure(defaults);
            assert(!r.frame().moving() && !move());
        }
    }
    std::cout<<"PASS gyro defaults, master activation and live reset on foot, in flight and in vehicles on USB/BT\n";
}
void vehicleTests() {
    for (auto transport:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        Rig v;
        v.transport=transport;
        v.context=GyroControlContext::ShipFlight;
        auto settings=kEnabledGyro;
        settings.shipGyro=false;
        v.box.configure(settings);
        v.arm();
        assert(!v.rate(500,-500).moving()); // explicit ship opt-out
        settings.shipGyro=true;
        settings.activation=GyroActivationMode::WeaponDrawn;
        const auto defaults=settings;
        v.box.configure(settings);
        v.input.l2=0;
        auto ship=v.rate(400,-500);
        assert(ship.context==GyroControlContext::ShipFlight && ship.x>0.65F && ship.y>0.5F && ship.steering==0.0F);
        assert(v.rate(0,-1000).x>0.99F && v.rate(1000,0).y>0.99F);
        // Tune only flight axes; on-foot preferences must not affect flight.
        settings.horizontalSensitivity=0.0F; settings.verticalSensitivity=0.0F;
        settings.maximumSpeed=0.0F; settings.invertHorizontal=true;
        settings.invertVertical=true; settings.deadzone=300.0F;
        v.box.configure(settings);
        assert(v.rate(400,-500).x>0.65F && v.rate(400,-500).y>0.5F);
        settings.shipHorizontalSensitivity=0.5F;
        settings.shipVerticalSensitivity=0.25F;
        settings.shipDeadzone=100.0F;
        settings.shipSmoothingMs=0.0F;
        settings.shipInvertHorizontal=true;
        settings.shipInvertVertical=true;
        settings.shipMaximumSpeed=0.25F;
        v.box.configure(settings);
        auto tuned=v.rate(400,-500);
        assert(std::fabs(tuned.x+0.20F)<0.001F && std::fabs(tuned.y+0.075F)<0.001F);
        assert(std::fabs(std::hypot(v.rate(2000,-2000).x,v.rate(2000,-2000).y)-0.25F)<0.001F);
        settings=defaults;v.box.configure(settings);
        assert(ship.activationMode==GyroActivationMode::Always);
        assert(!v.rate(0,0,650).moving()); // ship roll is not yet mapped
        v.input.rightX=200;
        assert(!v.rate(500,-500).moving());
        v.input.rightX=128;
        assert(v.rate(500,-500).moving());
        v.box.edgeAction(transport,true,true);
        assert(!v.rate(500,-500).moving());
        v.box.edgeAction(transport,false,true);
        assert(v.rate(500,-500).moving());
        v.box.edgeAction(transport,false,false);
        assert(!v.rate(500,-500).moving());
        v.box.edgeAction(transport,true,true);
        assert(v.rate(500,-500).moving());
        assert(!v.frame(false).moving());
        assert(!v.frame().moving());
        assert(v.rate(500,-500).moving());

        // Context transition cancels old ship rate and override flags.
        v.context=GyroControlContext::LandVehicle;
        assert(!v.frame().moving());
        v.accel={0,8192,0};
        assert(!v.rate(600,-600,300,120).moving());
        v.accel={-4096,7094,0}; // +30 deg clockwise
        auto wheel=v.rate(0,0,0,120);
        assert(wheel.steering>0.95F && wheel.x==0.0F && wheel.y==0.0F && wheel.steering<=settings.landMaximumSteering);
        // HID freshness alone cannot renew the game-context lease.
        for(int i=0;i<25;++i) v.sample();
        assert(!v.frame().moving());
        assert(v.rate(0,0,0,120).steering>0.95F);
        // Physical drive Y and camera are independent of land steering.
        v.input.leftY=15;
        v.input.rightY=200;
        wheel=v.rate(0,0,0);
        assert(wheel.steering>0.95F && wheel.rawLeftY==15 && !wheel.rightNeutral);
        assert(wheel.x==0.0F && wheel.y==0.0F);
        assert(mergeGyroLandStick(wheel.rawLeftX,15,{},wheel.steering,0).x==wheel.steering);
        v.input.leftX=200;
        assert(!v.rate(0,0,0).moving());
        assert(mergeGyroLandStick(200,128,{0.6F,0},-0.9F,0).x==0.6F);
        assert(mergeGyroLandStick(128,128,{0.01F,0},0.0F,0).x==0.01F);
        v.input.leftX=128;
        v.input.rightY=128;
        v.accel={4096,7094,0};
        assert(v.rate(0,0,0,120).steering<-0.95F);
        settings.landInvertSteering=true;
        settings.landMaximumSteering=0.25F;
        settings.shipMaximumSpeed=0.0F;
        settings.maximumSpeed=0.0F;
        v.box.configure(settings);
        auto inverted=v.rate(0,0,0,120);
        assert(inverted.steering>0.2F && inverted.steering<=0.25F && !inverted.lookMoving());
        settings.landInvertSteering=false;
        settings.landMaximumSteering=1.0F;
        settings.landFullTurnDegrees=60.0F;
        settings.landDeadzoneDegrees=10.0F;
        settings.landSensitivity=0.5F;
        v.box.configure(settings);
        auto longTurn=v.rate(0,0,0,120);
        assert(std::fabs(longTurn.steering+0.2F)<0.004F);
        settings.landSmoothingMs=0.0F;
        v.box.configure(settings);
        v.accel={0,8192,0};assert(!v.rate(0,0,0).moving());
        v.accel={-4096,7094,0};
        assert(v.rate(0,0,0,1).steering>0.19F); // immediate, no angle filter
        settings.landSmoothingMs=150.0F;
        v.box.configure(settings);
        v.accel={0,8192,0};assert(!v.rate(0,0,0).moving());
        v.accel={-4096,7094,0};
        assert(!v.rate(0,0,0,1).moving()); // high filter remains inside deadzone
        settings=defaults;
        v.box.configure(settings);
        v.accel={0,8192,0};
        assert(!v.rate(0,0,0,120).moving());
        v.accel={0,0,8192}; // controller flat
        assert(!v.rate(0,0,0,120).moving());
        v.accel={-4096,7094,0};
        assert(v.rate(0,0,0,120).moving());
        assert(!v.frame(false).moving());
        v.context=GyroControlContext::OnFoot;
        v.weapon=GyroWeaponState::Holstered;
        assert(!v.rate(400,-500).moving()); // on-foot activation unchanged
        v.context=GyroControlContext::LandVehicle;
        settings.enabled=false;
        v.box.configure(settings);
        assert(!v.rate(500,-500).moving()); // master gates vehicle modes
        v.box.edgeAction(transport,false,true);
        assert(!v.rate(500,-500).moving());
        settings.enabled=true;
        settings.landVehicleGyro=false;
        v.box.configure(settings);
        assert(!v.rate(500,-500).moving());
    }
    std::cout<<"PASS vehicle profile switches, flight gates, wheel angle, physical priority, context lease, Edge activation and cancellation on USB/BT\n";
}
void landDriveTests() {
    for (const auto transport:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        Rig v; v.transport=transport;
        v.context=GyroControlContext::LandVehicle;
        auto g=kEnabledGyro;
        g.landSmoothingMs=0.0F;
        v.box.configure(g);
        auto pose=[&](float pitch,float wheel,int n=1) {
            constexpr float rad=0.01745329252F;
            const float horizontal=8192.0F*std::cos(pitch*rad);
            v.accel={static_cast<std::int16_t>(-horizontal*std::sin(wheel*rad)),
                static_cast<std::int16_t>(horizontal*std::cos(wheel*rad)),
                static_cast<std::int16_t>(8192.0F*std::sin(pitch*rad))};
            return v.rate(0,0,0,n);
        };
        // A steep resting angle is an explicit choice on Bluetooth.
        if (v.transport==ConnectionType::Bluetooth) v.box.recenterLandTilt();
        // A tilted hand position should be neutral. Wait for a stable pose,
        // and never learn from active stick input or a turn.
        v.input.leftY=20;
        assert(!pose(-35,0,130).driveCalibrated);
        v.input.leftY=128;
        assert(!pose(-35,25,130).driveCalibrated);
        assert(!pose(-35,0,60).driveArmed);
        assert(!pose(-45,0,50).driveArmed);
        auto center=pose(-35,0,130);
        assert(center.driveArmed && center.driveCalibrated && !center.moving());
        assert(std::fabs(center.driveCenter+35.0F)<0.1F);
        assert(pose(-30,0).drive==0 && pose(-40,0).drive==0);
        assert(std::fabs(pose(-21,0).drive-0.5F)<0.002F);
        assert(std::fabs(pose(-49,0).drive+0.5F)<0.002F);
        assert(pose(-10,0,500).drive>0.99F);
        assert(pose(-35,0).drive==0.0F);
        assert(pose(-60,0,500).drive<-0.99F);
        for (const float angle:{-35.0F,35.0F}) {
            auto wheel=pose(-35,angle);
            assert(std::fabs(wheel.steering)>0.98F && wheel.drive==0.0F);
            auto diag=pose(-10,angle);
            assert(diag.steering*angle>0.0F && diag.drive>0.99F && !diag.lookMoving());
            const auto merged=mergeGyroLandStick(128,128,{},diag.steering,diag.drive);
            assert(std::fabs(std::hypot(merged.x,merged.y)-1.0F)<0.0001F);
            assert(merged.y>0.7F && merged.x*angle>0.0F);
            auto reverse=pose(-60,angle);
            assert(reverse.steering*angle>0 && reverse.drive<-0.99F);
        }
        // Manual X wins independently. Manual Y requires a return to neutral.
        v.input.leftX=230;v.input.rightX=12;
        auto manualX=pose(-10,30);
        assert(manualX.drive>0.99F && manualX.steering==0.0F && !manualX.lookMoving());
        auto lateX=mergeGyroLandStick(230,128,{0.8F,0.0F},-0.4F,0.5F);
        assert(lateX.x==0.8F && lateX.y==0.5F);
        v.input.leftX=128;v.input.leftY=240;
        auto manualY=pose(-10,30);
        assert(manualY.drive==0 && manualY.steering>0.98F && !manualY.driveArmed);
        auto lateY=mergeGyroLandStick(128,240,{0.0F,-0.8F},0.4F,0.5F);
        assert(lateY.y==-0.8F && lateY.x==0.4F);
        v.input.leftY=128;v.input.rightX=128;
        assert(!pose(-10,0,150).moving());
        assert(pose(-35,0,35).driveArmed);
        assert(pose(-10,0).drive>0.99F);
        // Blocked menus report OnFoot even while the rover remains occupied.
        v.context=GyroControlContext::OnFoot;
        assert(!v.frame(false).moving());
        v.context=GyroControlContext::LandVehicle;
        assert(!pose(-10,0,150).moving());
        assert(pose(-35,0,35).driveArmed);
        assert(pose(-10,0).drive>0.99F);
        v.box.edgeAction(transport,true,true);
        assert(!v.frame().moving());
        v.box.edgeAction(transport,true,true);
        assert(!pose(-10,0,120).moving());
        assert(pose(-35,0,35).driveArmed);
        assert(pose(-10,0).drive>0.99F);
        v.time+=100ms;
        assert(!v.frame().moving());
        assert(!pose(-10,0,130).moving());
        assert(pose(-35,0,35).driveArmed);
        assert(pose(-10,0).drive>0.99F);
        // Repeated packets with a frozen sensor timestamp cannot hold drive.
        for(int i=0;i<25;++i) {v.tick-=12000u;v.sample();(void)v.frame();}
        assert(!v.frame().moving());
        assert(!pose(-10,0,130).moving());
        assert(pose(-35,0,35).driveArmed);
        assert(pose(-10,0).drive>0.99F);
        v.accel={0,0,0};v.sample();
        assert(!v.frame().moving());
        assert(!pose(-10,0,130).moving());
        assert(pose(-35,0,35).driveArmed);
        assert(pose(-10,0).drive>0.99F);
        v.box.suspend(v.transport);
        v.transport=transport==ConnectionType::Usb?ConnectionType::Bluetooth:ConnectionType::Usb;
        assert(!pose(-10,0,130).moving());
        assert(pose(-35,0,35).driveArmed);
        assert(pose(-60,0).drive<-0.99F);
        v.box.recenterLandTilt();
        assert(!v.frame().moving() && !v.frame().driveCalibrated);
        assert(pose(-20,0,130).driveArmed);
        assert(pose(5,0).drive>0.99F);
        assert(pose(-45,0).drive<-0.99F);
        g.landInvertDrive=true;g.landMaximumDrive=0.4F;
        v.box.configure(g);
        assert(pose(-20,0,35).driveArmed);
        assert(std::fabs(pose(5,0).drive+0.4F)<0.001F);
        g.landTiltDrive=false;
        v.box.configure(g);
        auto off=pose(5,35,130);
        assert(off.steering>0.98F && off.drive==0.0F && !off.driveArmed);
        g.landTiltDrive=true;g.landInvertDrive=false;g.landMaximumDrive=1.0F;
        g.landSmoothingMs=50.0F;
        v.box.configure(g);
        if (v.transport==ConnectionType::Bluetooth) v.box.recenterLandTilt();
        assert(pose(-35,0,140).driveArmed);
        // A rapid change in wheel angle at constant pitch is pure steering.
        pose(-35,50,140);
        for (int i=0;i<140;++i) assert(pose(-35,-50).drive==0.0F);
        pose(-21,50,140);
        for (int i=0;i<140;++i) assert(std::fabs(pose(-21,-50).drive-0.5F)<0.003F);
        assert(pose(-10,0,100).drive>0.99F);
        assert(!pose(-35,0,100).moving());
        v.context=GyroControlContext::OnFoot;
        assert(!v.frame().moving());
        v.context=GyroControlContext::LandVehicle;
        assert(!v.frame().driveCalibrated);
        assert(!pose(-10,0,20).moving());
        // Reproduce the B3 log's neutral angle, full excursions, a steep
        // tilt through 90 degrees and a return directly to normal drive.
        constexpr float rest=-16.4F;
        assert(pose(rest,0,180).driveArmed);
        assert(std::fabs(v.frame().driveCenter-rest)<0.1F);
        for (int cycle=0;cycle<3;++cycle) {
            const auto away=pose(24.3F,0,120);
            assert(away.driveArmed && away.drive>0.99F);
            assert(std::string_view(away.driveState)=="FORWARD" && away.driveAccel==v.accel);
            assert(mergeGyroLandStick(127,128,{},0,away.drive).y>0.99F);
            assert(pose(87,0,50).drive>0.99F);
            assert(pose(90,0,50).drive>0.99F);
            assert(pose(97,0,50).drive>0.99F);
            assert(pose(36.8F,0,100).drive>0.99F);
            assert(pose(rest,0,120).drive==0.0F);
            const auto toward=pose(-36.3F,0,120);
            assert(toward.driveArmed && toward.drive<-0.85F);
            assert(std::string_view(toward.driveState)=="REVERSE" && toward.driveAccel==v.accel);
            assert(mergeGyroLandStick(128,127,{},0,toward.drive).y<-0.85F);
            assert(pose(-91,0,50).drive<-0.99F);
            assert(pose(-47.3F,0,100).drive<-0.99F);
            assert(pose(rest,0,120).drive==0.0F);
        }
        // An unusable sample yields no output. A brief acceleration spike
        // must not create an indefinite lockout when valid tilt resumes.
        assert(pose(24.3F,0,100).drive>0.99F);
        v.accel={0,14500,6600};
        v.sample();
        assert(!v.frame().moving() && std::string_view(v.frame().driveState)=="REJECTED");
        assert(pose(24.3F,0).drive>0.99F);
        v.accel={0,-8192,0}; // face down is not a valid drive pose
        assert(!v.rate(0,0,0,1).moving());
        assert(pose(24.3F,0,90).drive>0.99F);
        v.accel={0,14500,6600};
        assert(!v.rate(0,0,0,25).moving());
        assert(!pose(24.3F,0,100).driveArmed);
        assert(std::string_view(v.frame().driveState)=="WAIT_NEUTRAL");
        // Crossing neutral quickly is sufficient after a genuine stop.
        // Do not retain the old smoothed throttle through the crossing.
        assert(pose(rest,0,3).driveArmed && v.frame().drive==0.0F);
        assert(pose(-47.3F,0,100).drive<-0.99F);
        v.input.leftY=0;
        assert(!pose(-47.3F,0).driveArmed);
        v.input.leftY=128;
        assert(!pose(-47.3F,0,100).driveArmed);
        assert(pose(-23.5F,0).drive==0.0F);
        assert(pose(-9.5F,0).drive==0.0F && v.frame().driveArmed);
        assert(pose(24.3F,25,110).drive>0.99F && v.frame().steering>0.5F);
        // Held deflection across a menu remains blocked, even after a
        // transient acceleration spike. Center, then move to reverse again.
        assert(!v.frame(false).moving());
        assert(!pose(24.3F,0,100).driveArmed);
        v.accel={0,15000,6500};v.sample();
        assert(!pose(24.3F,0,100).driveArmed);
        assert(pose(rest,0,2).driveArmed && v.frame().drive==0.0F);
        assert(pose(-47.3F,0,100).drive<-0.99F);
    }
    std::cout<<"PASS Phase 13 B4: tilt drive recovery, diagonal limits, calibration, lifecycle and per-axis takeover on USB/BT\n";
}
void bluetoothLandCenterTests() {
    using Accel=std::array<std::int16_t,3>;
    constexpr Accel rest{883,7802,-2449};
    constexpr Accel tipped{8,6550,5353}; // +39.3 degrees, mistakenly learned in B4
    constexpr Accel flat{0,8192,0};
    const auto settings=kEnabledGyro;
    for (const int interval:{4,8,12}) {
        Rig v;
        v.context=GyroControlContext::LandVehicle;
        v.transport=ConnectionType::Bluetooth;
        v.box.configure(settings);
        v.input.leftX=130; v.input.leftY=124;
        auto sample=[&](Accel raw) {
            v.accel=raw;
            v.sample(0,0,0,interval);
            return v.frame();
        };
        auto hold=[&](Accel raw,int millis) {
            GyroAimFrame f;
            for (int t=0;t<millis;t+=interval) f=sample(raw);
            return f;
        };
        // Interpolate the sparse Bluetooth diagnostics, not an HID capture.
        // During the first 756 ms the grip gradually shifted by 8 degrees.
        constexpr std::array<int,4> ms{0,253,505,756};
        constexpr std::array<Accel,4> start{rest,Accel{771,8026,-2150},
            Accel{819,8069,-1743},Accel{867,8316,-1329}};
        for (int t=0;t<=ms.back();t+=interval) {
            const int i=t<ms[1]?0:t<ms[2]?1:2;
            Accel raw{};
            for (int a=0;a<3;++a)
                raw[a]=static_cast<std::int16_t>(start[i][a]+(start[i+1][a]-start[i][a])*
                    (t-ms[i])/(ms[i+1]-ms[i]));
            const auto f=sample(raw);
            if (t<150) assert(!f.driveCalibrated && f.drive==0.0F);
            if (t>=250) assert(f.driveCalibrated && f.driveArmed);
            if (t<500) assert(f.drive==0.0F);
        }
        const float center=v.frame().driveCenter;
        assert(center>-18.0F && center<-14.0F);
        assert(hold(rest,300).drive==0.0F);
        assert(hold({0,8068,1423},400).drive>0.99F);  // ordinary tilt away
        assert(hold(tipped,1200).drive>0.99F && v.frame().driveCenter==center);
        assert(hold(rest,300).drive==0.0F);
        assert(hold({0,6275,-5266},400).drive<-0.99F); // tip toward the player
        v.input.leftY=0;
        assert(!hold(tipped,200).driveArmed);
        v.input.leftY=127;
        assert(hold(tipped,500).drive==0.0F && !v.frame().driveArmed);
        assert(hold(rest,250).driveArmed && v.frame().driveCenter==center);
        assert(hold({-3990,6910,1800},400).drive>0.99F && v.frame().steering>0.9F);
    }
    // If the player is already pressing into a tilt when control returns,
    // do not teach that angle as neutral, even during a long, steady hold.
    for (const auto z:{-5353,5353}) {
        Rig v;
        v.context=GyroControlContext::LandVehicle;
        v.transport=ConnectionType::Bluetooth;
        v.box.configure(settings);
        v.accel={8,6550,static_cast<std::int16_t>(z)};
        const auto held=v.rate(0,0,0,2600);
        assert(!held.driveCalibrated && !held.driveArmed && held.drive==0.0F);
        assert(std::string_view(held.driveState)=="WAIT_LEVEL");
        v.accel=flat;
        assert(v.rate(0,0,0,180).driveArmed);
        assert(std::fabs(v.frame().driveCenter)<1.0F);
        v.accel={8,6550,static_cast<std::int16_t>(z)};
        assert(v.rate(0,0,0,180).drive*(z>0?1:-1)>0.99F);
        // A deliberate Recenter is allowed to choose a steeper grip.
        v.box.recenterLandTilt();
        assert(!v.frame(false).driveArmed);
        const auto manual=v.rate(0,0,0,180);
        assert(manual.driveArmed && std::fabs(manual.driveCenter)>38 && manual.drive==0.0F);
        v.context=GyroControlContext::OnFoot;
        (void)v.frame();
        v.context=GyroControlContext::LandVehicle;
        assert(!v.rate(0,0,0,200).driveCalibrated);
    }
    // USB retains B4 timing and calibration, including the known good grip.
    Rig u;
    u.context=GyroControlContext::LandVehicle;
    u.box.configure(settings);
    u.accel={892,8258,-486};
    assert(!u.rate(0,0,0,75).driveArmed);
    const auto usb=u.rate(0,0,0,40);
    assert(usb.driveArmed && std::fabs(usb.driveCenter+3.3F)<0.15F && usb.drive==0.0F);
    std::cout<<"PASS Phase 13 B5: BT settling, sustained deflection, recovery, manual recenter and USB reference\n";
}
// During ScopeMenu the short fade must inhibit output without losing the
// physical L2 latch. Use real USB/BT report decoding and the live mailbox.
void scopedAimTests() {
    for (auto t : {ConnectionType::Usb, ConnectionType::Bluetooth}) {
        for (int entry : {61, 71, 255}) {
            Rig r; r.transport=t; r.box.configure(kEnabledGyro); r.arm();
            r.input.l2=static_cast<std::uint8_t>(entry);
            r.sample(1100,-1400);
            const auto before=r.frame();
            assert(before.armed && before.held == (entry>=64));
            auto fade=[&] { return r.box.frame(t,true,r.time,r.weapon,r.context,true); };
            auto paused=fade();
            assert(!paused.held && !paused.moving() && paused.armed);
            // The USB fade began at 61/255 in one capture. Crossing the
            // 64 threshold mid-fade must work without a second pull.
            r.input.l2=255;
            for(int i=0;i<88;++i) {
                r.sample(-1800,1900);
                paused=fade();
                assert(paused.fresh && !paused.held && !paused.moving() && paused.armed);
            }
            assert(!r.frame().moving()); // no movement accumulated while obscured
            r.sample();
            assert(!r.frame().moving());
            const auto live=r.rate(600,-700);
            assert(live.held && live.x>0.60F && live.y>0.50F);
            r.input.rightX=200; r.sample(900,900);
            assert(!r.frame().moving());
            r.input.rightX=128;
            assert(r.rate(750,-750).moving());
            // Release during zoom-out and reopen with a normal pull.
            assert(!fade().moving());
            r.input.l2=0; r.sample(2000,2000);
            assert(!fade().moving() && !r.frame().moving());
            assert(!r.rate(900,-900).moving());
            assert(r.motion(900,-900).moving());
        }
        for(int interrupt=0;interrupt<5;++interrupt) {
            Rig r; r.transport=t; r.box.configure(kEnabledGyro); r.arm();
            assert(r.motion(700,-700).moving());
            auto fade=[&] {return r.box.frame(t,true,r.time,r.weapon,r.context,true);};
            assert(!fade().moving());
            switch(interrupt) {
            case 0: (void)r.frame(false); break; // real menu or lost focus
            case 1: r.box.suspend(t); break;
            case 2: r.time+=100ms; break;
            case 3: r.transport=t==ConnectionType::Usb ? ConnectionType::Bluetooth : ConnectionType::Usb; break;
            case 4: {
                r.box.configure(GyroSettings{});
                assert(!fade().moving());
                r.box.configure(kEnabledGyro); break;
            }
            }
            r.sample(1500,-1700);
            (void)r.box.frame(r.transport,true,r.time,r.weapon,r.context,true);
            assert(!r.motion(900,-900).moving());
            r.arm(); assert(r.motion(900,-900).moving());
        }
        // A held trigger from outside gameplay must never acquire permission
        // simply because the next frame happens to be a scope fade.
        Rig cold; cold.transport=t; cold.box.configure(kEnabledGyro); cold.input.l2=255;
        cold.sample(900,-900);
        (void)cold.box.frame(t,true,cold.time,cold.weapon,cold.context,true);
        assert(!cold.motion(900,-900).moving());
        // Other activation modes retain a deliberate Edge pause.
        for(auto mode:{GyroActivationMode::Always,GyroActivationMode::WeaponDrawn}) {
            Rig r; r.transport=t; r.weapon=GyroWeaponState::Drawn;
            auto settings=kEnabledGyro; settings.activation=mode; r.box.configure(settings);
            r.arm(); assert(r.rate(600,-700).moving());
            r.box.edgeAction(t,true,true);
            assert(!r.rate(600,-700).moving());
            assert(!r.box.frame(t,true,r.time,r.weapon,r.context,true).moving());
            r.sample(600,-700);
            assert(!r.frame().moving() && r.frame().edgeToggled);
            r.box.edgeAction(t,true,true);
            assert(r.rate(600,-700).moving());
        }
        Rig range; range.transport=t; range.box.configure(kEnabledGyro); range.arm();
        assert(std::fabs(range.motion(0,-2300).x-1.0F)<0.001F);
        assert(std::fabs(range.motion(-2300,0).y+1.0F)<0.001F);
        const auto diagonal=range.motion(2200,-2200);
        assert(std::fabs(std::hypot(diagonal.x,diagonal.y)-1.0F)<0.001F);
        const auto custom=loadConfig("GyroEnabled = true\nGyroMaximumSpeed = 0.75\n").gyro;
        range.box.configure(custom);range.arm();
        const auto old=range.motion(2200,-2200);
        assert(std::fabs(std::hypot(old.x,old.y)-0.75F)<0.001F);
        const auto slow=range.motion(265,-265);
        assert(std::fabs(slow.x-0.20F)<0.001F && std::fabs(slow.y-0.20F)<0.001F);
    }
    std::cout<<"PASS scoped fades, full-range on-foot defaults and saved limits on USB and Bluetooth\n";
}
int main() {
    gyroDefaultsTests();
    scopedAimTests();
    bluetoothLandCenterTests();
    vehicleTests();
    landDriveTests();
    Rig r;
    r.box.configure(kEnabledGyro);
    // Holding L2 when first eligible must never engage without release.
    assert(!r.motion(800,800).moving());
    r.arm();
    auto f=r.motion(20,-30,0);
    assert(f.fresh && f.held && !f.moving());
    f=r.motion(400,-500,0);
    assert(f.x>0.40F && f.x<0.44F && f.y>0.30F && f.y<0.35F);
    // B2 failure: consumer measured now, then a newer HID report arrived
    // before the snapshot lock. This is fresh data, not stale input.
    for (unsigned i=0;i<500;++i) {
        const auto consumerStarted=r.time;
        r.sample(400,-500);
        const auto racing=r.box.frame(r.transport,true,consumerStarted);
        assert(racing.fresh && racing.held && racing.moving());
    }
    // Opposite physical pitch must reverse vertical output with yaw unchanged.
    f=r.motion(-400,-500);
    assert(f.x>0.40F && f.x<0.44F && f.y< -0.30F && f.y> -0.35F);
    f=r.motion(0,0,2000);
    assert(!f.moving()); // pure local Z is not bound
    f=r.motion(2000,-2000);
    assert(std::fabs(std::hypot(f.x,f.y)-1.0F)<0.00001F);
    // Physical right stick wins immediately, without sticky gyro residue.
    r.input.rightX=210;
    r.sample(1000,1000);
    f=r.frame();
    assert(!f.physicalNeutral && !f.moving());
    r.input.rightX=128;
    r.sample(0,0);
    assert(!r.frame().moving());
    r.motion(800,800);
    r.input.l2=0; r.sample();
    assert(!r.frame().held && !r.frame().moving());
    // Menu/focus loss and held button across gate re-open require release.
    assert(r.motion(800,-800).moving());
    assert(!r.frame(false).moving());
    assert(!r.motion(800,-800).moving());
    r.arm();
    assert(r.motion(800,-800).moving());
    // A reporting gap cannot sustain a movement.
    r.time+=100ms;
    f=r.frame();
    assert(!f.fresh && !f.moving());
    assert(!r.motion(800,-800).moving());
    r.arm(); assert(r.motion(400,-500).moving());
    // Device disconnect invalidates freshness and arm.
    r.box.suspend(ConnectionType::Usb);
    assert(!r.frame().fresh);
    assert(!r.motion(400,-500).moving());
    r.arm();
    const auto usb=r.motion(400,-500,0,4,100);
    r.transport=ConnectionType::Bluetooth;
    assert(!r.motion(400,-500,0,2).moving());
    r.arm();
    const auto bt=r.motion(400,-500,0,2,200);
    assert(std::fabs(usb.x-bt.x)<0.005F && std::fabs(usb.y-bt.y)<0.005F);
    for (unsigned i=0;i<1000;++i) {
        const auto oldConsumerTime=r.time;
        r.sample(400,-500,0,2);
        const auto racing=r.box.frame(r.transport,true,oldConsumerTime);
        assert(racing.fresh && racing.held && racing.moving());
    }
    // Return to USB while held, no old state may survive.
    r.transport=ConnectionType::Usb;
    assert(!r.motion(400,-500).moving());
    std::cout<<"Phase 11 Build 4 baseline: pitch correction, timing race, activation, and lifecycle tests PASS\n";
    // Settings changes preserve default B4 tuning, apply independently, clamp
    // native output and prevent stale motion after editing.
    for(auto t:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        Rig v;v.transport=t;v.arm();
        auto settings=kEnabledGyro;
        settings.horizontalSensitivity=2.0F;settings.verticalSensitivity=0.5F;
        settings.maximumSpeed=1.0F;settings.smoothingMs=0;
        v.box.configure(settings);v.arm();
        auto mv=v.motion(200,-200);
        assert(std::fabs(mv.x-0.27F)<0.002F && std::fabs(mv.y-0.0675F)<0.002F);
        settings.invertHorizontal=settings.invertVertical=true;
        v.box.configure(settings);v.arm();mv=v.motion(200,-200);
        assert(mv.x<0 && mv.y<0);
        settings.maximumSpeed=0.20F;
        v.box.configure(settings);v.arm();mv=v.motion(2000,-2000);
        assert(std::fabs(std::hypot(mv.x,mv.y)-0.20F)<0.002F);
        settings.deadzone=300;v.box.configure(settings);v.arm();
        assert(!v.motion(200,-200).moving());
        settings=kEnabledGyro;settings.smoothingMs=150;v.box.configure(settings);v.arm();
        v.input.l2=255;v.sample(0,-500);v.sample(0,-500);assert(!v.frame().moving());
        settings.smoothingMs=0;v.box.configure(settings);v.arm();
        v.input.l2=255;v.sample(0,-500);v.sample(0,-500);assert(v.frame().moving());

        // Gravity projection: controller upright uses local Y, horizontal
        // controller uses world-vertical Z with sign from gravity.
        settings.aimingSpace=GyroAimingSpace::Gravity;v.box.configure(settings);
        v.accel={0,8192,0};v.arm();mv=v.motion(400,-500);
        assert(mv.x>0.4F&&mv.y>0.3F);
        v.box.suspend(t);v.accel={0,0,-8192};v.arm();mv=v.motion(400,0,500);
        assert(mv.x>0.4F&&mv.y>0.3F);
        assert(!v.motion(0,500,0).moving());
        // Pure controller-relative roll must remain ignored.
        settings.aimingSpace=GyroAimingSpace::Controller;
        v.box.configure(settings);v.arm();assert(!v.motion(0,0,500).moving());

        // Real Edge sessions, transport-local transition ownership, and the
        // actual native mailbox integration (not just direct method calls).
        Rig e(&gyroAimMailbox());e.transport=t;e.box.suspend(t);settings=kEnabledGyro;
        e.box.configure(settings);e.arm();
        EdgeNativeActionMailbox edge;EdgeMappingSession session;EdgeTransitionBatch unused;
        EdgeBindings bindings{};
        bindings[0]=*edgeParseBinding("\"Gyro.Toggle\"");
        bindings[1]=*edgeParseBinding("\"Gyro.Hold\"");
        bindings[2]=*edgeParseBinding("\"Gyro.Hold\""); // shared target ownership
        bindings[3]=*edgeParseBinding("\"Native.Inventory\"");
        assert(session.configure(bindings,unused));
        edge.initializeBindings(bindings);edge.setMixedBlocked(false);
        auto report=[&](std::uint8_t buttons){
            e.sample(0,-500);(void)e.frame();
            auto gate=edge.mixedGate();auto batch=session.report(buttons,!gate.blocked,e.time);
            assert(edge.publishMixedReport(t,e.input,batch,e.time,gate));
        };
        report(0);report(kEdgeLeftFn);
        assert(e.rate(0,-500).moving());assert(!edge.take(t,true,e.time));
        report(kEdgeLeftFn);assert(e.rate(0,-500).moving()); // no repeat toggle
        report(0);assert(e.rate(0,-500).moving()); // latched
        report(kEdgeLeftFn);assert(!e.rate(0,-500).moving());report(0);
        report(kEdgeRightFn);assert(e.rate(0,-500).moving());
        report(kEdgeRightFn|kEdgeLeftBack);report(kEdgeLeftBack);
        assert(e.rate(0,-500).moving());report(0);assert(!e.rate(0,-500).moving());
        report(kEdgeRightFn);assert(e.rate(0,-500).moving());
        assert(!e.frame(false).moving());report(kEdgeRightFn);
        assert(!e.rate(0,-500).moving());report(0);report(kEdgeRightFn);
        assert(e.rate(0,-500).moving());
        // A live remap must invalidate an active held/latching action.
        auto replacement=bindings;replacement[1]={};
        assert(edge.requestBindings(replacement));assert(!e.rate(0,-500).moving());
        e.box.suspend(t);
        // Always On: no L2 required; Toggle pauses, Hold temporarily overrides.
        settings.activation=GyroActivationMode::Always;
        e.box.configure(settings);e.arm();assert(e.rate(0,-500).moving());
        e.box.edgeAction(t,true,true);assert(!e.rate(0,-500).moving());
        e.box.edgeAction(t,false,true);assert(e.rate(0,-500).moving());
        e.box.edgeAction(t,false,false);assert(!e.rate(0,-500).moving());
        e.box.edgeAction(t,true,true);assert(e.rate(0,-500).moving());
        settings.enabled=false;e.box.configure(settings);
        e.box.edgeAction(t,true,true);e.box.edgeAction(t,false,true);
        assert(!e.rate(0,-500).moving());assert(!e.motion(0,-500).moving());
        e.box.suspend(t);
    }
    // B6: native condition decode and physical draw-state semantics.
    // B7: decode the read-only actor-state bits independently from
    // equipment. Non-draw bits cannot activate gyro; missing inventory is
    // unknown, not fists. Native default unarmed form is excluded.
    assert(decodeGyroWeaponState(0xF0000100u,std::nullopt)==GyroWeaponState::Holstered);
    assert(decodeGyroWeaponState(0xF0000101u,0u)==GyroWeaponState::Fists);
    assert(decodeGyroWeaponState(0xF0000102u,kGyroUnarmedWeaponForm)==GyroWeaponState::Fists);
    assert(decodeGyroWeaponState(0xF0000101u,0x1234u)==GyroWeaponState::Drawn);
    assert(decodeGyroWeaponState(0xF0000102u,0x1234u)==GyroWeaponState::Drawn);
    assert(decodeGyroWeaponState(0xF0000103u,0x1234u)==GyroWeaponState::Drawn);
    assert(decodeGyroWeaponState(1u,std::nullopt)==GyroWeaponState::Unknown);
    assert(decodeGyroWeaponState(std::nullopt,0x1234u)==GyroWeaponState::Unknown);
    {
        GyroWeaponStateSampler sampler;
        std::optional<std::uint32_t> equipped=0x1234u;
        int reads=0;
        auto query=[&] {++reads;return equipped;};
        auto time=GyroWeaponStateSampler::Clock::time_point{};
        auto check=[&](std::uintptr_t actor,std::optional<std::uint32_t> raw,GyroWeaponState expected,int count) {
            const auto observation=sampler.sample(actor,raw,time,query);
            assert(observation.state==expected && reads==count);
        };
        check(1,0u,GyroWeaponState::Holstered,0);
        check(1,1u,GyroWeaponState::Drawn,1);
        time+=99ms;equipped=0u;
        check(1,0xF0000001u,GyroWeaponState::Drawn,1); // unrelated bits: no scan
        time+=1ms;
        check(1,1u,GyroWeaponState::Fists,2); // equip/unequip reconciled
        equipped=0x1234u;
        check(1,2u,GyroWeaponState::Drawn,3); // changed draw bits refresh now
        check(1,0u,GyroWeaponState::Holstered,3); // immediate sheathe
        check(1,1u,GyroWeaponState::Drawn,4);
        equipped=std::nullopt;
        check(2,1u,GyroWeaponState::Unknown,5); // player identity changed
        equipped=0x1234u;
        check(2,1u,GyroWeaponState::Unknown,5);
        time+=100ms;
        check(2,1u,GyroWeaponState::Drawn,6); // transient invalid read recovers
        check(2,std::nullopt,GyroWeaponState::Unknown,6);
        check(2,1u,GyroWeaponState::Drawn,7);
        sampler.reset();
        check(2,1u,GyroWeaponState::Drawn,8); // context reset invalidates
        check(0,1u,GyroWeaponState::Unknown,8);
    }
    for(auto t:{ConnectionType::Usb,ConnectionType::Bluetooth}) {
        Rig w;w.transport=t;
        auto drawn=kEnabledGyro;drawn.activation=GyroActivationMode::WeaponDrawn;
        w.box.configure(drawn);
        assert(w.box.needsWeaponDrawnState());
        w.weapon=GyroWeaponState::Holstered;w.arm();
        assert(w.frame().reason==GyroAimReason::WeaponHolstered);
        assert(!w.rate(400,-500).moving());
        assert(!w.motion(400,-500).moving()); // L2 without a drawn weapon is not an override
        w.input.l2=0;w.weapon=GyroWeaponState::Fists;
        assert(w.frame().reason==GyroAimReason::WeaponFists);
        assert(!w.rate(400,-500).moving());
        w.weapon=GyroWeaponState::Drawn;
        assert(!w.frame().moving()); // no old motion used on draw
        assert(w.rate(400,-500).moving()); // hip-fire
        assert(w.motion(400,-500).moving()); // ADS, same automatic gate
        w.input.l2=0;assert(w.rate(400,-500).moving()); // stays active leaving ADS
        w.weapon=GyroWeaponState::Holstered;
        assert(!w.frame().moving()); // no HID report needed to neutralize
        assert(!w.rate(400,-500).moving());
        w.weapon=GyroWeaponState::Drawn;assert(!w.frame().moving());
        assert(w.rate(400,-500).moving()); // redraw
        // State failure must never preserve automatic motion.
        w.weapon=GyroWeaponState::Unknown;
        assert(!w.frame().moving() && w.frame().reason==GyroAimReason::WeaponUnknown);
        assert(!w.rate(400,-500).moving());
        w.weapon=GyroWeaponState::Drawn;assert(w.rate(400,-500).moving());
        // Toggle pauses/resumes only the automatic path; Hold is independent.
        w.box.edgeAction(t,true,true);assert(!w.frame().moving());
        assert(!w.motion(400,-500).moving());
        w.box.edgeAction(t,false,true);assert(w.rate(400,-500).moving());
        w.box.edgeAction(t,false,false);assert(!w.frame().moving());
        w.weapon=GyroWeaponState::Holstered;w.input.l2=0;(void)w.frame();
        w.weapon=GyroWeaponState::Drawn;assert(!w.rate(400,-500).moving()); // pause persists through holster/redraw
        w.box.edgeAction(t,true,true);assert(w.rate(400,-500).moving());
        w.weapon=GyroWeaponState::Holstered;assert(!w.frame().moving());
        w.box.edgeAction(t,false,true);assert(w.rate(400,-500).moving());
        w.box.edgeAction(t,false,false);assert(!w.frame().moving());
        // A blocked context cancels transient state. Automatic activation
        // can resume after a weapon draw is again observed and reports return.
        w.weapon=GyroWeaponState::Drawn;assert(w.rate(400,-500).moving());
        w.box.edgeAction(t,true,true);assert(!w.frame().moving());
        assert(!w.frame(false).moving());assert(!w.frame().moving());
        assert(w.rate(400,-500).moving());
        w.input.rightX=255;w.sample(400,-500);assert(!w.frame().moving());
        w.input.rightX=128;w.sample(400,-500);assert(!w.frame().moving());
        assert(w.rate(400,-500).moving());
        w.time+=100ms;assert(!w.frame().moving()); // report gap invalidates state
        w.box.suspend(t);assert(!w.frame().moving());assert(w.rate(400,-500).moving());
        const auto other=t==ConnectionType::Usb?ConnectionType::Bluetooth:ConnectionType::Usb;
        w.transport=other;w.weapon=GyroWeaponState::Holstered;
        assert(!w.frame().moving());assert(!w.rate(400,-500).moving());
        w.weapon=GyroWeaponState::Drawn;assert(w.rate(400,-500).moving());
        drawn.enabled=false;w.box.configure(drawn);
        assert(!w.box.needsWeaponDrawnState() && !w.rate(400,-500).moving());
        drawn.enabled=true;drawn.activation=GyroActivationMode::Aim;w.box.configure(drawn);
        assert(!w.box.needsWeaponDrawnState());w.arm();
        assert(!w.rate(400,-500).moving());assert(w.motion(400,-500).moving());
        drawn.activation=GyroActivationMode::Always;w.box.configure(drawn);
        w.weapon=GyroWeaponState::Holstered;w.arm();assert(w.rate(400,-500).moving());
    }
    assert(loadConfig("GyroActivationMode = \"WeaponDrawn\"\n").gyro.activation==GyroActivationMode::WeaponDrawn);
    assert(loadConfig("GyroActivationMode = \"Aim\"\n").gyro.activation==GyroActivationMode::Aim);
    assert(loadConfig("GyroActivationMode = \"Always\"\n").gyro.activation==GyroActivationMode::Always);
    assert(loadConfig("GyroActivationMode = \"bad\"\n").gyro.activation==GyroActivationMode::Aim);
    assert(edgeTargetCategory(*edgeParseTarget("Gyro.Toggle"))==6);
    assert(edgeBindingText(*edgeParseBinding("\"Gyro.Hold+Keyboard.Z\""))=="Gyro.Hold+Keyboard.Z");
    assert(!edgeParseBinding("\"Gyro.Hold+Native.UsePower\""));
    assert(!edgeParseTarget("Native.Toggle"));
    assert(settingsMenuTabLabels().size()==11 && settingsMenuTabLabels()[7]=="Gyro");
    unsigned gyroControls=0;
    for(auto c:settingsMenuControls()) if(c.tab==SettingsMenuTab::Gyro) ++gyroControls;
    assert(gyroControls==30);
    const auto driveConfig=loadConfig("GyroLandDriveDeadzoneDegrees = 20\nGyroLandFullDriveDegrees = 1\nGyroLandMaximumDrive = 2\n");
    assert(driveConfig.gyro.landDriveDeadzoneDegrees==12.0F && driveConfig.gyro.landFullDriveDegrees==15.0F);
    assert(driveConfig.gyro.landMaximumDrive==1.0F);
    const auto vehicleConfig=loadConfig("GyroEnabled = true\nGyroShipEnabled = false\nGyroLandVehicleEnabled = false\n");
    assert(vehicleConfig.gyro.enabled && !vehicleConfig.gyro.shipGyro && !vehicleConfig.gyro.landVehicleGyro);
    const auto tuning=loadConfig("GyroShipHorizontalSensitivity = 8.0\nGyroLandFullTurnDegrees = 10.0\nGyroLandDeadzoneDegrees = 45.0\nGyroShipMaximumSpeed = -1.0\n");
    assert(tuning.gyro.shipHorizontalSensitivity==5.0F && tuning.gyro.landFullTurnDegrees==25.0F);
    assert(tuning.gyro.landDeadzoneDegrees==20.0F && tuning.gyro.shipMaximumSpeed==0.0F);
    assert(loadConfig("\xEF\xBB\xBF" "GyroEnabled = true\n").gyro.enabled);
    assert(loadConfig("GyroHorizontalSensitivity = nan\n").gyro.horizontalSensitivity==1.0F);
    assert(loadConfig("GyroMaximumSpeed = 9\n").gyro.maximumSpeed==1.0F);
    assert(!loadConfig("[[CustomWeapons]]\nGyroEnabled = true\n").gyro.enabled);
    const auto file=std::filesystem::temp_directory_path()/("sad-gyro-config-"+std::to_string(GyroAimMailbox::Clock::now().time_since_epoch().count())+".toml");
    {std::ofstream out(file);out<<"\xEF\xBB\xBF" "GyroEnabled = true\nEdgeMappingsEnabled = true\nEdgeLeftFn = \"Gyro.Toggle\"\nEdgeRightFn = \"Gyro.Hold\"\n[[CustomWeapons]]\nGyroMaximumSpeed = 0.12 # nested untouched\n";}
    SettingsService service(file);
    assert(service.load());
    const auto mapping=service.current().edgeMappings;
    assert(service.setBool("GyroShipEnabled",false) && service.setBool("GyroLandVehicleEnabled",false));
    assert(service.setBool("GyroEnabled",true) && service.setBool("GyroInvertHorizontal",true) && service.setBool("GyroInvertVertical",true));
    assert(service.setString("GyroActivationMode","Always") && service.setString("GyroAimingSpace","Gravity"));
    assert(service.setFloat("GyroHorizontalSensitivity",2.2F) && service.setFloat("GyroVerticalSensitivity",0.8F));
    assert(service.setFloat("GyroMaximumSpeed",0.5F) && service.setFloat("GyroDeadzone",92.0F) && service.setFloat("GyroSmoothingMs",30.0F));
    assert(service.setFloat("GyroShipHorizontalSensitivity",3.2F) && service.setFloat("GyroShipVerticalSensitivity",2.5F));
    assert(service.setFloat("GyroShipMaximumSpeed",0.8F) && service.setFloat("GyroShipDeadzone",40.0F));
    assert(service.setFloat("GyroShipSmoothingMs",22.0F) && service.setBool("GyroShipInvertHorizontal",true) && service.setBool("GyroShipInvertVertical",true));
    assert(service.setFloat("GyroLandSensitivity",1.5F) && service.setFloat("GyroLandMaximumSteering",0.65F));
    assert(service.setFloat("GyroLandDeadzoneDegrees",8.0F) && service.setFloat("GyroLandFullTurnDegrees",55.0F) && service.setBool("GyroLandInvertSteering",true));
    assert(service.setFloat("GyroLandSmoothingMs",72.0F));
    assert(!service.setFloat("GyroDeadzone",std::numeric_limits<float>::quiet_NaN()));
    assert(service.setBool("GyroLandTiltDrive",false) && service.setBool("GyroLandInvertDrive",true));
    assert(service.setFloat("GyroLandDriveDeadzoneDegrees",8.5F) && service.setFloat("GyroLandFullDriveDegrees",24.0F));
    assert(service.setFloat("GyroLandMaximumDrive",0.8F));
    auto saved=service.current().gyro;
    assert(service.save() && service.reload() && service.current().gyro==saved);
    assert(service.current().edgeMappings==mapping);
    {std::ifstream in(file);std::string text((std::istreambuf_iterator<char>(in)),{});assert(text.find("GyroMaximumSpeed = 0.12 # nested untouched")!=text.npos);assert(text.find("GyroActivationMode")<text.find("[[CustomWeapons]]"));}
    assert(service.setString("GyroActivationMode","WeaponDrawn"));
    assert(service.save() && service.reload());
    assert(service.current().gyro.activation==GyroActivationMode::WeaponDrawn);
    assert(service.current().gyro.enabled && !service.current().gyro.shipGyro && !service.current().gyro.landVehicleGyro);
    assert(service.current().edgeMappings==mapping);
    service.resetGyroToDefaults();
    assert(service.current().gyro==GyroSettings{} && service.current().edgeMappings==mapping);
    assert(service.save() && service.reload() && service.current().gyro==GyroSettings{});
    assert(service.setBool("GyroEnabled",true) && service.setBool("GyroShipEnabled",false) && service.setBool("GyroLandVehicleEnabled",false));
    service.resetToDefaults();assert(service.current().gyro==GyroSettings{} && service.current().edgeMappings==mapping);
    assert(service.save() && service.reload() && service.current().gyro==GyroSettings{});
    std::filesystem::remove(file);
    std::cout<<"Phase 11 Build 5: sensitivity, inversion, cap, deadzone, smoothing, gravity projection, real Edge session, cancellation, mode, master and TOML tests PASS\n";
    std::cout<<"Phase 11 Build 7: read-only weapon-state decode and inventory cache, immediate sheathe neutral, hip-fire/ADS, Edge pause/hold, focus, transport, right-stick priority, failure and TOML persistence PASS\n";
}
