param([string]$Iscc)
$ErrorActionPreference = 'Stop'

if (-not $Iscc) {
    $Iscc = (Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source
    if (-not $Iscc) {
        $Iscc = @(
            "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
            "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
        ) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    }
}
if (-not $Iscc) { throw 'Install Inno Setup 6.3 or later, or pass -Iscc with the path to ISCC.exe.' }

& "$PSScriptRoot\build-native.ps1"
& "$PSScriptRoot\artifacts\native\Glide.Tests.exe"
if ($LASTEXITCODE -ne 0) { throw 'Glide tests failed.' }

$version = [version](Get-Item "$PSScriptRoot\artifacts\native\Glide.exe").VersionInfo.ProductVersion
if ($version.Revision -ne 0) { throw 'Use a four-part manifest version ending in .0.' }
$release = $version.ToString(3)
& $Iscc /Qp "/DAppVersion=$release" "$PSScriptRoot\installer\Glide.iss"
if ($LASTEXITCODE -ne 0) { throw 'Installer compilation failed.' }

$output = Join-Path $PSScriptRoot 'artifacts\release'
$file = Get-Item "$output\Glide-Setup-x64.exe"
if ([version]$file.VersionInfo.FileVersion -ne $version) { throw 'Installer version mismatch.' }
$hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  $($file.Name)" | Set-Content -LiteralPath "$output\SHA256SUMS.txt" -Encoding ascii
Write-Output "Glide $release installer: $($file.FullName)"
