# Package the Release binary built in this checkout with its app-local runtime.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$build = Join-Path $root 'build'
$dist = Join-Path $root 'dist'
if ((Get-Content "$root/CMakeLists.txt" -Raw) -notmatch 'project\(Rebirth1000 VERSION (\d+\.\d+\.\d+)') { throw 'Missing project version' }
$version = $Matches[1]
$exe = Get-Item "$build/Rebirth1000_artefacts/Release/Standalone/Rebirth1000.exe"
if ($exe.VersionInfo.ProductVersion -notmatch "^$([regex]::Escape($version))(\.0)?$") { throw "Unexpected executable version: $($exe.VersionInfo.ProductVersion)" }
$cache = Get-Content "$build/CMakeCache.txt" | Where-Object { $_ -match '^MZ950_PATH:PATH=' }
$disks = Join-Path ($cache -replace '^MZ950_PATH:PATH=', '') 'disks'
if (!(Test-Path "$disks/DRUMS.hfe")) { throw 'Missing factory drum disk' }

$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$crt = Get-ChildItem "$vs/VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT" -Directory | Sort-Object { [version]$_.Parent.Parent.Name } -Descending | Select-Object -First 1
if (!$crt -or !(Test-Path "$($crt.FullName)/vcruntime140.dll")) { throw 'Missing redistributable x64 VC runtime' }
$iscc = (Get-Command iscc -ErrorAction SilentlyContinue).Source
if (!$iscc) {
    $iscc = @("$([Environment]::GetFolderPath('ProgramFilesX86'))/Inno Setup 6/ISCC.exe", "$env:LOCALAPPDATA/Programs/Inno Setup 6/ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (!$iscc) { throw 'Inno Setup 6 is required' }
& $iscc /Qp "/DAppVersion=$version" "/DDisks=$disks" "/DCrt=$($crt.FullName)" "$PSScriptRoot/Rebirth1000.iss"
if ($LASTEXITCODE) { throw 'Inno Setup failed' }
$setup = Get-Item "$dist/Rebirth1000-$version-win64-Setup.exe"
if (!$setup.Length) { throw 'Empty installer' }
$hash = (Get-FileHash $setup.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content "$($setup.FullName).sha256" "$hash  $($setup.Name)" -Encoding ascii

$stage = New-Item -ItemType Directory -Path "$build/portable-$([guid]::NewGuid())"
New-Item -ItemType Directory "$stage/disks" | Out-Null
Copy-Item $exe.FullName $stage.FullName
Copy-Item "$disks/*.hfe" "$stage/disks"
Copy-Item "$($crt.FullName)/*.dll" $stage.FullName
Copy-Item "$root/LICENSE" $stage.FullName
Set-Content "$stage/README.txt" ((Get-Content "$PSScriptRoot/README.txt" -Raw).Replace('@VERSION@',$version))
Compress-Archive "$stage/*" "$dist/Rebirth1000-$version-win64.zip" -Force
Remove-Item -LiteralPath $stage.FullName -Recurse -Force
Write-Host "$($setup.Name)  $($setup.Length) bytes  SHA256 $hash"
