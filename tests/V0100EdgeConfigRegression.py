from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=(root/'src/starfield/Plugin.cpp').read_text()
d=(root/'src/windows/EdgeMappingDiagnostic.h').read_text()
c=(root/'src/core/Config.cpp').read_text()
s=(root/'src/core/SettingsService.cpp').read_text()
assert 'config.edgeMappings = parseEdgeMappingConfig(text);' in c
assert '_session.configure(mapping.bindings,ignored)' in d
assert 'edgePhase7Bindings()' not in d and 'edgePhase6Bindings()' not in d
start=p[p.index('    void initializeRuntime()'):]
assert start.index('sds::edgeStartupBindings = config.edgeMappings.effectiveBindings();') < start.index('g_controller = std::make_unique')
assert p.count('edgeStartupBindings =')==1
assert 'current_.edgeMappings = edgeMappings;' in s
assert 'EdgeMappingsEnabled = true' in (root/'config/StarfieldDualSense.toml').read_text()
assert 'sds-v0100-edge-config-tests' in (root/'xmake.lua').read_text()
print('PASS: configured mailbox snapshot, no live hardcoded mapping, preserved settings reset, approved defaults template')
