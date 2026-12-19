param(
    # Folder of your VODKA v0.7.3 install that already has 4PlayersCoop v2.0.2 (contains Play-Coop.cmd).
    [string]$VodkaDir = (Get-Location).Path,
    # Path of the LAN story_probe.asi to install. Defaults to the one next to this script.
    [string]$Plugin = (Join-Path $PSScriptRoot 'story_probe.asi'),
    # Put the original files back from the .orig backups made by this script.
    [switch]$Restore,
    # Install even if the current plugin is not the official 4PlayersCoop v2.0.2 one.
    [switch]$Force
)
$ErrorActionPreference = 'Stop'

# SHA-256 of the story_probe.asi shipped in the official 4PlayersCoop v2.0.2 release.
$officialHash = 'bb0611a19835196c1dc76e602a7a750a4110b82817bc6c14c728fd77857f2c9f'

$pluginDir = Join-Path $VodkaDir 'runtime\shvi\plugins'
$installed = Join-Path $pluginDir 'story_probe.asi'
$sums = Join-Path $VodkaDir 'SHA256SUMS.txt'
$provenance = Join-Path $VodkaDir 'PROVENANCE.json'
$iniPath = Join-Path $VodkaDir 'runtime\shvi\coop.ini'
$backups = @(
    @{ File = $installed; Backup = "$installed.orig-v2.0.2" },
    @{ File = $sums; Backup = "$sums.orig" },
    @{ File = $provenance; Backup = "$provenance.orig" }
)

foreach ($required in @('Play-Coop.cmd', 'vodka-coop.exe', 'SHA256SUMS.txt', 'PROVENANCE.json', 'runtime\shvi\plugins\story_probe.asi')) {
    if (-not (Test-Path -LiteralPath (Join-Path $VodkaDir $required))) {
        throw "Not a 4PlayersCoop install: '$required' is missing in $VodkaDir. Pass the VODKA v0.7.3 folder with -VodkaDir."
    }
}
if (Get-Process -Name vodka, vodka-coop, vodka-launcher -ErrorAction SilentlyContinue) {
    throw 'Close VODKA, the game and the VODKA launcher first.'
}

$utf8 = New-Object System.Text.UTF8Encoding($false)
function Get-Sha256([string]$path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() }
function Update-Hash([string]$path, [string]$old, [string]$new) {
    $text = [IO.File]::ReadAllText($path)
    if (-not $text.Contains($old)) { throw "The old hash was not found in $path" }
    [IO.File]::WriteAllText($path, $text.Replace($old, $new), $utf8)
}

if ($Restore) {
    foreach ($item in $backups) {
        if (-not (Test-Path -LiteralPath $item.Backup)) { throw "Backup not found: $($item.Backup)" }
    }
    foreach ($item in $backups) { Copy-Item -LiteralPath $item.Backup -Destination $item.File -Force }
    Write-Host 'Restored the original 4PlayersCoop v2.0.2 plugin and manifests.'
    return
}

if (-not (Test-Path -LiteralPath $Plugin)) { throw "Plugin file not found: $Plugin" }
$newHash = Get-Sha256 $Plugin
$currentHash = Get-Sha256 $installed
if ($currentHash -eq $newHash) {
    Write-Host 'This LAN plugin is already installed.'
    return
}
if ($currentHash -ne $officialHash -and -not $Force) {
    throw "The installed story_probe.asi is not the official v2.0.2 one (sha256 $currentHash). Reinstall 4PlayersCoop v2.0.2, or use -Force."
}
foreach ($file in @($sums, $provenance)) {
    if (-not ([IO.File]::ReadAllText($file)).Contains($currentHash)) {
        throw "$file does not list the installed plugin hash. Reinstall 4PlayersCoop v2.0.2."
    }
}

# Back up the originals once, so -Restore always returns to the official files.
foreach ($item in $backups) {
    if (-not (Test-Path -LiteralPath $item.Backup)) { Copy-Item -LiteralPath $item.File -Destination $item.Backup }
}
Copy-Item -LiteralPath $Plugin -Destination $installed -Force
Update-Hash $sums $currentHash $newHash
Update-Hash $provenance $currentHash $newHash

# Add the LAN settings to coop.ini once. LAN stays off until you use the menu.
if (Test-Path -LiteralPath $iniPath) {
    $ini = [IO.File]::ReadAllText($iniPath)
    if ($ini -notmatch '(?m)^\s*net_mode\s*=') {
        $block = @'

# ---- LAN mode (experimental) ----
# Open the F8 menu, then LAN, to host or join. Everyone in the room uses the same net_code.
#   net_mode = off | host | join   (off: nothing is opened until you use the menu)
net_mode = off
# Address of the host PC (used by "Join saved address" and net_mode = join).
net_host = 192.168.0.10
net_port = 27960
# Name shown to other players (max 15 ASCII characters).
net_name = Player
# Shared room code. Empty means an open room that anyone on the network can join.
net_code = change-me
'@
        [IO.File]::WriteAllText($iniPath, $ini.TrimEnd() + "`r`n" + $block + "`r`n", $utf8)
        Write-Host "Added the LAN settings to $iniPath"
    }
}

Write-Host "Installed the LAN plugin (sha256 $newHash)."
Write-Host 'Edit net_code and net_name in runtime\shvi\coop.ini, then start with Play-Coop.cmd.'
Write-Host 'To undo: powershell -File Install-LanPlugin.ps1 -Restore'
