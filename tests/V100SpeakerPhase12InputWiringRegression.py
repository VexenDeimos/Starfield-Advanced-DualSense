from pathlib import Path
root = Path(__file__).resolve().parents[1]
def read(p): return (root/p).read_text(encoding="utf-8")
plugin = read("src/starfield/Plugin.cpp")
raw = read("src/windows/EdgeMappingDiagnostic.h")
hooks = read("src/windows/EdgePcOutputWorker.h")
capture = read("src/starfield/StarfieldAudioCapture.cpp")
checks = {
    "keyboard uses physical hook origin not native glyphs": "speakerInputActivity().pc(origin==EdgePcOrigin::Physical, w==WM_KEYDOWN || w==WM_SYSKEYDOWN, true)" in hooks,
    "raw keyboard fallback runs before original game caller resumes": "const auto result=original(input,command,data,size,headerSize);" in plugin and
        plugin.index("sds::speakerInputActivity().rawKeyboard(") < plugin.index("SetLastError(lastError);", plugin.index("UINT WINAPI edgeRawReadThunk")),
    "raw source validates device, make, tag and foreground": "header.hDevice!=nullptr" in plugin and "!(raw.Flags & RI_KEY_BREAK)" in plugin and
        "const bool selfTagged=bits==F::rawSelfKeyboard;" in plugin and "deviceBacked,selfTagged,validMake,focused" in plugin,
    "mouse uses physical hook origin": "speakerInputActivity().pc(origin==EdgePcOrigin::Physical, meaningful, true)" in hooks,
    "standard DualSense uses raw physical report": "type==ControllerType::DualSense) speakerInputActivity().dualSense(_speakerInput.observe(input,0,focused),focused)" in raw,
    "Edge input checked before logical mapping": raw.index("speakerInputActivity().dualSense(_speakerInput.observe(input,data[off+9]&kEdgeButtonMask,_focused),_focused)") < raw.index("auto batch=_session.report"),
    "native dataslate silent routing observes immediate input gate": "const bool routeDataslateNativeSilently =\n            !sds::speakerInputActivity().suppressed()" in capture,
    "automatic preference persists separately from effective route": "g_configuredSpeakerLive = speakerLive;" in plugin and "sds::effectiveSpeakerInputSettings(g_configuredSpeakerLive, pcInput)" in plugin,
    "runtime tick reconciles speaker before other gameplay polling": plugin.index("updateSpeakerInputPolicy();",plugin.index("void runtimeTick()")) < plugin.index("updateBluetoothShadowDelegate();",plugin.index("void runtimeTick()")),
    "decode epoch rejects stale voice across input change": "speakerInputEpoch != sds::speakerInputActivity().epoch()" in plugin,
}
for k,v in checks.items(): print(("PASS " if v else "FAIL ")+k)
raise SystemExit(0 if all(checks.values()) else 1)
