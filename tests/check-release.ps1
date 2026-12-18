# Verify exactly the files users download. Local checks never install or start the taskbar process.
param([Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$dist = Join-Path $root 'dist'
$setup = "WinPanel-Setup-$Version.exe"
$zip = "WinPanel-$Version-portable.zip"
$sums = Get-Content -LiteralPath (Join-Path $dist 'SHA256SUMS.txt')
foreach ($name in $setup, $zip) {
    $hash = (Get-FileHash -LiteralPath (Join-Path $dist $name) -Algorithm SHA256).Hash
    if ("$hash  $name" -notin $sums) { throw "Checksum mismatch for $name" }
}
$info = (Get-Item -LiteralPath (Join-Path $dist $setup)).VersionInfo
if ($info.ProductName.Trim() -ne 'WinPanel' -or $info.ProductVersion.Trim() -ne $Version) { throw 'Incorrect installer metadata' }
$bytes = (Get-Item -LiteralPath (Join-Path $dist $setup)).Length
Write-Output "Installer size: $bytes bytes"
if ($bytes -gt 24000000) { throw 'Installer exceeds 24 MB. Check trimming and bundled Windows App SDK components.' }

Add-Type -AssemblyName System.IO.Compression.FileSystem
$stage = Join-Path $root ('build\check release ' + [guid]::NewGuid().ToString('N'))
[IO.Compression.ZipFile]::ExtractToDirectory((Join-Path $dist $zip), $stage)
try {
    $monitor = Get-Item -LiteralPath (Join-Path $stage 'WinPanel.exe')
    if ($monitor.VersionInfo.ProductVersion -ne $Version -or $monitor.VersionInfo.ProductName -ne 'WinPanel') {
        throw 'Incorrect portable product or version'
    }
    $viewer = Get-Item -LiteralPath (Join-Path $stage 'History\WinPanel.History.exe')
    if ($viewer.VersionInfo.ProductName -ne 'WinPanel' -or $viewer.VersionInfo.FileVersion -ne "$Version.0") {
        throw 'Incorrect viewer product or version'
    }
    # The history footer displays the managed assembly version.
    $assembly = [Reflection.AssemblyName]::GetAssemblyName((Join-Path $stage 'History\WinPanel.History.dll'))
    if ($assembly.Version.ToString(3) -ne $Version) { throw 'Incorrect history footer version' }
    foreach ($file in 'LICENSE.txt', 'THIRD_PARTY_NOTICES.txt', 'History\coreclr.dll', 'History\footer.svg', 'History\slxm-label.svg',
             'History\Microsoft.ui.xaml.dll', 'History\Microsoft.WindowsAppRuntime.dll') {
        if (!(Test-Path -LiteralPath (Join-Path $stage $file))) { throw "ZIP missing $file" }
    }
    if (Get-ChildItem -LiteralPath $stage -Filter *.pdb -Recurse) { throw 'ZIP includes debug symbols' }

    # The test starts WinUI with synthetic readings and exits without creating a visible window.
    $start = [Diagnostics.ProcessStartInfo]::new((Join-Path $stage 'History\WinPanel.History.exe'), '--test')
    $start.UseShellExecute = $false
    $start.WorkingDirectory = $stage
    $start.EnvironmentVariables['DOTNET_ROOT'] = Join-Path $stage 'absent'
    $start.EnvironmentVariables['DOTNET_HOST_TRACE'] = '1'
    $trace = Join-Path $stage 'runtime.log'
    $start.EnvironmentVariables['DOTNET_HOST_TRACEFILE'] = $trace
    $viewer = [Diagnostics.Process]::Start($start)
    if (!$viewer.WaitForExit(30000)) { $viewer.Kill(); throw 'History test timed out' }
    if ($viewer.ExitCode) { throw "History failed with exit code $($viewer.ExitCode)" }
    if (!(Select-String -SimpleMatch -LiteralPath $trace -Pattern "CoreCLR path = '$stage\History\coreclr.dll'")) {
        throw 'History did not use the bundled .NET runtime'
    }
    Write-Output 'Release checks passed. The extracted viewer started with local .NET and WinUI.'
} finally {
    if ((Resolve-Path -LiteralPath $stage).Path -eq $stage -and
        (Split-Path $stage -Parent) -eq (Join-Path $root 'build') -and
        !(Get-Item -LiteralPath $stage).LinkType) {
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
}
