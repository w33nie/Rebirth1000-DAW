# Runs on an ephemeral Windows release runner under its current user.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$setup = @(Get-ChildItem "$root/dist/*-win64-Setup.exe")
if ($setup.Count -ne 1) { throw 'Expected one freshly built installer' }
$dest = Join-Path $env:RUNNER_TEMP "Rebirth1000-install-$([guid]::NewGuid())"
function RunSetup($file, $arguments) {
    $process = Start-Process -FilePath $file -ArgumentList $arguments -PassThru -Wait -WindowStyle Hidden
    if ($process.ExitCode) { throw "$file exited with $($process.ExitCode)" }
}
RunSetup $setup[0].FullName "/CURRENTUSER /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR=""$dest"" /LOG=""$root/build/install-test.log"""
$installed = Get-Item "$dest/Rebirth1000.exe"
$built = Get-Item "$root/build/Rebirth1000_artefacts/Release/Standalone/Rebirth1000.exe"
if ((Get-FileHash $installed).Hash -ne (Get-FileHash $built).Hash) { throw 'Installed application differs from Release build' }
foreach ($disk in Get-ChildItem "$root/../Mz950/disks/*.hfe") {
    if ((Get-FileHash $disk.FullName).Hash -ne (Get-FileHash "$dest/disks/$($disk.Name)").Hash) { throw "Missing or damaged $disk" }
}
foreach ($name in 'vcruntime140.dll','msvcp140.dll','LICENSE.txt','unins000.exe','disks/DRUMS.hfe') {
    if (!(Test-Path "$dest/$name")) { throw "Missing $name" }
}
$link = Join-Path ([Environment]::GetFolderPath('Programs')) 'Rebirth1000.lnk'
if (!(Test-Path $link)) { throw 'Missing Start Menu shortcut' }
$key = Get-ChildItem HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall | Get-ItemProperty | Where-Object DisplayName -like 'Rebirth1000*'
if (!$key) { throw 'Missing Installed Apps registration' }
$app = Start-Process $installed.FullName -WorkingDirectory $dest -PassThru -WindowStyle Hidden
try {
    if (!$app.WaitForInputIdle(60000) -or $app.HasExited) { throw 'Installed app failed to start' }
    Start-Sleep -Seconds 3
    if ($app.HasExited) { throw "Installed app exited: $($app.ExitCode)" }
} finally {
    if (!$app.HasExited) { Stop-Process -Id $app.Id; $app.WaitForExit() }
}
RunSetup "$dest/unins000.exe" "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG=""$root/build/install-test-uninstall.log"""
if ((Test-Path $installed.FullName) -or (Test-Path $link)) { throw 'Uninstall left application or shortcut' }
Write-Host 'Installed executable and disks match the Release payload. Launch and uninstall passed.'
