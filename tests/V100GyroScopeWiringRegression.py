"""Check the SFSE path that feeds the portable scope-transition tests."""
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
def read(path):
    return (root / path).read_text(encoding="utf-8-sig")
plugin = read("src/starfield/Plugin.cpp")
gate = plugin[plugin.index("const char* gyroGameplayBlockReason("):plugin.index("// B6's native condition")]
update = plugin[plugin.index("sds::GyroAimFrame updateGyroAim()"):plugin.index("void updateBluetoothGameplayInputBridge(")]
blocked = gate[gate.index("static const RE::BSFixedString blocked[]"):gate.index("for (const auto& name:blocked)")]
assert all('"' + name + '"' in blocked for name in ("LoadingMenu","MainMenu","DataMenu","InventoryMenu","PauseMenu","PhotoModeMenu"))
assert '"FaderMenu"' not in blocked
assert gate.index("focus-or-Alt") < gate.index("IsAnyBlockingWindowOpened") < gate.index("for (const auto& name:blocked)") < gate.index("if (ui->IsMenuOpen(faderMenu))")
fade = gate[gate.index("if (ui->IsMenuOpen(faderMenu))"):gate.index("if (shipContext) {")]
assert 'scopeMenu("ScopeMenu")' in fade and 'sds::scopedR2Counter().open() || ui->IsMenuOpen(scopeMenu)' in fade
assert 'shipContext || g_gameState->landVehicleReconCorrelationArmed()' in fade
assert fade.index('return "FaderMenu"') < fade.index('scopeFade = true;') < fade.index('return nullptr;')
assert gate.count('scopeFade = true;') == 1 and gate.index('scopeFade = true;') < gate.index('return "no-HUD";')
assert 'gyroGameplayBlockReason(context,scopeFade)' in update
assert 'queryGyroWeaponState(!blocked && !scopeFade' in update
assert 'gyroMailbox.frame(transport,blocked == nullptr,std::nullopt,weaponState,context,scopeFade)' in update
assert 'dispatchUsbGyroLook(id,frame.x,frame.y' in update and 'ConnectionType::Bluetooth ? frame' in update
defaults=read('config/StarfieldDualSense.toml')
assert re.findall(r'^GyroMaximumSpeed\s*=\s*(.+)$',defaults,re.M)==['1.0']
assert 'GyroHorizontalSensitivity = 1.0' in defaults and 'GyroVerticalSensitivity = 1.0' in defaults
print('PASS scoped fades, menu and focus cancellation, native USB/BT output and full-speed default')
