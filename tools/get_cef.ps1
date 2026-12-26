# Gets the Chromium Embedded Framework, which the browser half is made of, and returns the folder it is in.
#
#   $cef = .\tools\get_cef.ps1 -CMake <cmake.exe>
#
# This is an official build, unchanged; the checksum makes sure of that. It is 130 MB to download, once.

param([Parameter(Mandatory)][string]$CMake)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue" # the download takes much longer with a progress bar

$name = "cef_binary_150.0.26+g3457369+chromium-150.0.7871.323_windows64_minimal" # the one the plugin was tried with in the game
$checksum = "C9A56B734303C9958177CB2D64A8CFCA3995E19A28CBCFABE586A2D9E69E5AC9"

$cache = Join-Path (Split-Path $PSScriptRoot) "build\cef"
$folder = Join-Path $cache $name
if (-not (Test-Path (Join-Path $folder "Release\libcef.dll"))) {
    New-Item $cache -ItemType Directory -Force | Out-Null
    $archive = Join-Path $cache "$name.tar.xz"
    if (-not (Test-Path $archive)) {
        Invoke-WebRequest ("https://cef-builds.spotifycdn.com/" + $name.Replace("+", "%2B") + ".tar.xz") -OutFile $archive -UseBasicParsing
    }
    if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne $checksum) {
        Remove-Item $archive
        throw "The download of the Chromium Embedded Framework isn't what it should be. Try again."
    }
    Push-Location $cache
    try {
        & $CMake -E tar xf $archive | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "The Chromium Embedded Framework can't be unpacked." }
    }
    finally {
        Pop-Location
    }
    Remove-Item $archive
}
$folder
