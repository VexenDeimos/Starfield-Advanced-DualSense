from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]

backend = (
    root / "src" / "windows" / "NativeBluetoothBackend.cpp"
).read_text(encoding="utf-8")

# Check the successful first-color write and the bounded steady-state
# reassertions directly. Log wording can change without changing the report.
output = backend.split("bool writeCurrentOutput(", 1)[1].split("\n    }", 1)[0]
first_color = output.split("bool releasingLedsWithThisPacket = false;", 1)[1]
compact = " ".join(first_color.split())

checks = [
    (
        "USB handoff path remains explicit",
        "previous != ConnectionType::Usb" in backend,
    ),
    (
        "special handoff RELEASE_LEDS is disabled",
        """_impl->transportHandoffLedReleasePending =
        false;""" in backend,
    ),
    (
        "handoff uses standard startup takeover",
        "specialRelease=off" in backend,
    ),
    (
        "normal Bluetooth initialization remains",
        "buildBluetoothLightbarInitializationReport(" in backend,
    ),
    (
        "normal initialization arms colored release",
        "lightbarReleasePending = true;" in backend,
    ),
    (
        "normal colored takeover remains",
        "if (includeLightbar && lightbarReleasePending && (output.lightbar.r != 0 || output.lightbar.g != 0 || output.lightbar.b != 0))" in compact
        and "applyBluetoothLightbarRelease(report); releasingLedsWithThisPacket = true;" in compact
        and compact.index("applyBluetoothLightbarRelease(report);")
        < compact.index("const bool wrote = writeReport(")
        < compact.index("if (releasingLedsWithThisPacket)")
        < compact.index("if (wrote) { lightbarReleasePending = false;")
        < compact.index("postTakeoverReassertCount = 0;"),
    ),
    (
        "post-release retry counter is gone",
        "lightbarReleaseRepeatsRemaining" not in backend,
    ),
    (
        "post-release retry log is gone",
        "colored takeover retries armed" not in backend,
    ),
]

failed = []

for label, ok in checks:
    print(("PASS" if ok else "FAIL"), label)
    if not ok:
        failed.append(label)

if failed:
    print()
    print("FAILED Bluetooth standard-takeover checks:")
    for label in failed:
        print(" -", label)
    sys.exit(1)

print()
print("PASS Bluetooth first RGB takeover and release")