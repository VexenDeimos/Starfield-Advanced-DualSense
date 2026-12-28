"""Keep startup sound matching, live radio, and native fallback paths separate."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
plugin = (root/'src/starfield/Plugin.cpp').read_text()
capture = (root/'src/starfield/StarfieldAudioCapture.cpp').read_text()
backend = (root/'src/core/WeaponAudioPipelineBackend.cpp').read_text()
fire = plugin.split('void observeShipDualTriggerWwise(',1)[1].split('void observeShipBallisticWwise(',1)[0]
assert fire.index('side == sds::ShipTriggerSide::None') < fire.index('g_shipSpeaker->shot(')
assert fire.index('g_eventRouter->dispatch') < fire.index('g_shipSpeaker->shot(')
assert 'stopWwisePlayingId' not in fire
assert 'prepareShipSpeakerAudio(' not in capture+plugin
assert 'options_.shipSpeaker->publish(' in backend and '.shipSpeaker = g_shipSpeaker' in plugin
assert 'qualifiesShipChatterCandidate(candidate)' in capture
assert 'eventId == sds::kDataslateVoEventId' in capture.split('const bool routeDataslateNativeSilently =',1)[1].split(';',1)[0]
voice = plugin.split('sourceProbe = [nativeLog, executablePath]',1)[1].split('WeaponSfxObservationCallback weaponSfxObservation',1)[0]
assert voice.index('sds::shipChatterAllowed(') < voice.index('if (!canPlay())') < voice.index('buildRemoteVoFilesystemCandidates(')
assert 'request.inputSuppressed || request.inputEpoch != speakerInputEpoch' in voice
assert 'g_speakerManager->categoryEnabled(category)' in voice
assert voice.index('submitCaptured(') < voice.index('if (!dataslateVoice && voiceToken && canPlay()') < voice.index('stopWwisePlayingId(')
assert 'originalAction == sds::RemoteVoOriginalOutputAction::StopOriginal' in voice
print('PASS ship audio routing and original voice fallback')
