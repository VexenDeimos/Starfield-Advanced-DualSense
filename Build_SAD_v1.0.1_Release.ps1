#Requires -Version 7.0
# SAD v1.0.1 | RC1 | Compile once. All later runs verify the saved files.
[CmdletBinding()]
param(
    [string]$ProjectRoot = $PSScriptRoot,
    [switch]$VerifyOnly,
    [string]$InstalledDll
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Test-SadReleaseBinary {
    param([Parameter(Mandatory)][string]$Path)
    $info = [Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
    if ($info.FileVersion -ne '1.0.1.0' -or $info.ProductVersion -ne '1.0.1.0' -or $info.IsDebug -or $info.IsPreRelease) {
        throw "Expected release FileVersion and ProductVersion 1.0.1.0. Found $($info.FileVersion) and $($info.ProductVersion) in $Path"
    }
    $bytes = [IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 64 -or [BitConverter]::ToUInt16($bytes,0) -ne 0x5A4D) { throw 'Missing Windows executable header.' }
    $pe = [BitConverter]::ToInt32($bytes, 60)
    if ($pe -lt 64 -or $pe -gt ($bytes.Length-26) -or [BitConverter]::ToUInt16($bytes, ($pe + 24)) -ne 0x20B -or
        [BitConverter]::ToUInt32($bytes, $pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($bytes, ($pe + 4)) -ne 0x8664 -or
        ([BitConverter]::ToUInt16($bytes, ($pe + 22)) -band 0x2000) -eq 0) {
        throw "Expected a Windows x64 DLL in $Path"
    }
    # CommonLibSF PluginVersionData V1 has dataVersion 1, packed version
    # 0x01000010 and the null-terminated plugin name. Never load the DLL here.
    $ascii = [Text.Encoding]::ASCII
    $text = $ascii.GetString($bytes)
    $header = $ascii.GetString([byte[]]@(1,0,0,0,16,0,0,1)) + 'StarfieldDualSense' + [char]0
    foreach ($name in 'SAD_RegisterEdgeActionV1','SAD_TakeEdgeActionV1','SAD_IsEdgeActionMappedV1',
            'SAD_RegisterEdgePadActionV1','SAD_PollEdgePadActionsV1','SAD_GetMappedControllerButtonsV1',
            'SAD_AcquireTriggerClientV1','SAD_SetTriggerSuppressionV1',
            'SAD_SetCompanionMuteLedV1','SAD_CompanionGameplayBlockV1','SFSEPlugin_Load') {
        if (-not $text.Contains($name + [char]0)) { throw "Missing required API name in release DLL: $name" }
    }
    if (-not $text.Contains('SAD v1.0.1 | first R2 feedback') -or
        -not $text.Contains('SFSEPlugin_Version') -or -not $text.Contains($header) -or
        -not $text.Contains('Starfield Advanced DualSense (SAD) v1.0.1') -or
        -not $text.Contains('SCOPE_FADE') -or
        -not $text.Contains('SAD Edge: physical release recovery active') -or
        -not $text.Contains('Slate Output') -or
        -not $text.Contains('Radio / Comms Output') -or
        -not $text.Contains('Ship Effects') -or
        -not $text.Contains('SAD ship audio: split slate/radio, pilot chatter and native shots') -or
        -not $text.Contains('SAD ship cannon: Horizon player fire lookup active') -or
        -not $text.Contains('SAD speaker mixer: 11 independent category volumes') -or
        -not $text.Contains('SpeakerCustomWeaponsVolume') -or
        -not $text.Contains('Normal Speakers') -or
        -not $text.Contains('SAD voice handoff: segment routing active') -or
        -not $text.Contains('SAD ship feedback: dual trigger recovery and USB/BT laser pulses active') -or
        -not $text.Contains('reboost=track-descent') -or
        -not $text.Contains('SAD Bluetooth digipick: SecurityMenu rotation=500/100ms selection=one-per-nudge') -or
        -not $text.Contains('Native USB: Wine/Proton HID payload count accepted') -or
        -not $text.Contains('lookup=validated-singleton') -or
        -not $text.Contains('KeepLogHistory')) {
        throw 'A required v1.0.1 RC1 marker is missing (version, USB first connection, Wine/Proton USB, Bluetooth digipick, REV-8 landing, ship feedback, Horizon cannon, speaker volumes, split voice output, voice handoff, Edge, gyro or logging). Check the overlay location.'
    }
}

function Test-SadReleaseDefaults {
    param([Parameter(Mandatory)][string]$Path)
    $text = [IO.File]::ReadAllText($Path)
    if (-not $text.StartsWith('# Starfield DualSense v1.0.1')) { throw "Unexpected TOML version in $Path" }
    $speed = [regex]::Matches($text, '(?m)^[ \t]*GyroMaximumSpeed[ \t]*=[^\r\n]*')
    if ($speed.Count -ne 1 -or $speed[0].Value -notmatch '=\s*1(\.0+)?\s*(#.*)?$') {
        throw 'Expected GyroMaximumSpeed = 1.0 in the v1.0.1 RC1 default TOML.'
    }
    foreach ($key in @('DebugLogging','KeepLogHistory')) {
        $lines = [regex]::Matches($text, "(?m)^[ \t]*$key[ \t]*=[^\r\n]*")
        if ($lines.Count -ne 1 -or $lines[0].Value -notmatch '=\s*false\s*(#.*)?$') {
            throw "The release TOML must contain exactly one $key = false. Change the installed copy for testing."
        }
    }
}

if ($InstalledDll) {
    $InstalledDll = (Resolve-Path -LiteralPath $InstalledDll -ErrorAction Stop).ProviderPath
    $VerifyOnly = $true
}
$previousModsPath = $env:XSE_SF_MODS_PATH
$previousGamePath = $env:XSE_SF_GAME_PATH
Push-Location -LiteralPath $ProjectRoot
try {
    $root = (Get-Location).Path
    $dist = Join-Path $root 'dist'
    $frozen = Join-Path $dist 'SAD_v1.0.1_RC1'
    $plugins = Join-Path $frozen 'SFSE\Plugins'
    $dll = Join-Path $plugins 'StarfieldDualSense.dll'
    $toml = Join-Path $plugins 'StarfieldDualSense.toml'
    $manifest = Join-Path $frozen 'SHA256.json'
    if (Test-Path -LiteralPath $frozen) {
        Write-Host 'The v1.0.1 RC1 copy already exists. Verifying it without compiling.'
    } elseif ($VerifyOnly) {
        throw "No saved v1.0.1 RC1 build at $frozen"
    } else {
        $sourceToml = Join-Path $root 'config\StarfieldDualSense.toml'
        Test-SadReleaseDefaults -Path $sourceToml
        if (-not (Test-Path -LiteralPath '.\external\CommonLibSF\xmake.lua' -PathType Leaf)) {
            throw 'Use your normal SAD checkout with CommonLibSF installed.'
        }
        foreach ($dep in 'external\stb\stb_vorbis.c','external\ww2ogg\include\StarfieldDualSense\packed_codebooks_aoTuV_603.inc') {
            if (-not (Test-Path -LiteralPath $dep -PathType Leaf)) { throw "Missing dependency $dep. Run .\scripts\bootstrap-vorbis-deps.ps1." }
        }
        $Xmake = (Get-Command -Name xmake -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
        # Older SDK copies can also request an automatic install. Redirect that
        # fallback to build output for this process and restore the environment.
        $env:XSE_SF_MODS_PATH = Join-Path $root 'build\sad-install'
        $env:XSE_SF_GAME_PATH = Join-Path $root 'build\sad-install\game'
        & $Xmake f -c -p windows -a x64 -m release -y
        if ($LASTEXITCODE -ne 0) { throw 'xmake release configuration failed.' }
        $targets = @(
            'sds-v100-automatic-feedback-worker-tests'
            'sds-v0100-edge-live-config-tests'
            'sds-companion-indicator-tests'
            'sds-trigger-suppression-v1-tests'
            'sds-hid-ownership-tests'
            'sds-v100-usb-write-completion-tests'
            'sds-v100-log-history-tests'
            'sds-v100-config-parsing-tests'
            'sds-v100-settings-service-tests'
            'sds-v100-settings-menu-contract-tests'
            'sds-v100-settings-menu-framework-tests'
            'sds-v0100-edge-reset-menu-tests'
            'sds-v0100-edge-pc-output-tests'
            'sds-v0100-edge-pc-combo-tests'
            'sds-v100-bluetooth-scoped-r2-tests'
            'sds-v100-bluetooth-digipick-tests'
            'sds-v100-gyro-aim-tests'
            'sds-v100-speaker-phase12-category-tests'
            'sds-v100-speaker-phase12-input-tests'
            'sds-v100-voice-handoff-tests'
            'sds-v100-ship-speaker-tests'
            'sds-v100-ship-chatter-tests'
            'sds-v090-ship-dual-trigger-tests'
            'sds-v0100-trigger-stability-tests'
            'sds-v100-ship-transition-rumble-tests'
            'sds-v100-ship-feedback-tests'
            'sds-v100-ship-cinematic-trigger-tests'
            'sds-v100-ship-overlap-tests'
            'sds-v0378-ship-launch-landing-rumble-tests'
            'sds-v0383-land-vehicle-physics-tests'
        )
        foreach ($target in $targets) {
            & $Xmake build -r $target
            if ($LASTEXITCODE -ne 0) { throw "Compilation failed for $target" }
            & $Xmake run $target
            if ($LASTEXITCODE -ne 0) { throw "Test failed for $target" }
        }
        & $Xmake build -r StarfieldDualSense
        if ($LASTEXITCODE -ne 0) { throw 'Release DLL compilation failed.' }
        $built = Join-Path $root 'build\windows\x64\release\StarfieldDualSense.dll'
        Test-SadReleaseBinary -Path $built
        $record = [ordered]@{
            Version = '1.0.1'
            Candidate = 'RC1'
            DllSHA256 = (Get-FileHash -LiteralPath $built -Algorithm SHA256).Hash
            TomlSHA256 = (Get-FileHash -LiteralPath $sourceToml -Algorithm SHA256).Hash
        }
        # Publish the pair together. A later build cannot replace a saved candidate.
        $stage = Join-Path $dist ('.sad-stage-' + [Guid]::NewGuid().ToString('N'))
        $stagePlugins = Join-Path $stage 'SFSE\Plugins'
        try {
            [IO.Directory]::CreateDirectory($stagePlugins) | Out-Null
            Copy-Item -LiteralPath $built -Destination $stagePlugins
            Copy-Item -LiteralPath $sourceToml -Destination $stagePlugins
            $record | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'SHA256.json') -Encoding utf8NoBOM
            [IO.Directory]::Move($stage, $frozen)
        }
        finally {
            if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
        }
    }
    $saved = Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json
    Test-SadReleaseBinary -Path $dll
    Test-SadReleaseDefaults -Path $toml
    $hash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    if ($saved.Version -ne '1.0.1' -or $saved.Candidate -ne 'RC1' -or $hash -ne $saved.DllSHA256 -or
        (Get-FileHash -LiteralPath $toml -Algorithm SHA256).Hash -ne $saved.TomlSHA256) {
        throw 'The saved DLL or release TOML has changed. Restore the original verified pair before continuing.'
    }
    if ($InstalledDll) {
        if ((Get-FileHash -LiteralPath $InstalledDll -Algorithm SHA256).Hash -ne $hash) {
            throw "The installed DLL differs from the saved release copy. Check $InstalledDll"
        }
        Write-Host 'PASS  Installed DLL matches the saved release byte for byte.'
    }
    Write-Host 'PASS  SAD v1.0.1 RC1  |  Windows x64 Release  |  File/Product 1.0.1.0'
    Write-Host "DLL     $dll"
    Write-Host "SHA256  $hash"
    Write-Host "TOML    $toml"
    Write-Host 'Test and ship this DLL. Make test changes only in the installed TOML.'
}
finally {
    $env:XSE_SF_GAME_PATH = $previousGamePath
    $env:XSE_SF_MODS_PATH = $previousModsPath
    Pop-Location
}
