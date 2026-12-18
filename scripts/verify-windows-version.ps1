param([Parameter(Mandatory = $true)][string]$ExpectedVersion)
$ErrorActionPreference = 'Stop'
if ($ExpectedVersion -notmatch '^\d+\.\d+\.\d+$') { throw 'ExpectedVersion must be MAJOR.MINOR.PATCH.' }
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'WinPanel.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw 'Build WinPanel.exe first (make or build.bat).' }
$info = [Diagnostics.FileVersionInfo]::GetVersionInfo($exe)
if ($info.ProductName -ne 'WinPanel' -or $info.OriginalFilename -ne 'WinPanel.exe') {
    throw 'Incorrect WinPanel executable identity.'
}
$numeric = '{0}.{1}.{2}' -f $info.FileMajorPart, $info.FileMinorPart, $info.FileBuildPart
if ($numeric -ne $ExpectedVersion -or $info.ProductVersion -ne $ExpectedVersion -or $info.FileVersion -ne $ExpectedVersion) {
    throw "Executable version mismatch: expected $ExpectedVersion, found $($info.FileVersion) / $($info.ProductVersion). Rebuild before packaging."
}
Write-Output "Executable version verified: $ExpectedVersion"
