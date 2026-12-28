from pathlib import Path
root = Path(__file__).resolve().parents[1]
plugin = (root / 'src/starfield/Plugin.cpp').read_text()
block = plugin.split('void shutdownRuntime() noexcept', 1)[1].split('void shutdownReconnectFixOnlyRuntime()', 1)[0]
order = ['g_gameState->resetBluetoothPhysicalInput();', 'removeBluetoothShadowDelegate();', 'g_audioCapture->stop();', 'g_gameState->unregisterSinks();', 'g_weaponAudioPipeline->stop();', 'g_mainMenuUiAudioPipeline->stop();', 'g_speakerManager->stop();', 'g_controller->requestBluetoothPowerOffOnStop();', 'g_controller->stop();', 'g_haptics->stop();', 'sds::HidWriteTrace::stop();']
assert [block.index(x) for x in order] == sorted(block.index(x) for x in order)
assert block.count('g_speakerManager->stop();') == 1
manager = (root / 'src/core/ControllerSpeakerManager.cpp').read_text().split('void sds::ControllerSpeakerManager::stop() noexcept', 1)[1].split('void sds::ControllerSpeakerManager::applyLiveSettings', 1)[0]
assert '_backend->active()' not in manager
assert manager.index('_started = false;') < manager.index('_backend->stop();')
backend = (root / 'src/windows/BluetoothSpeakerBackend.cpp').read_text()
stop = backend.split('void stop() noexcept', 1)[1].split('};',1)[0]
assert 'worker.join();' in stop
assert backend.index('"audio-postroll"') < backend.index('"speaker-route-off"')
controller = (root / 'src/windows/ControllerManager.cpp').read_text()
last = controller.split('const bool powerOffOnStop =',1)[1]
assert last.index('backend->resetOutputs();') < last.index('backend->powerOffBluetooth()')
print('PASS: producers stop before speaker join, controller power-off follows speaker join, input release and output reset preserved')
