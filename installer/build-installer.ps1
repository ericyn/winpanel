# Builds dist\BatteryMonitor-Setup-<version>.exe and dist\BatteryMonitor-<version>-portable.zip.
# Needs: BatteryMonitor.exe already built (make / build.bat) and Inno Setup 6 or 7 installed.
# Optional Authenticode signing: -SignCommand is a signing command line with $f where the file goes, e.g.
#   -SignCommand 'signtool sign /fd sha256 /tr http://time.certum.pl /td sha256 /a $f'
# It signs BatteryMonitor.exe, the setup and its uninstaller. Without it nothing is signed (as before).
param([string]$Version = "1.0.0", [string]$SignCommand = "")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
& (Join-Path $root 'scripts\verify-windows-version.ps1') -ExpectedVersion $Version

if (-not (Test-Path History\BatteryMonitor.History.exe)) { throw "Build the WinUI history viewer first." }
if (-not (Test-Path (Join-Path $root "BatteryMonitor.exe"))) { throw "Build BatteryMonitor.exe first (make or build.bat)." }

if ($SignCommand) {
    if ($SignCommand -notmatch '\$f') { throw "-SignCommand needs `$f where the file name goes." }
    & cmd.exe /c ($SignCommand -replace '\$f', ('"' + (Join-Path $root 'BatteryMonitor.exe') + '"'))
    if ($LASTEXITCODE -ne 0) { throw "Signing BatteryMonitor.exe failed." }
}

$iscc = foreach ($v in 7, 6) {
    foreach ($base in ${env:ProgramFiles(x86)}, $env:ProgramFiles, "$env:LOCALAPPDATA\Programs") { "$base\Inno Setup $v\ISCC.exe" }
}
$iscc = $iscc | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { $iscc = (Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source }
if (-not $iscc) { throw "Inno Setup not found (https://jrsoftware.org/isdl.php)." }
$isccArgs = @("/DAppVersion=$Version")
if ($SignCommand) { $isccArgs += "/DSign", "/Ssign=$SignCommand" }
& $iscc @isccArgs (Join-Path $PSScriptRoot "BatteryMonitor.iss")
if ($LASTEXITCODE -ne 0) { throw "ISCC failed." }

# Portable zip: same files, no installer.
$stage = Join-Path $root "build\portable"
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item BatteryMonitor.exe, installer\THIRD_PARTY_NOTICES.txt $stage
Copy-Item History $stage -Recurse -Exclude *.pdb
Copy-Item LICENSE (Join-Path $stage "LICENSE.txt")
Compress-Archive -Path "$stage\*" -DestinationPath "dist\BatteryMonitor-$Version-portable.zip" -Force
# Checksums of what the app can install or users download. The maintainer signs this file on their own
# PC (scripts\sign-release.ps1) and uploads SHA256SUMS.txt.sig; the app only installs a signed setup.
# sha256sum format with LF line ends, so `sha256sum -c SHA256SUMS.txt` also works.
$sums = foreach ($name in "BatteryMonitor-Setup-$Version.exe", "BatteryMonitor-$Version-portable.zip") {
    "$((Get-FileHash (Join-Path 'dist' $name) -Algorithm SHA256).Hash.ToLower())  $name"
}
[IO.File]::WriteAllText((Join-Path $root 'dist\SHA256SUMS.txt'), (($sums -join "`n") + "`n"), (New-Object Text.UTF8Encoding($false)))
Write-Host "Done: dist\BatteryMonitor-Setup-$Version.exe, dist\BatteryMonitor-$Version-portable.zip and dist\SHA256SUMS.txt"
