"""Check release metadata and the one-time SFSE logger wiring."""
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
def read(name):
    return (root / name).read_text(encoding="utf-8-sig")
xmake = read("xmake.lua")
plugin = read("src/starfield/Plugin.cpp")
menu = read("src/starfield/SettingsMenu.cpp")
defaults = read("config/StarfieldDualSense.toml")
assert re.findall(r'^\s*set_version\("(.+?)"\)', xmake, re.M) == ["1.0.2", "1.0.2"]
assert '"mode.release"' in xmake and 'set_values("commonlib.plugin.install", false)' in xmake
assert 'kVersion = "1.0.2"' in plugin and '(SAD) v1.0.2' in menu
assert defaults.startswith('# Starfield DualSense v1.0.2\n')
assert 'DebugLogging = false\nKeepLogHistory = false\n' in defaults
for key, expected in (("GyroEnabled", "false"), ("GyroShipEnabled", "true"), ("GyroLandVehicleEnabled", "true")):
    assert re.findall(rf"^[ \t]*{key}[ \t]*=[ \t]*([^#\s]+)", defaults, re.M) == [expected], key
assert len(re.findall(r'^\s*KeepLogHistory\s*=', defaults, re.M)) == 1
assert 'else if (key == "KeepLogHistory") value = c.keepLogHistory;' in menu
startup = plugin[plugin.index('SFSE_PLUGIN_LOAD('):]
before, after = startup.split('SFSE::Init(sfse,')
assert startup.count('readStartupSettings()') == 1 and 'readStartupSettings()' in before
assert not any(x in before for x in ('pluginLog(', 'REX::', 'configureRuntimeProfiles('))
assert '.logRotate = settings.config.logBackupCount()' in after
assert after.index('configureRuntimeProfiles(settings);') < after.index('g_startupConfig = settings.config;') < after.index('startEarlyMainMenuUiPreparation();')
parse = plugin[plugin.index('StartupSettings readStartupSettings()'):plugin.index('void configureRuntimeProfiles(')]
assert 'readTextFile(std::filesystem::path(kConfigPath))' in parse and 'sds::loadConfig(text)' in parse
assert not any(x in parse for x in ('pluginLog(', 'REX::', 'SFSE::'))
print('PASS version, release config, Diagnostics and pre-init log policy')
