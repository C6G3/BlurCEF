# Copies the plugin into your Blur folder, or takes it out again.
#
#   .\install.ps1 -Game "[game folder]"             the folder where Blur.exe is
#   .\install.ps1 -Game "[game folder]" -Remove     takes it out
#
# Next to Blur.exe, only the folder "scripts" is touched, and winmm.dll when there is none that works.

param(
    [Parameter(Mandatory)][string]$Game,
    [switch]$Remove
)
$ErrorActionPreference = "Stop"

function Stop-With([string]$Message) {
    Write-Host $Message -ForegroundColor Red
    exit 1
}

# 32 or 64, for an .exe, .dll or .asi file. A 32-bit game can't load a 64-bit plugin.
function Get-Bits([string]$File) {
    $bytes = [IO.File]::ReadAllBytes($File)
    $header = [BitConverter]::ToInt32($bytes, 0x3C)
    if ([BitConverter]::ToUInt16($bytes, $header + 4) -eq 0x14C) { 32 } else { 64 }
}

if (-not (Test-Path (Join-Path $Game "Blur.exe"))) {
    Stop-With "There is no Blur.exe in $Game. Give the right folder with -Game."
}
$folder = (Resolve-Path $Game).Path.TrimEnd("\") + "\"
if (Get-Process | Where-Object { $_.Path -and $_.Path.StartsWith($folder, "OrdinalIgnoreCase") }) {
    Stop-With "Blur is running. Close it first."
}
$scripts = Join-Path $Game "scripts"

if ($Remove) {
    foreach ($name in "BlurCef.asi", "BlurCef.json", "BlurCef.log", "BlurCef", "BlurScriptHook\test_html_menu.lua", "BlurScriptHook\test_html_menu") {
        $file = Join-Path $scripts $name
        if (Test-Path $file) {
            Remove-Item $file -Recurse
            Write-Host "removed  $file"
        }
    }
    exit 0
}

$source = Join-Path $PSScriptRoot "dist\scripts"
if (-not (Test-Path (Join-Path $source "BlurCef.asi"))) {
    Stop-With "There is nothing to install yet. Run .\build.ps1 first."
}
New-Item $scripts -ItemType Directory -Force | Out-Null
Copy-Item "$source\*" $scripts -Recurse -Force
Write-Host "copied   $(Join-Path $scripts 'BlurCef.asi'), and the folder BlurCef"

$loader = Join-Path $Game "winmm.dll" # what loads plugins into the game. A 64-bit one can't
if ((Test-Path $loader) -and (Get-Bits $loader) -eq 32) {
    Write-Host "kept     $loader"
}
else {
    Copy-Item (Join-Path $PSScriptRoot "dist\winmm.dll") $loader -Force
    Write-Host "copied   $loader"
}
Write-Host "`nStart Blur. F9 opens the window test_html_menu; that needs the plugin BlurScriptHook, 0.11 or newer."
