"""Stop a missing native delegate from triggering a full scan on the game tick."""
from pathlib import Path
import re

plugin = (Path(__file__).resolve().parents[1] / "src/starfield/Plugin.cpp").read_text(encoding="utf-8")
discovery = plugin.split("bool discoverNativeDualSenseReselectionHandler() noexcept", 1)[1].split(
    "void updateNativeDualSenseReselection(", 1)[0]
before_scan, marker, fallback = discovery.partition("const auto* dos =")
checks = {
    "use the runtime gate that protects the existing USB input manager address":
        "sds::edgePhase3RuntimeEnabled.load(" in before_scan
        and "module + kEdgeUsbManagerRva" in before_scan,
    "a missing or unready singleton returns to the caller before any section scan":
        bool(re.search(r"if \(useSingleton\)\s*\{[^{}]*return [^;]*tryArm\(managerAddress\);\s*\}",
                       before_scan)),
    "both discovery paths validate the same manager, handler and native delegate":
        bool(marker) and "tryArm(managerAddress)" in fallback
        and all(token in before_scan for token in (
            "isInputManagerVtable(", "handlerVtable != known.gamepadHandler",
            "delegateVtable != known.dualSense", "lookup=validated-singleton")),
    "arm only after validating the delegate":
        0 <= before_scan.find("delegateVtable != known.dualSense")
        < before_scan.find("g_edgeUsbGlyphManagerAddress = managerAddress"),
}
for name, passed in checks.items():
    print("PASS" if passed else "FAIL", name)
raise SystemExit(0 if all(checks.values()) else 1)
