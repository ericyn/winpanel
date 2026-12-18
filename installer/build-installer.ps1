# Builds dist\BatteryMonitor-Setup-<version>.exe and dist\BatteryMonitor-<version>-portable.zip.
# Needs: BatteryMonitor.exe already built (make / build.bat) and Inno Setup 6 or 7 installed.
# Optional Authenticode signing: -SignCommand is a signing command line with $f where the file goes, e.g.
#   -SignCommand 'signtool sign /fd sha256 /tr http://time.certum.pl /td sha256 /a $f'
# It signs both app executables, the setup and its uninstaller. Without it nothing is signed (as before).
param([Parameter(Mandatory)][string]$Version, [string]$SignCommand = "")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
& (Join-Path $root 'scripts\verify-windows-version.ps1') -ExpectedVersion $Version

$required = @(
    'BatteryMonitor.History.exe', 'BatteryMonitor.History.dll', 'BatteryMonitor.History.pri',
    'BatteryMonitor.History.runtimeconfig.json', 'App.xbf', 'HistoryWindow.xbf', 'battery-monitor.ico', 'footer.svg', 'slxm-label.svg',
    'hostfxr.dll', 'hostpolicy.dll', 'coreclr.dll', 'System.Private.CoreLib.dll',
    'Microsoft.WindowsAppRuntime.dll', 'Microsoft.ui.xaml.dll', 'Microsoft.UI.Xaml.Controls.pri',
    'Licenses\dotnet\LICENSE.TXT', 'Licenses\dotnet\THIRD-PARTY-NOTICES.TXT',
    'Licenses\WindowsAppSDK\license.txt', 'Licenses\WindowsAppSDK\NOTICE.txt'
)
foreach ($file in $required) {
    if (!(Test-Path -LiteralPath "History\$file" -PathType Leaf)) { throw "Missing History\$file. Publish the self-contained viewer first." }
}
$config = Get-Content -Raw History\BatteryMonitor.History.runtimeconfig.json | ConvertFrom-Json
if ('Microsoft.NETCore.App' -notin $config.runtimeOptions.includedFrameworks.name) { throw 'History requires bundled .NET.' }
if ($config.runtimeOptions.configProperties.'System.Runtime.CompilerServices.RuntimeFeature.IsDynamicCodeSupported' -ne $false) {
    throw 'Rebuild History with generated WinRT bindings before packaging.'
}
foreach ($file in 'DirectML.dll', 'onnxruntime.dll', 'Microsoft.Windows.Widgets.dll') {
    if (Test-Path -LiteralPath "History\$file") {
        throw "Found stale runtime file History\$file. Publish into a clean History directory."
    }
}
$viewer = (Get-Item History\BatteryMonitor.History.exe).VersionInfo
if ($viewer.FileVersion -ne "$Version.0") { throw "Rebuild the viewer for version $Version." }

$iscc = foreach ($v in 7, 6) {
    foreach ($base in ${env:ProgramFiles(x86)}, $env:ProgramFiles, "$env:LOCALAPPDATA\Programs") { "$base\Inno Setup $v\ISCC.exe" }
}
$iscc = $iscc | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { $iscc = (Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source }
if (-not $iscc) { throw "Inno Setup not found (https://jrsoftware.org/isdl.php)." }

Add-Type -AssemblyName System.IO.Compression.FileSystem
$dist = (New-Item -ItemType Directory -Force -Path dist).FullName
$stage = Join-Path $root ('build\payload-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    Copy-Item BatteryMonitor.exe, installer\THIRD_PARTY_NOTICES.txt $stage
    Copy-Item LICENSE (Join-Path $stage 'LICENSE.txt')
    Copy-Item History $stage -Recurse -Exclude *.pdb
    $isccArgs = @('/Q', "/DAppVersion=$Version", "/DPayload=$stage")
    if ($SignCommand) {
        if (!$SignCommand.Contains('$f')) { throw 'SignCommand needs the $f file placeholder.' }
        foreach ($name in 'BatteryMonitor.exe', 'History\BatteryMonitor.History.exe') {
            $exe = Join-Path $stage $name
            & cmd.exe /c ($SignCommand.Replace('$f', ('"' + $exe + '"')))
            if ($LASTEXITCODE) { throw "Signing $name failed." }
        }
        $isccArgs += '/DSign', "/Ssign=$SignCommand"
    }
    & $iscc @isccArgs (Join-Path $PSScriptRoot 'BatteryMonitor.iss')
    if ($LASTEXITCODE) { throw 'ISCC failed.' }

    $zip = "BatteryMonitor-$Version-portable.zip"
    $setup = "BatteryMonitor-Setup-$Version.exe"
    $archive = Join-Path $dist $zip
    if (Test-Path -LiteralPath $archive) { Remove-Item -LiteralPath $archive }
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, $archive)
    $sums = foreach ($name in $setup, $zip) {
        $hash = (Get-FileHash -LiteralPath (Join-Path $dist $name) -Algorithm SHA256).Hash
        "$($hash.ToLowerInvariant())  $name"
    }
    [IO.File]::WriteAllLines((Join-Path $dist 'SHA256SUMS.txt'), $sums, [Text.Encoding]::ASCII)
    $sums
} finally {
    if ((Resolve-Path -LiteralPath $stage).Path -eq $stage -and
        (Split-Path $stage -Parent) -eq (Join-Path $root 'build') -and
        !(Get-Item -LiteralPath $stage).LinkType) {
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
}
