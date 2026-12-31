[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [switch]$SkipSource
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $repoRoot
$version = '1.0.2'
$dist = Join-Path $repoRoot 'dist'
# Retain -SkipBuild for compatibility. Packaging always verifies the tested
# candidate, even if the caller omits that switch. No xmake is run here.
$releaseScript = Join-Path $repoRoot 'Build_SAD_v1.0.2_Release.ps1'
& $releaseScript -ProjectRoot $repoRoot -VerifyOnly
$pluginDir = Join-Path $dist 'SAD_v1.0.2_RC2\SFSE\Plugins'
$dll = Join-Path $pluginDir 'StarfieldDualSense.dll'
$toml = Join-Path $pluginDir 'StarfieldDualSense.toml'

New-Item -ItemType Directory -Path $dist -Force | Out-Null
$runtimeZip = Join-Path $dist "StarfieldDualSense_v${version}_Nexus.zip"
$sourceZip = Join-Path $dist "StarfieldDualSense_v${version}_Source.zip"
$manifest = Join-Path $dist "StarfieldDualSense_v${version}_SHA256.txt"
$targets = @($runtimeZip, $manifest)
if (-not $SkipSource) { $targets += $sourceZip }
foreach ($target in $targets) {
    if (Test-Path -LiteralPath $target) {
        throw "Output already exists (will not overwrite): $target"
    }
}

$stage = Join-Path $dist ('.release-package-stage-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + $PID)
$runtimeRoot = Join-Path $stage 'runtime'
$sourceRoot = Join-Path $stage 'source'
try {
    $plugins = Join-Path $runtimeRoot 'SFSE\Plugins'
    New-Item -ItemType Directory -Path $plugins -Force | Out-Null
    Copy-Item -LiteralPath $dll -Destination (Join-Path $plugins 'StarfieldDualSense.dll')
    Copy-Item -LiteralPath $toml -Destination (Join-Path $plugins 'StarfieldDualSense.toml')
    foreach ($rel in @('README.md','CHANGELOG.md','LICENSE')) {
        Copy-Item -LiteralPath (Join-Path $repoRoot $rel) -Destination (Join-Path $runtimeRoot $rel)
    }

    if (-not $SkipSource) {
        if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
            throw 'Git is required for the curated source archive. Use -SkipSource only if needed.'
        }
        $paths = @('src', 'include', 'config', 'docs', 'tests', 'scripts', 'xmake.lua', 'Build_SAD_v1.0.2_Release.ps1', 'README.md', 'CHANGELOG.md', 'LICENSE', '.gitignore')
        $relativePaths = @(git ls-files --cached --others --exclude-standard '--' @paths)
        if ($LASTEXITCODE -ne 0) { throw 'git ls-files failed.' }
        if ($relativePaths.Count -lt 30) { throw 'Source file list unexpectedly small; refusing incomplete source ZIP.' }
        foreach ($requiredFile in @(
            'Build_SAD_v1.0.2_Release.ps1',
            'include/StarfieldDualSense/WwiseSharedPlayback.h',
            'tests/DeorbitPlaybackTest.cpp',
            'tests/DeorbitLandingTest.cpp',
            'include/StarfieldDualSense/UsbWriteCompletion.h',
            'include/StarfieldDualSense/TouchpadBindings.h',
            'include/StarfieldDualSense/LandVehicleSpeakerAudio.h',
            'include/StarfieldDualSense/OnFootLandingGate.h',
            'include/StarfieldDualSense/BluetoothDigipick.h',
            'include/StarfieldDualSense/ShipSpeakerAudio.h',
            'include/StarfieldDualSense/ShipSpeakerPlayback.h',
            'include/StarfieldDualSense/VoiceHandoff.h',
            'include/StarfieldDualSense/EdgeCompanionActions.h',
            'include/StarfieldDualSense/EdgeCompanionPad.h',
            'include/StarfieldDualSense/CompanionLed.h',
            'include/StarfieldDualSense/TriggerSuppressionAPI.h',
            'src/windows/TriggerSuppression.h'
        )) {
            if ($relativePaths -notcontains $requiredFile) {
                throw "Required source file missing from archive: $requiredFile"
            }
        }
        foreach ($rel in $relativePaths) {
            if ([string]::IsNullOrWhiteSpace($rel)) { continue }
            if ($rel -match '(^|/)(\.git|build|dist|external)(/|$)' -or $rel -match '(\.bak$|\.zip$)') {
                throw "Unexpected unclean source archive path: $rel"
            }
            $source = Join-Path $repoRoot ($rel -replace '/', '\')
            if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
                throw "Git-referenced source file missing: $rel"
            }
            $destination = Join-Path $sourceRoot ($rel -replace '/', '\')
            New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
            Copy-Item -LiteralPath $source -Destination $destination
        }
    }

    $saved = Get-Content -LiteralPath (Join-Path $dist 'SAD_v1.0.2_RC2\SHA256.json') -Raw | ConvertFrom-Json
    if ((Get-FileHash -LiteralPath (Join-Path $plugins 'StarfieldDualSense.dll') -Algorithm SHA256).Hash -ne $saved.DllSHA256 -or
        (Get-FileHash -LiteralPath (Join-Path $plugins 'StarfieldDualSense.toml') -Algorithm SHA256).Hash -ne $saved.TomlSHA256) {
        throw 'The staged release differs from the tested files.'
    }
    Compress-Archive -Path (Join-Path $runtimeRoot '*') -DestinationPath $runtimeZip -CompressionLevel Optimal
    if (-not $SkipSource) {
        Compress-Archive -Path (Join-Path $sourceRoot '*') -DestinationPath $sourceZip -CompressionLevel Optimal
    }

    $hashes = @()
    foreach ($item in @($dll, $toml, $runtimeZip, $sourceZip)) {
        if (Test-Path -LiteralPath $item -PathType Leaf) {
            $hashes += ('{0}  {1}' -f (Get-FileHash -LiteralPath $item -Algorithm SHA256).Hash, $item)
        }
    }
    [IO.File]::WriteAllLines($manifest, $hashes, (New-Object Text.UTF8Encoding($false)))
    Write-Host "PASS: Nexus-ready archive: $runtimeZip" -ForegroundColor Green
    if (-not $SkipSource) { Write-Host "PASS: curated source archive: $sourceZip" -ForegroundColor Green }
    Write-Host "SHA256 manifest: $manifest"
    Write-Host 'No game files installed. No Git commit/tag/push performed.'
}
finally {
    if (Test-Path -LiteralPath $stage) {
        Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
    }
}
