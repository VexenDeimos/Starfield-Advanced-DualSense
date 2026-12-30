# Adaptive trigger suppression API V1

SAD v1.0.1 includes both the [Edge action and indicator
API](CompanionAPI.md) and the trigger suppression API. A client can use either
one independently. The controller log says `SAD trigger API V1 available`.
The trigger API has no TOML settings.

Build SAD from its source root with `.\Build_SAD_v1.0.1_Release.ps1` in PowerShell 7.
For testing, use `dist\SAD_v1.0.1_RC1\SFSE\Plugins\StarfieldDualSense.dll`
as a separate override of the existing SAD DLL. Disable that override to
return to the previous version. The original v1.0.0 release lacks this API.

## Client contract

The API is optional for SFSE clients. Use GetModuleHandleW on the resident
StarfieldDualSense.dll after normal plugin startup. Look up the two C exports
by name, once per game session. No import library, new plugin order, external
callbacks, or shared allocator is required. A missing function or zero token
means the feature is unavailable. Continue with normal input handling.

| C export | Arguments | Unsigned 32-bit result |
| --- | --- | --- |
| SAD_AcquireTriggerClientV1 | None | One of 32 session tokens, or 0 when full |
| SAD_SetTriggerSuppressionV1 | uint32_t token, uint32_t mask, uint32_t ttlMs | 1 accepted, 0 invalid |

Acquire once per client and keep the token for the process lifetime. One
client can combine its own menu states before calling the API. Tokens
coordinate trusted plugins and provide no access control.
Keep calls for each token serialized. Different clients may call concurrently.

* Mask 1 releases L2. Mask 2 releases R2. Mask 3 releases both.
* Give a nonzero mask a lifetime between 1 and 2000 milliseconds. Renew well
  before expiry while the relevant state remains active. Each call replaces
  only that token's previous request. Use mask 0 and lifetime 0 to clear it.
* A rejected request leaves any prior deadline in place. A caller that stops
  updating will lose suppression automatically. Tokens stay allocated.
* The worker combines the masks of all unexpired clients. It applies the
  result after its existing settings and device rules. Releasing the last
  request lets the current weapon, menu and input policy determine resistance.
  Call success only confirms acceptance of the request. Output happens on the
  normal worker pass and may be delayed while a controller is disconnected.
* This API only suppresses trigger effects. It cannot enable disabled effects,
  change input, modify settings, select weapons, or mute rumble and audio.
  The lightbar, player LEDs and companion Mute light continue to update.

## Example for an existing periodic update

Resolve once and store all three variables for the session. The public header
contains only the ABI types, constants and export names.

```cpp
#include <Windows.h>
#include <StarfieldDualSense/TriggerSuppressionAPI.h>
using namespace sds::trigger_api;
const auto module = GetModuleHandleW(L"StarfieldDualSense.dll");
const auto acquire = module ? reinterpret_cast<Acquire>(GetProcAddress(module, acquireName)) : nullptr;
const auto set = module ? reinterpret_cast<Set>(GetProcAddress(module, setName)) : nullptr;
const Token id = acquire && set ? acquire() : 0;
```

When your menu opens and about every 125 ms while active, call
`if (id) set(id, both, 600);`. When it closes, call
`if (id) set(id, 0, 0);`. No other controller output is needed.

## Validation

Run the sds-trigger-suppression-v1-tests target for independent clients,
expiry, refused requests, concurrent registration, USB and Bluetooth encoders,
indicator changes, failed writes, reconnect, handoff and live settings on
simulated hardware.
For a physical check, first launch with SAD alone and verify normal adaptive
triggers. With a client active, look for mask=3 followed by mask=0 in the
SAD log. A backend success does not measure the physical trigger position.
