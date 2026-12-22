# Run only on a disposable Windows runner with a fresh user profile.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$setup = "$root\artifacts\release\Glide-Setup-x64.exe"
$app = "$env:LOCALAPPDATA\Programs\Glide\Glide.exe"
$settings = "$env:LOCALAPPDATA\Glide\settings.ini"
$entry = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\YASH-ai-bit.Glide_is1'
$start = Join-Path ([Environment]::GetFolderPath('Programs')) 'Glide.lnk'
$desktop = Join-Path ([Environment]::GetFolderPath('DesktopDirectory')) 'Glide.lnk'

if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or (Get-Process Glide -ErrorAction SilentlyContinue)) {
    throw 'Use a clean GitHub-hosted runner for the installation test.'
}
foreach ($path in (Split-Path $app), $entry, $start, $desktop, $settings) {
    if (Test-Path -LiteralPath $path) { throw "Already exists: $path" }
}

function Invoke-GlideSetup([string]$Path, [string]$Options) {
    $process = Start-Process -FilePath $Path -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART $Options" -WindowStyle Hidden -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "$Path exited with $($process.ExitCode)" }
}

Invoke-GlideSetup $setup
if ((Get-FileHash $app).Hash -ne (Get-FileHash "$root\artifacts\native\Glide.exe").Hash) {
    throw 'Installed executable differs from the native build.'
}
$version = [version](Get-Item $app).VersionInfo.ProductVersion
if ((Get-ItemProperty $entry).DisplayVersion -ne $version.ToString(3)) { throw 'Incorrect Installed apps version.' }
$shell = New-Object -ComObject WScript.Shell
if ($shell.CreateShortcut($start).TargetPath -ne $app -or (Test-Path $desktop)) { throw 'Unexpected shortcuts.' }

Write-Output "Launching installed Glide $version"
$process = Start-Process -FilePath $app -ArgumentList '--tray' -WindowStyle Hidden -PassThru
if (-not $process.WaitForInputIdle(10000)) { throw 'Glide did not start.' }
if ($process.MainWindowHandle -ne 0) { throw 'Tray launch unexpectedly showed a window.' }
$second = Start-Process -FilePath $app -WindowStyle Hidden -PassThru
if (!$second.WaitForExit(5000) -or $second.ExitCode -ne 0) { throw 'Second launch did not hand off.' }
for ($i = 0; $i -lt 50 -and !$process.MainWindowHandle; $i++) {
    Start-Sleep -Milliseconds 100
    $process.Refresh()
}
if (!$process.MainWindowHandle) { throw 'Second launch did not reveal the hidden controls.' }
Write-Output 'PASS: relaunch restores the original hidden window'
Push-Location (Split-Path $app)
try {
    & "$root\artifacts\native\Glide.Tests.exe" --stop-running
    if ($LASTEXITCODE -ne 0 -or !$process.WaitForExit(5000) -or $process.ExitCode -ne 0) {
        throw 'Installed Glide did not exit cleanly.'
    }
} finally { Pop-Location }

$saved = (Get-FileHash $settings).Hash
Invoke-GlideSetup $setup '/TASKS=desktopicon'
if ($shell.CreateShortcut($desktop).TargetPath -ne $app) { throw 'Missing desktop shortcut.' }
if ((Get-FileHash $settings).Hash -ne $saved) { throw 'Reinstall changed preferences.' }
Invoke-GlideSetup ((Get-ItemProperty $entry).UninstallString.Trim('"'))
foreach ($path in $app, $entry, $start, $desktop) {
    if (Test-Path -LiteralPath $path) { throw "Left behind after uninstall: $path" }
}
if ((Get-FileHash $settings).Hash -ne $saved) { throw 'Uninstall changed preferences.' }
Write-Output 'PASS: per-user install, shortcuts, launch, reinstall, uninstall and preferences'
