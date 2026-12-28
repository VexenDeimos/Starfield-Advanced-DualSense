from pathlib import Path
root=Path(__file__).resolve().parents[1]
def read(p): return (root/p).read_text(encoding="utf-8")
plugin=read("src/starfield/Plugin.cpp")
adapter=read("src/starfield/GameStateAdapter.cpp")
mail=read("include/StarfieldDualSense/GyroAimMailbox.h")
gate=plugin[plugin.index("const char* gyroGameplayBlockReason("):plugin.index("// B6's native condition")]
native=adapter[adapter.index("void sds::GameStateAdapter::dispatchBluetoothScannerSticksAtNativePoll"):adapter.index("void sds::GameStateAdapter::resetBluetoothPhysicalInput")]
checks={
    "block menus and foreground before vehicle authority reads": gate.index("for (const auto& name:blocked)") < gate.index("player->GetSpaceship()") and gate.index("focus-or-Alt") < gate.index("player->GetSpaceship()"),
    "ship requires live HUD, local pilot and not landed or docked": all(x in gate for x in ('if (!shipHud)', 'ship->GetSpaceshipPilot()!=player', 'ship->IsSpaceshipLanded() || ship->IsSpaceshipDocked()')),
    "land vehicle requires production identity, occupancy and camera": all(x in gate for x in ('landVehicleReconCorrelationArmed()', 'kVehicle', 'occupiedFurniture.get()', 'RE::FormType::kFURN')),
    "both vehicle modes suspend on physical KB/M": gate.count('return "vehicle-KBM"') == 2,
    "weapon observation remains on-foot only": 'context==sds::GyroControlContext::OnFoot && gyroMailbox.needsWeaponDrawnState()' in plugin,
    "USB remains on verified producer": 'gyroUsbDeviceId()' in plugin and 'dispatchUsbGyroLook(id,frame.x,frame.y,usbDirection)' in plugin,
    "USB steering and drive share a single native stick 11 event": 'frame.drive,rawX,rawY,usbDriveDirection' in plugin and 'dispatchUsbGyroStick(deviceId,11,travel.x,travel.y,previousDirection)' in adapter,
    "USB Look remains native stick 12": 'dispatchUsbGyroStick(deviceId,12,x,y,previousDirection)' in adapter,
    "USB releases held drive and drops blocked axes": 'frame.landMoving() || usbDriveDirection != 0' in plugin and 'retainStick=frame.fresh && !blocked && context==sds::GyroControlContext::LandVehicle' in plugin,
    "BT land steering and drive merge into the left stick": 'mergeGyroLandStick(state.leftX,state.leftY' in adapter and 'gyro.x, gyro.y, gyro.steering, gyro.drive' in plugin,
    "both transports use the same per-axis merge": adapter.count("mergeGyroLandStick(")==2,
    "only confirmed non-land gameplay forgets the center on a context change": 'if (index>=0 && context!=GyroControlContext::LandVehicle) forgetLandCenter();' in mail,
    "bounded acquisition only on Bluetooth auto-center": 'bluetoothAuto=transport==ConnectionType::Bluetooth && !_manualLandRecenter' in mail,
    "manual recenter is consumed after learning": 'if (_landCenter) _manualLandRecenter=false;' in mail,
    "steep BT startup is visible in the log": 'f.driveState="WAIT_LEVEL"' in mail and 'driveState=%s' in plugin,
    "recenter available in Gyro tab": 'gyroAimMailbox().recenterLandTilt();' in read("src/starfield/SettingsMenu.cpp"),
    "calibration and drive on B5 trace": 'GYRO PHASE13 B5 READY' in plugin and 'drive=%.3f pitchDeg=%.1f centerDeg=%.1f' in plugin,
    "drive state and raw accelerometer axes logged": "driveState=%s accel=%d/%d/%d" in plugin and all(f'frame.driveAccel[{i}]' in plugin for i in range(3)),
    "forward uses the same sign as physical stick up": "float y = bluetoothRawAxis(rawY, true);" in adapter and "return y >= 0.0F ? 1 : 3;" in adapter,
    "BT native-poll camera route contains no gyro substitution": 'peekBluetoothLandSteering' not in native and 'gyroSteering' not in native and 'gyroDrive' not in native and 'gyroAimMailbox' not in native,
    "runtime suppresses BT native-poll-owned vehicle stick": '(idCode == 12 &&\n                 vehicleNativePollRightStick)' in adapter,
    "land steering and tilt use independent channels": 'f.steering=landSteering(s)' in mail and 'f.drive=s.tilt.output' in mail and 'f.x=landSteering(s)' not in mail,
    "HID samples cannot renew game-facing lease": 'now-s.contextAt>kFreshness' in mail,
    "vehicle calibration independent of on-foot": all(k in mail for k in ('_settings.shipHorizontalSensitivity', '_settings.shipVerticalSensitivity','_settings.shipMaximumSpeed','_settings.landFullTurnDegrees','_settings.landMaximumSteering','_settings.landInvertSteering')),
    "context transitions stop all pending motion": 'if (s.context!=context)' in mail and 's.stop(GyroAimReason::ContextBlocked);' in mail,
    "no new game addresses in gyro vehicle clause": 'constexpr std::uintptr_t' not in gate and 'reinterpret_cast' not in gate,
}
for label, result in checks.items(): print(("PASS " if result else "FAIL ")+label)
raise SystemExit(0 if all(checks.values()) else 1)
