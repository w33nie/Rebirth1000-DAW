<#
    Rebirth1000 - based on MzDebirth, created by Simon Moscrop
    Free software under the GNU AGPL v3; see LICENSE.

    Build the rack, after holding the sequencer to its checks.

        .\build.ps1             the sequencer check, then the standalone app
        .\build.ps1 -NoApp      the check only
        .\build.ps1 -Release    and the files a release attaches, into dist\: the installer,
                                and a zip of the app with the 950's disks

    The engines are compiled from their own repositories, beside this one - ..\Mz101,
    ..\Mz303, ..\Mz950, ..\Mz7, ..\MzPCF and ..\MzPCD - and JUCE from ..\JUCE.

    cl.exe is never on the PATH - vswhere says where Visual Studio is, and cmake comes from
    the PATH or from inside Visual Studio.
#>
param(
    [switch]$NoApp,
    [switch]$Release
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    Write-Error "No Visual Studio found. Install VS Community with 'Desktop development with C++'."
}

$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
                     -property installationPath
if (-not $vsPath) {
    Write-Error "Visual Studio is installed but the C++ tools are not. Add 'Desktop development with C++'."
}

$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $bundled = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if (Test-Path $bundled) { $cmake = $bundled }
}
if (-not $cmake) { Write-Error "No cmake on the PATH and none inside Visual Studio." }

$buildDir = Join-Path $root "build"

if (-not (Test-Path (Join-Path $buildDir "CMakeCache.txt"))) {
    Write-Host "configuring $buildDir (first time)"
    & $cmake -S $root -B $buildDir
    if ($LASTEXITCODE -ne 0) { Write-Error "cmake configure failed" }
}

# ---------------------------------------------------------------- the sequencer check

Write-Host "building the sequencer check"
& $cmake --build $buildDir --config Release --target SeqCheck -- /m /v:minimal 2>&1 |
    Where-Object { $_ -match "error|warning C" }
if ($LASTEXITCODE -ne 0) { Write-Error "the sequencer check did not build" }

& (Join-Path $buildDir "Release\SeqCheck.exe")
if ($LASTEXITCODE -ne 0) { Write-Error "the sequencer failed its checks - not building an app around it" }

if ($NoApp) { exit 0 }

# ---------------------------------------------------------------- the app

Write-Host ""
Write-Host "building the standalone"

# JUCE writes the Windows version resource once and never again, so when CMakeLists.txt has
# changed since, the old one is thrown away here.
$cmakeListsPath = Join-Path $root "CMakeLists.txt"
$rc = Join-Path $buildDir "Rebirth1000_artefacts\JuceLibraryCode\Rebirth1000_resources.rc"
if ((Test-Path $rc) -and (Get-Item $rc).LastWriteTime -lt (Get-Item $cmakeListsPath).LastWriteTime) {
    Remove-Item $rc
}

& $cmake --build $buildDir --config Release --target Rebirth1000_Standalone -- /m /v:minimal 2>&1 |
    Where-Object { $_ -match "error|warning C" }
if ($LASTEXITCODE -ne 0) { Write-Error "the app build failed" }

# Report what is on disk, and when it was written, rather than that the build returned zero.
$exe = Join-Path $buildDir "Rebirth1000_artefacts\Release\Standalone\Rebirth1000.exe"
if (-not (Test-Path $exe)) { Write-Error "expected $exe and it is not there" }

$newest = Get-ChildItem (Join-Path $root "Source") -Recurse -Include *.cpp, *.h |
          Sort-Object LastWriteTime -Descending | Select-Object -First 1
$f = Get-Item $exe
$stale = $f.LastWriteTime -lt $newest.LastWriteTime
Write-Host ""
Write-Host ("ok  -  {0,-14} {1,7} KB   {2}{3}" -f $f.Name, [math]::Round($f.Length / 1KB), $f.LastWriteTime,
            $(if ($stale) { "   *** OLDER THAN $($newest.Name) ***" } else { "" })) `
           -ForegroundColor $(if ($stale) { "Red" } else { "Green" })
if ($stale) { Write-Error "the app is older than the sources it was built from" }

if (-not $Release) { exit 0 }

& (Join-Path $root "installer/package-windows.ps1")
