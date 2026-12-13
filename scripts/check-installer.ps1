# Installs Argo with its installer the way a person would (for them alone, no administrator prompt), checks that
# Windows now knows it as a browser, opens a page file through it as Windows would, runs Set as Default Browser,
# then uninstalls it and checks that it's gone. Used by the Windows build.
#
#   scripts\check-installer.ps1 build\installer\ArgoSetup.exe
param([Parameter(Mandatory = $true)][string]$Setup)
$ErrorActionPreference = "Stop"
$failures = @()
function Fail($text) { $script:failures += $text; Write-Host "installer check: $text" }

# Install, silently, for this user.
$install = Start-Process (Resolve-Path $Setup).Path -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CURRENTUSER" -PassThru -Wait
if ($install.ExitCode -ne 0) { throw "the installer ended with $($install.ExitCode)" }
$app = Join-Path $env:LOCALAPPDATA "Programs\Argo"
$exe = Join-Path $app "argo.exe"
foreach ($file in @("argo.exe", "libcef.dll", "ArgoCoreC.dll", "icudtl.dat")) {
  if (-not (Test-Path (Join-Path $app $file))) { Fail "$file wasn't installed" }
}
if (Get-ChildItem $app -Recurse -Include *.pdb, *_tests.exe, argocore_tests.exe -ErrorAction SilentlyContinue) {
  Fail "the install has the build's test or debug files"
}

# Registered with Windows as a browser.
function Value($key, $name) { (Get-ItemProperty -Path $key -Name $name -ErrorAction SilentlyContinue).$name }
if ((Value "HKCU:\Software\RegisteredApplications" "Argo") -ne "Software\Clients\StartMenuInternet\Argo\Capabilities") {
  Fail "Argo isn't in RegisteredApplications"
}
if ((Value "HKCU:\Software\Clients\StartMenuInternet\Argo\Capabilities\URLAssociations" "https") -ne "ArgoHTML") {
  Fail "Argo doesn't offer to open https links"
}
$open = Value "HKCU:\Software\Classes\ArgoHTML\shell\open\command" "(default)"
if ($open -ne "`"$exe`" `"%1`"") { Fail "ArgoHTML opens '$open'" }

# A page file, opened as Windows opens it (the path as the argument), then Set as Default Browser from the bar.
$data = Join-Path ([System.IO.Path]::GetTempPath()) "argo-install-data"
$result = Join-Path ([System.IO.Path]::GetTempPath()) "argo-install-result.txt"
$page = Join-Path ([System.IO.Path]::GetTempPath()) "argo install page.html"
Remove-Item $data -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $result -Force -ErrorAction SilentlyContinue
[System.IO.File]::WriteAllText($page, '<!doctype html><title>Installed</title><p>Opened from a file</p>')
$env:ARGO_DATA_DIR = $data
$env:ARGO_CHECK_FILE = $result
$env:ARGO_CHECK_LINGER = "15"
$argo = Start-Process $exe -ArgumentList "`"$page`"" -PassThru
Start-Sleep 12
$shell = New-Object -ComObject WScript.Shell
$null = $shell.AppActivate($argo.Id)
Start-Sleep 1
$shell.SendKeys("{F6}"); Start-Sleep 2
$shell.SendKeys("default browser{ENTER}"); Start-Sleep 3
$deadline = (Get-Date).AddSeconds(60)
while (-not (Test-Path $result) -and (Get-Date) -lt $deadline) { Start-Sleep 1 }
if (-not $argo.WaitForExit(40000)) { $argo.Kill(); Write-Host "installer check: Argo was still running" }
Remove-Item Env:ARGO_DATA_DIR, Env:ARGO_CHECK_FILE, Env:ARGO_CHECK_LINGER -ErrorAction SilentlyContinue
$log = Join-Path $data "argo.log"
if (Test-Path $log) { Get-Content $log | Select-String "check: |argocore: " | ForEach-Object { Write-Host "installed: $($_.Line)" } }
$loaded = if (Test-Path $result) { (Get-Content $result -Raw).Trim() } else { "" }
Write-Host "installed: $loaded"
if ($loaded -notlike "loaded * file:///*argo%20install%20page.html") { Fail "the page file didn't open: '$loaded'" }
if (-not ((Test-Path $log) -and (Select-String -Path $log -SimpleMatch "check: default browser: choose, registered, settings ms-settings:defaultapps?registeredAppUser=Argo" -Quiet))) {
  Fail "Set as Default Browser didn't offer Windows' Default apps for the installed Argo"
}

# Uninstall: the app and its registration go; Argo's data stays.
$uninstaller = Join-Path $app "unins000.exe"
$remove = Start-Process $uninstaller -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART" -PassThru -Wait
if ($remove.ExitCode -ne 0) { Fail "the uninstaller ended with $($remove.ExitCode)" }
Start-Sleep 3
if (Test-Path $exe) { Fail "argo.exe is still there" }
if (Value "HKCU:\Software\RegisteredApplications" "Argo") { Fail "Argo is still in RegisteredApplications" }
if (Test-Path "HKCU:\Software\Clients\StartMenuInternet\Argo") { Fail "Argo is still a browser Windows knows" }
if (Test-Path "HKCU:\Software\Classes\ArgoHTML") { Fail "ArgoHTML is still there" }
if (-not (Test-Path $data)) { Fail "uninstalling took Argo's data" }

if ($failures) { throw ($failures -join "; ") }
Write-Host "installer check: installed, registered, opened a page file, offered Default apps, uninstalled"
