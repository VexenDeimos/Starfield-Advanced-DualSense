# Starfield Advanced DualSense (SAD)

[![Version](https://img.shields.io/badge/version-1.0.2-blue)](CHANGELOG.md)
[![Platform](https://img.shields.io/badge/platform-Windows-0078D4)](#requirements)
[![Controller](https://img.shields.io/badge/controller-DualSense-003087)](#requirements)
[![Language](https://img.shields.io/badge/C%2B%2B-23-00599C)](xmake.lua)
[![License](https://img.shields.io/badge/license-GPL--3.0-green)](LICENSE)

Starfield Advanced DualSense is an SFSE plugin for **Starfield on Windows**. It connects directly to a DualSense or DualSense Edge over USB or Bluetooth. Feel the trigger resistance change when you switch weapons, hear a passing pilot through the controller speaker, and use the controller's motion sensors to line up a shot.

**New in v1.0.2** · SAD now shares audio events with Deorbit and keeps landing feedback active through the longer descent.

**Features** · [Gyro aiming and vehicle controls](#gyro) · [Four programmable Edge buttons](#dualsense-edge) · [24 Starborn power shortcuts on Edge](#starborn-powers) · [Independent speaker levels](#controller-speaker) · [Automatic input switching](#switching-between-controller-and-keyboard)

[Installation](#installation) · [Upgrading](#upgrading-from-v101) · [Touchpad](#touchpad-controls) · [Custom weapons](#custom-weapons) · [Troubleshooting](#troubleshooting) · [Changelog](CHANGELOG.md)

## Requirements

- Starfield on Windows x64, a Sony DualSense or DualSense Edge, and a USB data cable or Bluetooth connection.
- [Starfield Script Extender (SFSE)](https://www.nexusmods.com/starfield/mods/106) and [Address Library for SFSE Plugins](https://www.nexusmods.com/starfield/mods/3256) compatible with your game.
- Optional [SFSE Menu Framework](https://www.nexusmods.com/starfield/mods/18201) for in-game settings. You can also configure SAD entirely in [StarfieldDualSense.toml](config/StarfieldDualSense.toml).

**Game version** · This release was tested on the Steam version of Starfield **1.16.244.0**. SAD enables Edge mappings and gyro controls only on that runtime. Standard DualSense controllers support gyro. The four extra buttons require a DualSense Edge.

## Installation

1. Install SFSE and Address Library. Install SAD using Mod Organizer 2, Vortex, or the manual paths below. With a mod manager, the `SFSE` folder goes at the mod root.
2. In Steam, open **Starfield → Properties → Controller** and select **Disable Steam Input**. Close utilities that hide the physical controller or convert it to an Xbox controller. SAD works directly without DSX, DualSenseX or reWASD.
3. Connect by USB or pair the controller in Windows. Launch Starfield through SFSE. On Bluetooth, allow the plugin to initialize at the main menu.
4. Set **Starfield → Settings → Accessibility → Adaptive Triggers** to **Off**. Leave **SAD → Triggers → Adaptive Triggers** on for SAD's effects.

```text
Starfield\Data\SFSE\Plugins\StarfieldDualSense.dll
Starfield\Data\SFSE\Plugins\StarfieldDualSense.toml
```

![Starfield Accessibility menu with Adaptive Triggers turned off](accessibility_settings.png)

For in-game controls, open **SFSE Menu Framework → Starfield Advanced DualSense → Settings**. The separate [SFSE Menu Framework compatibility patch](https://github.com/VexenDeimos/SFSE-Menu-Framework-DualSense-Compatibility) supports native DualSense navigation and the default double-press **Options** shortcut. Keep the original framework installed, enable its controller input, and set `PlayStationIcons=1` in `SFSEMenuFramework.ini` for PlayStation prompts.

## Upgrading from v1.0.1

Update `StarfieldDualSense.dll` and keep your existing TOML. Deorbit support is built in. No extra patch or configuration is needed. If you previously modified `Deorbit.dll` as a workaround, restore the original DLL from the mod author.

With Deorbit enabled, SAD detects its landing sequence and starts rumble and trigger resistance during re-entry. Both continue until touchdown. Standard landings keep their usual timing.

## Upgrading from v1.0.0

Keep your existing TOML. SAD v1.0.1 needs no new settings for companion mods or first-shot feedback. Install each compatible patch separately, alongside its original mod. Back up your configuration before saving new Edge assignments if you plan to switch back to v1.0.0.

## Upgrading from v0.9.0

Back up the **active** `StarfieldDualSense.toml` before updating. With MO2, check which mod supplies the file. Keep your existing TOML to preserve personal settings and `[[CustomWeapons]]` entries, or start with the included file and copy your custom entries to the end.

- **Edge users** · If your old file has no Edge keys, the extra buttons start unassigned. To use the four included shortcuts, choose **Edge → Restore SAD Defaults → Confirm Restore SAD Defaults**. This replaces all four Edge assignments and leaves other settings alone. Without the framework, copy the five Edge lines shown [below](#dualsense-edge).
- **Gyro** · Gyro starts off if your configuration has no gyro settings. Enable it under **Gyro → Enable Gyro** to use motion controls on foot, in ships and in land vehicles.
- **Voice and volume** · If the new keys are missing, SAD starts radio at your previous shared voice setting and custom weapons at your previous weapon volume. You can now adjust them separately.
- **Manual configuration** · Place global keys above the first `[[CustomWeapons]]` block. Edit an existing key in place. Duplicate or invalid Edge entries can disable an assignment.

## Gyro

To use motion controls with the included TOML, turn on **Gyro → Enable Gyro**. Hold the controller comfortably with the face buttons up. Hold **L2** and turn the controller left or right to aim horizontally. Tilt the front edge up or down to adjust elevation. Use the right stick for a broad turn, then ease off the stick and use motion for the last few degrees. This also works at full scope zoom.

### On-foot controls

| Setting | Shipped value | How to tune it |
| --- | --- | --- |
| Enable Gyro | Off | Master switch for on-foot, ship, rover and Edge gyro controls. |
| Activation Mode | While Aiming (L2) | Hold physical L2, choose **Always On** for continuous on-foot aiming, or **Weapon Drawn** for hip fire and aiming with a ranged or melee weapon in hand. |
| Horizontal Sensitivity | 1.0 | Raise it to turn farther left or right with the same motion. |
| Vertical Sensitivity | 1.0 | Adjust pitch without changing the horizontal response. |
| Maximum Speed | 1.0 | Allow full look-stick travel. Lower it for a slower top speed. |
| Deadzone | 65 | Raise it if the view drifts at rest. Lower it to pick up smaller movements. |
| Smoothing (ms) | 18 | Raise it to reduce jitter. Lower it for quicker response. Zero turns smoothing off. |
| Invert Horizontal | Off | Reverse left and right. |
| Invert Vertical | Off | Reverse up and down. |
| Aiming Space | Controller-relative | Use the controller's own axes. **Gravity-relative** keeps horizontal aiming aligned with the world when you angle the controller. |

Manual values for `GyroActivationMode` are `"Aim"`, `"Always"` and `"WeaponDrawn"`. For `GyroAimingSpace`, use `"Controller"` or `"Gravity"`.

**Reset Gyro to SAD Defaults** restores and saves all three gyro profiles. It turns off **Enable Gyro**, selects **While Aiming (L2)** and leaves **Ship Gyro** and **Land Vehicle Gyro** checked. Edge assignments and other settings stay unchanged.

### Ships and land vehicles

The included TOML selects both vehicle profiles. They stay inactive until you turn on **Enable Gyro**. You can then turn either profile off independently. The on-foot activation mode only affects aiming on foot.

- **Ship Gyro** controls pitch and yaw in flight. Horizontal and vertical sensitivity both start at 2.0. Adjust the ship's maximum speed, deadzone, smoothing and axis inversion separately from on-foot aiming.
- **Land Vehicle Gyro** steers the REV-8. Hold the controller upright like a steering wheel, with the buttons facing you and both grips level. Center the left stick and hold still for half a second, then turn to steer. The right stick still controls the camera.
- **Land Tilt Drive** starts on within the land profile. Tilt the top edge **away from you** to drive forward, return to neutral to coast, and tilt **toward you** to reverse. Turn off Land Tilt Drive to keep motion steering and use the stick for forward and reverse.
- **Left stick override** · Moving the left stick takes priority on that axis. Release it and tilt back through neutral to resume motion input. For a steep grip, select **Recenter Land Tilt**, return to the rover and hold still with the stick centered for half a second.

A smaller **Land Full Turn Angle** or **Land Full Drive Angle** reaches full input with less tilt. Increase the corresponding deadzone if the rover turns or creeps at rest.

## DualSense Edge

In **Edge**, check **Enable Edge Button Mapping**, choose an **Edit button**, then set each target's category and action. Select **Apply and Save All** to activate the assignments. **Discard All Edits** returns to the saved bindings. **Clear All Assignments** asks for confirmation and disables mapping.

| Button | Included action | TOML value |
| --- | --- | --- |
| Left Fn | Open Inventory | `Native.Inventory` |
| Right Fn | Open Map | `Native.Map` |
| Left Back | Cross | `Controller.Cross` |
| Right Back | Square | `Controller.Square` |

```toml
EdgeMappingsEnabled = true
EdgeLeftFn = "Native.Inventory"
EdgeRightFn = "Native.Map"
EdgeLeftBack = "Controller.Cross"
EdgeRightBack = "Controller.Square"
```

Each button accepts up to three distinct simultaneous targets. Combine controller, keyboard and mouse inputs with up to **one** action from **Native Starfield**, **Powers** or **Gyro**. For example, `Controller.L1+Controller.R1` presses both shoulders together. Use only one D-pad direction per binding. Alt and Windows keys are reserved. Choose **None** to leave a button unassigned.

### Companion mods

On a **DualSense Edge**, open **Edge**, choose a rear or Fn button and select the installed companion’s category. Pick an action and use **Apply and Save All**. Assign each companion action only once. SAD preserves saved assignments when a companion is missing. They stay inactive until the companion returns.

- **Spacetime compatibility v1.0.1** uses Mute by default. With that default, the light follows Bullet Time. Assigning Toggle Bullet Time to an Edge button replaces the shortcut and keeps the light off. Remove the assignment to restore Mute.
- **SHiFT compatibility v1.1.0** adds five choices for Combat Reimagined. Start aiming in third person for shoulder-to-scope switching. On Combat Reimagined 1.1.4, inspection, Arsenal and Quick Tuner can also temporarily release trigger resistance on both standard DualSense and Edge controllers.

Developers can register [companion actions and indicators](docs/CompanionAPI.md) and request [temporary trigger suppression](docs/TriggerSuppressionAPI.md) independently.

### Starborn powers

The individual power shortcuts are available only in the **Edge** tab on **DualSense Edge** controllers.

> **Equip a Starborn power in Starfield's Powers menu first.** The assigned power must also be learned. You can keep a different power equipped.

For example, equip **Personal Atmosphere** and assign **Void Form** to Right Back under **Powers**. Apply the change. Press and release Right Back to cast Void Form. **L1 + R1** still casts Personal Atmosphere.

| Assignment | Result |
| --- | --- |
| `Native.Powers` | Opens the Powers menu. |
| `Native.UsePower` | Activates whichever power you currently have equipped. |
| `Power.VoidForm` | Casts this specific power without changing your equipped selection. Choose from all 24 base-game powers. |

Individual powers use the learned rank and normal energy cost. Insufficient energy gives the game's warning sound and blinking meter. Holding a button does not repeat the cast. When mapped power presses overlap, the first takes priority. Release the buttons before making another request. In the Data Menu, a mapped power can restore PlayStation prompts without casting.

<details>
<summary>All 24 power names for manual TOML assignments</summary>

Use the exact capitalization shown. For example, set `EdgeRightBack = "Power.GravityDash"` in place of the existing Right Back line.

| A–L | M–V |
| --- | --- |
| `Power.AlienReanimation` | `Power.MoonForm` |
| `Power.AntiGravityField` | `Power.ParallelSelf` |
| `Power.CreateVacuum` | `Power.ParticleBeam` |
| `Power.CreatorsPeace` | `Power.PersonalAtmosphere` |
| `Power.Earthbound` | `Power.PhasedTime` |
| `Power.ElementalPull` | `Power.Precognition` |
| `Power.EternalHarvest` | `Power.ReactiveShield` |
| `Power.GravityDash` | `Power.SenseStarStuff` |
| `Power.GravityWave` | `Power.SolarFlare` |
| `Power.GravityWell` | `Power.SunlessSpace` |
| `Power.InnerDemon` | `Power.Supernova` |
| `Power.LifeForced` | `Power.VoidForm` |

</details>

### Gyro shortcuts

- **Gyro Toggle** (`Gyro.Toggle`) lets you aim continuously in **While Aiming**. Tap again to return to L2-only aiming. Holding L2 still activates gyro in that mode. In **Always On**, **Weapon Drawn** and enabled vehicle profiles, Toggle pauses or resumes gyro.
- **Gyro Hold** (`Gyro.Hold`) enables gyro while held, including during a temporary pause. Release it to return to the selected mode. Both shortcuts respect **Enable Gyro**.

If you open a menu, switch windows or reconnect, release held controls and press again when you return to gameplay.

## Switching between controller and keyboard

With automatic switching enabled, you can go straight from the mouse to R2. SAD keeps the speaker ready while muted so the first confirmed shot can play its sound and recoil without a separate stick movement. Manual speaker, haptic and trigger settings still take priority.

Three independent settings start **on**. A physical keyboard key or mouse action temporarily silences the enabled feedback or releases trigger resistance. A controller button or deliberate stick movement restores it when Starfield has focus. A keyboard shortcut assigned to an Edge button counts as controller input.

| Tab | Setting | TOML key |
| --- | --- | --- |
| Speaker | Auto Mute on KB/M | `SpeakerAutoMuteKeyboardMouse` |
| Haptics | Auto Mute on KB/M | `HapticsAutoMuteKeyboardMouse` |
| Triggers | Auto Disable on KB/M | `TriggersAutoDisableKeyboardMouse` |

## Controller speaker

Use **Slate Output** for recorded slates and **Radio / Comms Output** for supported calls, scans and hails. You can also hear passing ship chatter while piloting in space. You can listen to slates on your headset while keeping radio calls on the controller.

| Output | Where you hear the voice |
| --- | --- |
| Normal Speakers | Starfield's usual audio device, including headphones. Other controller effects stay available. |
| Controller Only | The controller speaker for supported playback. The supplied TOML selects this for both voice categories. |
| Both | The normal game output and the controller speaker. |

With automatic muting enabled, switching inputs during **Controller Only** lets the current voice clip finish on its original device. The next clip follows the active input. With **Both**, keyboard or mouse input mutes the controller copy immediately. Turning **Controller Speaker** off silences the controller and sends new voice lines to the game's audio device. Your two output choices are preserved.

**Speaker Volume** is the master level. Each of the eleven category sliders scales only the controller's copy. At zero, **Controller Only** is silent. To hear that voice through the game, choose **Normal Speakers**.

| Category | TOML volume key | Shipped level |
| --- | --- | ---: |
| Slates | `SpeakerSlateVolume` | 1.0 |
| Radio / Comms | `SpeakerRadioVolume` | 1.0 |
| Ship Effects | `SpeakerShipSystemsVolume` | 1.0 |
| Scanner | `SpeakerScannerUIVolume` | 1.0 |
| Menu | `SpeakerMenuSoundsVolume` | 1.0 |
| Weapons | `SpeakerWeaponsVolume` | 1.0 |
| Custom weapons | `SpeakerCustomWeaponsVolume` | 1.0 |
| Digipick | `SpeakerDigipickVolume` | 1.0 |
| Crafting | `SpeakerCraftingVolume` | 1.0 |
| Land vehicles | `SpeakerLandVehicleVolume` | 0.7 |
| Boostpack | `SpeakerBoostpackVolume` | 1.0 |

- **Ship Effects** controls supported player ship weapon sounds, including the Horizon cannon and lasers. Turning it off leaves radio calls and passing chatter available.
- **Weapon Speaker Audio** enables both standard and custom weapon playback. To hear only mapped weapons, leave that switch and **Custom Weapon Speaker Audio** on, set **Weapon Speaker Volume** to zero and raise **Custom Weapon Volume**. Re-equip the weapon after changing its mapping or toggle.
- **Voice Language** follows the game on Auto. English, French, German, Spanish and Japanese are supported. Auto falls back to English when the game language cannot be resolved. A manual override needs the corresponding game voice archives.
- **Manual voice settings** use `SpeakerComms = false` for slates on normal speakers. For controller playback set it to `true` and choose `SpeakerOutputMode = "ControllerOnly"` or `"Both"`. The separate `RadioOutput` accepts `"NormalSpeakers"`, `"ControllerOnly"` and `"Both"`.

SAD reads sounds from installed game content. USB speaker volume also depends on the DualSense audio device level in Windows. It prepares menu sounds first, followed by other interface, boostpack, vehicle and weapon sounds. If the optional Deimog Creation is installed, supported engine, boost and rocket sounds use its own assets.

## Adaptive triggers and haptics

USB uses the DualSense four-channel audio path for detailed haptics. Bluetooth uses wireless vibration for supported events. SAD selects USB WASAPI or Bluetooth Opus over HID for the controller speaker automatically.

| Tab | Controls |
| --- | --- |
| Haptics | **Haptic Feedback** and **Haptic Strength** control gameplay feedback. Start at 1.0. Values up to 3.0 increase intensity. **Bluetooth Haptic Strength** scales wireless vibration separately. |
| Weapons | **Weapon Haptics** controls firing and reload vibration on foot. Each of the 13 families has a switch and a 0.0–3.0 multiplier. The Cutter and Arc Welder are under Sustained Energy. |
| Triggers | **Adaptive Triggers** and **Trigger Strength** control resistance independently of grip vibration. |
| Music | Optional soundtrack vibration sits underneath gameplay effects. The distributed TOML starts with music haptics off. |

**On foot** · L2 has a weapon-specific initial snap and sustained resistance. Melee and the Cutter use smooth resistance. Supported reloads release L2 and restore it when the animation ends. Reload feedback depends on the animation and audio events a weapon sends. Boostpack thrust and landing impacts have separate feedback.

**Ships** · The two triggers react independently to their assigned weapons. If SAD hasn't identified a weapon, fire each group separately once. In **Haptics → Ship Engine Haptics**, choose when to feel the engines. These modes leave ship weapon effects, takeoff, landing and touchdown active.

| Mode | TOML value for `ShipEngineHapticsMode` | When it vibrates |
| --- | --- | --- |
| Continuous | `"Continuous"` | Normal flight and boost. This is the default. |
| Accelerating Only | `"AcceleratingOnly"` | Gaining speed under thrust or boosting. |
| Boost Only | `"BoostOnly"` | Boosting. |
| Off | `"Off"` | Engine rumble is off. |

**Land vehicles** · Supported vehicles have driving vibration, L2 resistance, mounted-weapon recoil, boost feedback and touchdown impacts. Boosting again during a REV-8 descent postpones the landing impact until touchdown.

**Digipicks** · Hold the left stick to repeat rotation more slowly than the D-pad. Nudge the right stick or use L1/R1 to change patterns. Rotation, selection, insertion and completion have distinct feedback.

## Touchpad controls

Open **Features** to change the six SAD shortcuts. The left touchpad click retains Starfield's native point-of-view control.

| Input | Included action | TOML key |
| --- | --- | --- |
| Swipe up | Inventory | `SwipeUpAction` |
| Swipe down | Missions | `SwipeDownAction` |
| Swipe left | Powers | `SwipeLeftAction` |
| Swipe right | Skills | `SwipeRightAction` |
| Press the right side of the touchpad | Map | `RightTouchpadPressAction` |
| Create | Photo Mode | `CreateButtonAction` |

Each shortcut can use any of the six actions above, open the Data Menu, toggle POV or be disabled. Before powers unlock, the Powers shortcut can open the Data Menu. Turning **Touchpad** off disables the six shortcuts and keeps their assignments. **Reset Touchpad Bindings to SAD Defaults** restores just those six bindings. Disabling Create here does not make it available in Starfield's controls menu.

## Custom weapons

Use one `[[CustomWeapons]]` block per weapon at the end of the TOML. Replace the sample EditorID with the weapon's internal `EDID` from Creation Kit or xEdit. A display name or numeric FormID will not match.

```toml
[[CustomWeapons]]
EditorID = "MyModdedRifleEditorID"
ControllerFeedbackProfile = "Microgun"
L2TriggerProfile = "Medium"
SpeakerAudioProfile = "Maelstrom"
HandlingSpeakerAudioProfile = "Maelstrom"
ReloadHapticsProfile = "Eon"
```

All five profile fields are optional. `ControllerFeedbackProfile` chooses R2 and firing haptics and supplies the inherited L2 profile. An explicit `L2TriggerProfile` can also stand alone. Firing audio and handling audio have separate profiles. Reload vibration follows the borrowed weapon's family controls. A modded weapon must emit compatible game events for the relevant effects to work.

| L2 profile | Feel |
| --- | --- |
| `None` | Free travel |
| `Light` | A short snap with light resistance |
| `Medium` or `Heavy` | Initial snap and sustained resistance. These share their current tuning. |
| `Extreme` | Stronger snap, as on the Microgun |
| `Melee` | Smooth medium resistance |
| `ContinuousHeavy` | Smooth heavier resistance, as on the Cutter |

`CustomWeaponsEnabled`, `CustomWeaponAdaptiveTriggersEnabled` and `CustomWeaponSpeakerAudioEnabled` control vibration, triggers and sound separately. Their parent controls must be enabled too. See the [custom weapon guide](https://www.nexusmods.com/starfield/articles/1142) for profile names and examples.

## Lightbar and battery indicators

The main menu cycles white → blue → white. During gameplay, the lightbar shows player health on foot and in the REV-8, and ship health while piloting. Blue means above 50%, orange means 25–50%, and red means below 25%. Takeoff pulses blue and cyan, landing pulses amber and touchdown flashes white.

The five white LEDs below the touchpad show remaining charge on USB and Bluetooth. Each LED represents a 20% band, from one LED at 0–20% to five at 81–100%. Turning **Lightbar** off leaves the battery display available.

## Configuration and reconnects

Most controls save when you change them. Sliders save when you finish dragging. **Apply and Save All** commits Edge edits. **Reload from TOML** reads the active file and discards unsaved Edge edits. Back up the file before a global reset.

- **Reset to Defaults** retains saved Edge assignments. Built-in defaults can differ from the distributed file. For example, reset selects **Both** for voices and enables music haptics. To recover the exact shipped configuration, restore a clean copy of the supplied TOML.
- **General → Operating Mode** defaults to **Full**. Set `OperatingMode = "ReconnectFixOnly"` and restart for passive reconnect repair alone. This mode omits SAD's gameplay controls and feedback.
- **Features** includes **Bluetooth Power Off on Exit** and **Bluetooth Idle Timeout**. The supplied file enables both with a 15-minute idle timeout. Press PS to reconnect. USB power is unaffected.
- **Diagnostics → Keep Log History** takes effect at the next launch and is independent of **Debug Logging**. Both ship off. Normally SAD overwrites the current log and leaves existing numbered backups alone. History keeps up to ten previous sessions.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Missing PlayStation prompts or controller input | Disable Steam Input for Starfield and close controller wrappers. Check the active mod profile, SFSE version and Address Library. For Bluetooth, wait for SAD to initialize. |
| Feedback stops after using the keyboard or switching windows | Bring Starfield to the foreground and move a stick. Check the three automatic feedback switches if you use mixed input. |
| USB repeatedly reconnects under Proton | SAD automatically handles the one-byte difference some Wine versions report for successful USB writes. If the problem continues, include your Proton version and the log in [issue #2](https://github.com/VexenDeimos/Starfield-Advanced-DualSense/issues/2). |
| Edge buttons do nothing | Confirm Starfield 1.16.244.0, Full mode, Enable Edge Button Mapping and saved assignments. See [upgrading](#upgrading-from-v090) if you kept an older TOML. |
| A mapped power does nothing | Equip any power first, verify the assigned one is learned, and check your available energy. Release the button and try again in gameplay. |
| No motion while aiming | Enable gyro, return to gameplay, release L2 and pull it again. Check the activation mode and whether Gyro Toggle paused it. |
| A slate or radio call is silent | Check its output, category volume, master volume and voice language. On USB also check the DualSense audio device's Windows volume. |
| A controller effect is missing | Compare USB and Bluetooth with the same action. For an Edge vibration dropout, record whether it follows a reload, focus change or reconnect. Earlier intermittent reports have no single confirmed cause. |

For a bug report, include the game version, controller model, connection type and shortest steps that reproduce it. Close Starfield and attach the log from `Documents\My Games\Starfield\SFSE\Logs\StarfieldDualSense.log` before the next launch.

## Building from source

For developers, use Windows x64, Git, Visual Studio with the MSVC C++23 tools, PowerShell 7 and XMake 3.0.0 or newer. Run the bootstrap scripts in the repository root. If XMake is missing and winget is available, use `-InstallXMake` with the first command.

```powershell
.\scripts\bootstrap.ps1
.\scripts\bootstrap-vorbis-deps.ps1
.\scripts\build.ps1
```

The bootstrap scripts prepare CommonLibSF and the pinned Vorbis decoder inputs. The regular build helper supports `-Install` for development. The v1.0.2 release helper, `Build_SAD_v1.0.2_Release.ps1`, runs the release tests, checks the Windows and SFSE versions and verifies the compiled About label. It saves the Windows x64 Release DLL, stock TOML and checksum manifest under `dist\SAD_v1.0.2_RC2`. Its `-VerifyOnly` option checks a saved candidate without building. Add `-InstalledDll` with a path to compare a deployed copy.

The project keeps implementation in `src/`, headers in `include/`, configuration in `config/`, build helpers in `scripts/` and regression coverage in `tests/`. See [CHANGELOG.md](CHANGELOG.md) for release history.

## Credits and license

Thanks to [CUZZINCHIZZY](https://next.nexusmods.com/profile/CUZZINCHIZZY) for identifying and testing the DualSense Edge USB report-size fix, [vadimtrifonov](https://github.com/vadimtrifonov) for the controller I/O cleanup contribution, and everyone who tested the mod and reported issues.

SAD uses the [GNU General Public License v3.0](LICENSE). Starfield and related names are trademarks of Bethesda Softworks / ZeniMax Media. DualSense and PlayStation are trademarks of Sony Interactive Entertainment. This fan project is independent of Bethesda, ZeniMax, Sony and PlayStation.
