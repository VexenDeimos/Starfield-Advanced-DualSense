# SAD companion actions, API v1

SAD owns the Edge menu, saved assignments, input handling and controller output. Each compatible plugin supplies its own actions. SAD has no dependency on any of those plugins. The published SAD v1.0.0 DLL predates this interface.

The companion interface was introduced in SAD v1.0.1. Build from a configured checkout with `.\Build_SAD_v1.0.2_Release.ps1` in PowerShell 7. It runs the release tests, verifies the plugin version and checks the API names. The staged DLL and default TOML are in `dist\SAD_v1.0.2_RC2\SFSE\Plugins`.

For local testing in MO2, override the DLL separately and keep a backup of your active TOML. Versions before v1.0.1 cannot interpret new companion assignments. Restore your original configuration if you roll back.

## Registering actions

On the game thread after SFSE has loaded all plugins, use GetModuleHandleW for StarfieldDualSense.dll and GetProcAddress for the functions below. Do not load another copy of SAD. Register only after confirming the target mod is present and compatible. Never register the original mod's DLL or change its files.

~~~cpp
extern "C" {
    uint32_t SAD_RegisterEdgeActionV1(const char* id, const char* modName, const char* actionName);
    uint32_t SAD_IsEdgeActionMappedV1(const char* id);
    uint32_t SAD_TakeEdgeActionV1(const char* id);
    const char* SAD_CompanionGameplayBlockV1();
    void SAD_SetCompanionMuteLedV1(unsigned mode);
}
~~~

All entries use the native Windows x64 ABI. Resolve the first three as a set. If any are absent, keep the plugin’s usual shortcut. A missing gameplay check or indicator function should only disable the corresponding optional service. Treat each exported function as optional at load time. For each action, register a unique stable ID made of two nonempty ASCII identifiers separated by one dot. Letters, digits, underscores and hyphens are accepted. The ID may be up to 96 bytes. Both displayed names are limited to 64 bytes each. Use the same provider prefix and displayed mod name for all actions of one mod. Use a distinct action label for each function.

For example, registering `Sample.ToggleFocus`, `Sample`, `Toggle Focus` adds **Sample → Toggle Focus**. Registration returns 1 on success. The TOML token is `Mod.Sample.ToggleFocus`. SAD copies names into its registry, which accepts 128 action IDs per game session. Saved names survive the provider loading later. Only active providers appear as new choices.

## One-shot actions

1. Each frame, consume each registered action once using Take, including during menus and shortcut capture. A return value of 1 represents a press. Release and hold never repeat a press. A request expires after 150 ms. Never defer a refused press.
2. Query IsMapped to select the owner of the shortcut. An applied Edge mapping returns 1 when the Edge transport and mapping runtime are active. Suppress the local shortcut while it owns the action. Cancel a held shortcut on a change of owner and require a fresh press. SAD refuses duplicate Edge assignments.
3. A gameplay action can query CompanionGameplayBlock on the game thread. A null return means the game HUD is eligible. A non-null return points to a diagnostic string owned by SAD. The companion must apply its own focus, menu and game restrictions. An action expressly intended for menus can use a different policy.
4. Deliver one accepted request through the target mod's normal action path. Keep the original keyboard control intact. SAD never calls into a companion from a HID worker.

The optional indicator function is for **one** active indicator owner. Send 1 for off or 2 for steady on once per frame from the actual game state. Send 0 once to release. Requests expire after two seconds without renewal. To keep the light dark when an Edge assignment replaces Mute, continue publishing 1 while that assignment is active. Sending 0 hands control back to the game, which can turn the lamp on again. Release control when indicator management is disabled. A companion without a Mute shortcut should leave this function alone. The controller's microphone state remains under normal platform control. Other input patches need only the registration and dispatch functions.

## USB indicator behavior

When a native game USB report already contains a Mute indicator command, SAD supplies the current companion light value in that report while the request is active. The microphone and audio control bytes stay intact. With no request, the game retains normal mic indicator control.

The USB log includes `usbIndicator`, `original`, `outgoing` and `audioMuteControl` in sampled native reports. These fields show the outgoing request. Recheck the indicator when changing output ownership.


## Optional held actions

A plugin that reads controller state can register an action with the same Edge menu and saved IDs. Resolve both functions from the loaded SAD module. Keep the normal controller path if either is missing.

~~~cpp
extern "C" {
    uint32_t SAD_RegisterEdgePadActionV1(const char* id, const char* modName,
                                        const char* actionName, uint32_t mask);
    uint32_t SAD_PollEdgePadActionsV1(const char* provider, uint32_t transport);
}
~~~

Register each action once with a single distinct bit per provider. Repeated identical registrations succeed. Labels and IDs follow the rules above. An ID cannot use both dispatch methods.

| Bit | Delivery |
| --- | --- |
| 1, 2, 4, 8 | Up, Down, Left, Right, respectively. Both the provider and the game's controller input receive the direction for native Favorites processing. |
| 16 through 31 by index, e.g. 0x10000 | Private to the provider. No corresponding controller button goes to the game. |

For example, register `Example.Inspect` with mask 1. Call `SAD_PollEdgePadActionsV1("Example", transport)` on every verified input poll, including while idle. Use 1 for USB, 2 for Bluetooth and 0 on loss of the device or takeover by another input source. The returned mask includes all currently held actions for that provider. These actions have no queued presses. Short directional taps can reach Favorites, so reserve these masks for mods that use the native directional controls.

A fresh press on a registered action can restore PlayStation prompts in safe menus, even when gameplay is blocked. The menu receives no directional or private action. Close the menu and release the button before pressing again.

A valid poll enables delivery for 200 ms. A reader that stops polling loses its holds and must wait for a new press. Polling can run on the controller worker. The game thread supplies the on-foot gameplay and menu checks. Physical D-pad input and ordinary mapped directions take priority. Only one companion direction can be active at a time. A cancelled or conflicting hold never resumes on its own.

[Adaptive trigger suppression](TriggerSuppressionAPI.md) is an independent service. Clients should renew requests only while their own active state requires it.
