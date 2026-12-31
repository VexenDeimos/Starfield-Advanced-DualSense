#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

namespace sds {
enum class GyroActivationMode { Aim, Always, WeaponDrawn };
enum class GyroAimingSpace { Controller, Gravity };
struct GyroSettings {
    bool enabled{false};
    GyroActivationMode activation{GyroActivationMode::Aim};
    float horizontalSensitivity{1.0F};
    float verticalSensitivity{1.0F};
    float maximumSpeed{1.0F};
    float deadzone{65.0F}; // raw sensor counts
    float smoothingMs{18.0F};
    bool invertHorizontal{false};
    bool invertVertical{false};
    GyroAimingSpace aimingSpace{GyroAimingSpace::Controller};
    // Both vehicle profiles are selected but inactive until the master switch is on.
    bool shipGyro{true};
    bool landVehicleGyro{true};
    float shipHorizontalSensitivity{2.0F};
    float shipVerticalSensitivity{2.0F};
    float shipMaximumSpeed{1.0F};
    float shipDeadzone{65.0F};
    float shipSmoothingMs{18.0F};
    bool shipInvertHorizontal{false};
    bool shipInvertVertical{false};
    float landSensitivity{1.0F};
    float landMaximumSteering{1.0F};
    float landDeadzoneDegrees{5.0F};
    float landFullTurnDegrees{30.0F};
    float landSmoothingMs{50.0F};
    bool landInvertSteering{false};
    bool landTiltDrive{true};
    float landDriveDeadzoneDegrees{6.0F};
    float landFullDriveDegrees{22.0F};
    float landMaximumDrive{1.0F};
    bool landInvertDrive{false};
    friend constexpr bool operator==(const GyroSettings&, const GyroSettings&) = default;
};
inline constexpr std::string_view gyroActivationValue(GyroActivationMode v) noexcept {
    switch(v) {
    case GyroActivationMode::Always: return "Always";
    case GyroActivationMode::WeaponDrawn: return "WeaponDrawn";
    default: return "Aim";
    }
}
inline constexpr std::string_view gyroAimingSpaceValue(GyroAimingSpace v) noexcept {
    return v == GyroAimingSpace::Gravity ? "Gravity" : "Controller";
}
inline bool setGyroString(GyroSettings& settings, std::string_view key, std::string_view value) noexcept {
    if (value.size()>=2 && ((value.front()=='"' && value.back()=='"') || (value.front()=='\'' && value.back()=='\'')))
        value=value.substr(1,value.size()-2);
    if (key=="GyroActivationMode") {
        if(value=="Aim") settings.activation=GyroActivationMode::Aim;
        else if(value=="Always") settings.activation=GyroActivationMode::Always;
        else if(value=="WeaponDrawn") settings.activation=GyroActivationMode::WeaponDrawn;
        else return false;
        return true;
    }
    if (key=="GyroAimingSpace") {
        if(value=="Controller") settings.aimingSpace=GyroAimingSpace::Controller;
        else if(value=="Gravity") settings.aimingSpace=GyroAimingSpace::Gravity;
        else return false;
        return true;
    }
    return false;
}
inline bool setGyroFloat(GyroSettings& settings, std::string_view key, float value) noexcept {
    if(!std::isfinite(value)) return false;
    if(key=="GyroHorizontalSensitivity") settings.horizontalSensitivity=std::clamp(value,0.0F,5.0F);
    else if(key=="GyroVerticalSensitivity") settings.verticalSensitivity=std::clamp(value,0.0F,5.0F);
    else if(key=="GyroMaximumSpeed") settings.maximumSpeed=std::clamp(value,0.0F,1.0F);
    else if(key=="GyroDeadzone") settings.deadzone=std::clamp(value,0.0F,300.0F);
    else if(key=="GyroSmoothingMs") settings.smoothingMs=std::clamp(value,0.0F,150.0F);
    else if(key=="GyroShipHorizontalSensitivity") settings.shipHorizontalSensitivity=std::clamp(value,0.0F,5.0F);
    else if(key=="GyroShipVerticalSensitivity") settings.shipVerticalSensitivity=std::clamp(value,0.0F,5.0F);
    else if(key=="GyroShipMaximumSpeed") settings.shipMaximumSpeed=std::clamp(value,0.0F,1.0F);
    else if(key=="GyroShipDeadzone") settings.shipDeadzone=std::clamp(value,0.0F,300.0F);
    else if(key=="GyroShipSmoothingMs") settings.shipSmoothingMs=std::clamp(value,0.0F,150.0F);
    else if(key=="GyroLandSensitivity") settings.landSensitivity=std::clamp(value,0.0F,5.0F);
    else if(key=="GyroLandMaximumSteering") settings.landMaximumSteering=std::clamp(value,0.0F,1.0F);
    else if(key=="GyroLandDeadzoneDegrees") settings.landDeadzoneDegrees=std::clamp(value,0.0F,20.0F);
    else if(key=="GyroLandFullTurnDegrees") settings.landFullTurnDegrees=std::clamp(value,25.0F,75.0F);
    else if(key=="GyroLandSmoothingMs") settings.landSmoothingMs=std::clamp(value,0.0F,150.0F);
    else if(key=="GyroLandDriveDeadzoneDegrees") settings.landDriveDeadzoneDegrees=std::clamp(value,2.0F,12.0F);
    else if(key=="GyroLandFullDriveDegrees") settings.landFullDriveDegrees=std::clamp(value,15.0F,40.0F);
    else if(key=="GyroLandMaximumDrive") settings.landMaximumDrive=std::clamp(value,0.0F,1.0F);
    else return false;
    return true;
}
inline bool setGyroBool(GyroSettings& settings, std::string_view key, bool value) noexcept {
    if(key=="GyroEnabled") settings.enabled=value;
    else if(key=="GyroInvertHorizontal") settings.invertHorizontal=value;
    else if(key=="GyroInvertVertical") settings.invertVertical=value;
    else if(key=="GyroShipEnabled") settings.shipGyro=value;
    else if(key=="GyroLandVehicleEnabled") settings.landVehicleGyro=value;
    else if(key=="GyroShipInvertHorizontal") settings.shipInvertHorizontal=value;
    else if(key=="GyroShipInvertVertical") settings.shipInvertVertical=value;
    else if(key=="GyroLandInvertSteering") settings.landInvertSteering=value;
    else if(key=="GyroLandTiltDrive") settings.landTiltDrive=value;
    else if(key=="GyroLandInvertDrive") settings.landInvertDrive=value;
    else return false;
    return true;
}
}
