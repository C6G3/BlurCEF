# Builds the plugin and puts everything the game needs into the folder dist: the plugin, the browser that draws the pages, the window test_html_menu,
# and the ASI loader that loads it all.
#
#   .\build.ps1           only build. The first time it downloads 130 MB: the Chromium Embedded Framework
#   .\build.ps1 -Test     also try everything that works without the game
#   .\build.ps1 -Cef ...  with a framework that is on this PC already: the folder it was unpacked into
#
# Needs Visual Studio 2022 with "Desktop development with C++".

param([switch]$Test, [string]$Cef)
$ErrorActionPreference = "Stop"
$project = $PSScriptRoot
$build = Join-Path $project "build"

function Find-CMake {
    $onPath = Get-Command cmake -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $found = & $vswhere -latest -products * -find "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
        if ($found) { return @($found)[0] }
    }
    throw "CMake was not found. Add 'C++ CMake tools for Windows' in the Visual Studio Installer."
}
$cmake = Find-CMake

# The half in the game: 32 bits, like the game.
Push-Location $project
try {
    & $cmake --preset release
    if ($LASTEXITCODE -ne 0) { throw "CMake could not prepare the build." }
    & $cmake --build --preset release
    if ($LASTEXITCODE -ne 0) { throw "The build failed." }
}
finally {
    Pop-Location
}

# The browser beside it: 64 bits.
if (-not $Cef) { $Cef = & (Join-Path $project "tools\get_cef.ps1") -CMake $cmake }
& $cmake -S (Join-Path $project "browser") -B (Join-Path $build "browser") -G "Visual Studio 17 2022" -A x64 "-DCEF_ROOT=$($Cef.Replace('\', '/'))" -Wno-dev
if ($LASTEXITCODE -ne 0) { throw "CMake could not prepare the browser." }
& $cmake --build (Join-Path $build "browser") --config Release --parallel --target BlurCef
if ($LASTEXITCODE -ne 0) { throw "The browser doesn't build." }

$dist = Join-Path $project "dist"
if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
$browser = Join-Path $dist "scripts\BlurCef"
New-Item (Join-Path $browser "locales") -ItemType Directory | Out-Null
Copy-Item (Join-Path $build "src\Release\BlurCef.asi") (Join-Path $dist "scripts")
Copy-Item (Join-Path $project "scripts\*") (Join-Path $dist "scripts") -Recurse
& (Join-Path $project "tools\get_loader.ps1") -Folder $dist

# Only what it uses. It draws in ordinary memory, so all that is for the graphics card stays out.
Copy-Item (Join-Path $build "browser\Release\BlurCef.dll") $browser
Copy-Item "$Cef\Release\bootstrap.exe" (Join-Path $browser "BlurCef.exe") # it loads the DLL that is called like itself
foreach ($file in "libcef.dll", "chrome_elf.dll", "v8_context_snapshot.bin") {
    Copy-Item "$Cef\Release\$file" $browser
}
foreach ($file in "icudtl.dat", "resources.pak", "chrome_100_percent.pak", "locales\en-US.pak") {
    Copy-Item "$Cef\Resources\$file" (Join-Path $browser $file)
}
Copy-Item "$Cef\LICENSE.txt" (Join-Path $browser "LICENSE of the Chromium Embedded Framework.txt")
Copy-Item "$Cef\CREDITS.html" (Join-Path $browser "LICENSES of Chromium.html")
Write-Host "`nReady: $dist"

if ($Test) {
    $tests = Join-Path $build "tests\Release"
    $pages = Join-Path $project "tests\pages"
    & "$tests\browser_test.exe" $browser $pages "$build\test.raw" start # Windows looks through new programs before the first start
    & "$tests\browser_test.exe" $browser $pages "$build\test.raw"
    $failed = $LASTEXITCODE
    if ($failed -eq 0) {
        & "$tests\windows_test.exe" $browser $pages "$build\windows.raw"
        $failed = $LASTEXITCODE
    }
    foreach ($program in "files_test", "stream_test", "map_test") { # ($test would be the switch -Test)
        if ($failed -eq 0) {
            & "$tests\$program.exe"
            $failed = $LASTEXITCODE
        }
    }
    # What the browser has kept of these pages belongs to nobody.
    Get-Process BlurCef -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$browser\*" } | Wait-Process -Timeout 20
    Remove-Item (Join-Path $browser "cache*") -Recurse
    exit $failed
}
