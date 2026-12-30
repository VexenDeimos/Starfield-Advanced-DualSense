from pathlib import Path
root=Path(__file__).resolve().parents[1]
def read(p): return (root/p).read_text(encoding="utf-8")
plugin=read("src/starfield/Plugin.cpp")
audio=read("src/windows/DualSenseAudioTransport.cpp")
controller=read("src/windows/ControllerManager.cpp")
policy=read("include/StarfieldDualSense/SpeakerInputActivity.h")
game=read("src/starfield/GameStateAdapter.cpp")
checks={
    "verified fresh attack runs ahead of diagnostics and native dispatch":
        game.index("freshUsbR2(") < game.index("EDGE PHASE3 COMBAT RECON:") and
        "activeUsbFeedbackDevice(static_cast<std::uint32_t>(button->deviceID))" in game and
        "return device == gyroUsbDeviceId();" in plugin,
    "worker applies trigger policy before handling the first confirmed shot":
        controller.index("refreshFeedback(stateChanged);") < controller.index("while (auto event = _events.tryPop())") and
        controller.index("GameEventType::WeaponFired) refreshFeedback(stateChanged);") < controller.index("effects.handle(*event)"),
    "startup and live settings publish the same independent preferences":
        plugin.count("config.hapticsAutoMuteKeyboardMouse, config.triggersAutoDisableKeyboardMouse") == 2,
    "physical source remains tracked independently of speaker opt-out":
        "_source.exchange(next" in policy and "_hapticMuteEpoch" in policy,
    "USB finite vibration admission rejects muted source and stamps epoch":
        "command.inputMuteEpoch = speakerInputActivity().hapticMuteEpoch();" in audio and
        "if (speakerInputActivity().hapticsSuppressed()) return false;" in audio,
    "USB worker rejects pre-mute finite effects": "command.inputMuteEpoch != muteEpoch" in audio,
    "USB final gate zeros haptic frames after soundtrack mix but before composition":
        audio.index("mixMusicUnderGameplay(hapticBlock, musicBlock)") <
        audio.index("std::fill(hapticBlock.begin(), hapticBlock.end(), HapticFrame{})") <
        audio.index("composeDualSenseAudioFrames(speakerBlock, hapticBlock, block)"),
    "USB haptics gate does not zero the speaker block":
        "std::fill(speakerBlock.begin()" not in audio,
    "BT admission rejects muted pulses and records mute epoch":
        "if (speakerInputActivity().hapticsSuppressed()) return false;" in controller and
        "_bluetoothRumbleMuteEpoch = muteEpoch;" in controller,
    "BT output cancels old finite pulses and forces zero motor values":
        "_bluetoothRumbleMuteEpoch != muteEpoch" in controller and
        "desiredLeft = 0;\n                        desiredRight = 0;" in controller,
    "trigger worker projects stored master without mutating settings":
        controller.count("live.adaptiveTriggers = live.adaptiveTriggers && !speakerInputActivity().triggersSuppressed();") == 2,
    "transport-independent final trigger gate neutralizes both triggers":
        "if (!live.adaptiveTriggers || mainMenuActive || speakerInputActivity().triggersSuppressed())" in controller,
}
for label, result in checks.items(): print(("PASS " if result else "FAIL ")+label)
raise SystemExit(0 if all(checks.values()) else 1)
