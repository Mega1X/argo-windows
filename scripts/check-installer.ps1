# Installs Argo with its installer the way a person would (for them alone, no administrator prompt), checks that
# the installer, the installed argo.exe and Argo's window carry Argo's icon and that Windows now knows it as a
# browser, opens a page file through it as Windows would, runs Set as Default Browser, then uninstalls it and checks
# that it's gone. Used by the Windows build.
#
#   scripts\check-installer.ps1 build\installer\ArgoSetup.exe
param([Parameter(Mandatory = $true)][string]$Setup)
$ErrorActionPreference = "Stop"
$failures = @()
function Fail($text) { $script:failures += $text; Write-Host "installer check: $text" }

# An icon's colour, averaged over its visible pixels at 32 px: Argo's is a cream plate with a dark A, which no
# stand-in icon (bootstrap's, Windows' blank program) comes near.
Add-Type -AssemblyName System.Drawing
Add-Type -Namespace Argo -Name Window -MemberDefinition @'
[DllImport("user32.dll")] public static extern System.IntPtr SendMessageW(System.IntPtr window, uint message, System.IntPtr w, System.IntPtr l);
'@
function Colour($icon) {
  $bitmap = [System.Drawing.Bitmap]::new($icon.ToBitmap(), 32, 32)
  $r = 0; $g = 0; $b = 0; $n = 0
  for ($x = 0; $x -lt 32; $x++) { for ($y = 0; $y -lt 32; $y++) {
    $pixel = $bitmap.GetPixel($x, $y)
    if ($pixel.A -lt 128) { continue }
    $r += $pixel.R; $g += $pixel.G; $b += $pixel.B; $n++
  } }
  if ($n -eq 0) { return @(0, 0, 0) }
  return @([int]($r / $n), [int]($g / $n), [int]($b / $n))
}
$argoIcon = Colour ([System.Drawing.Icon]::new((Join-Path $PSScriptRoot "..\resources\win\argo.ico"), 32, 32))
function CheckIcon($what, $icon) {
  if (-not $icon) { Fail "$what has no icon"; return }
  $colour = Colour $icon
  $apart = [Math]::Abs($colour[0] - $argoIcon[0]) + [Math]::Abs($colour[1] - $argoIcon[1]) + [Math]::Abs($colour[2] - $argoIcon[2])
  Write-Host "installer check: $what's icon averages $($colour -join ',') (Argo's $($argoIcon -join ','))"
  if ($apart -gt 45) { Fail "$what doesn't carry Argo's icon" }
}
CheckIcon "the installer" ([System.Drawing.Icon]::ExtractAssociatedIcon((Resolve-Path $Setup).Path))

# Install, silently, for this user.
$install = Start-Process (Resolve-Path $Setup).Path -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CURRENTUSER" -PassThru -Wait
if ($install.ExitCode -ne 0) { throw "the installer ended with $($install.ExitCode)" }
$app = Join-Path $env:LOCALAPPDATA "Programs\Argo"
$exe = Join-Path $app "argo.exe"
foreach ($file in @("argo.exe", "argo-mcp.exe", "libcef.dll", "ArgoCoreC.dll", "icudtl.dat", "proof\harper\engine.wasm", "proof\bridge.js", "live-folder-plugins\github\main.js")) {
  if (-not (Test-Path (Join-Path $app $file))) { Fail "$file wasn't installed" }
}
if (Get-ChildItem $app -Recurse -Include *.pdb, *_tests.exe, argocore_tests.exe, set_exe_icon.exe -ErrorAction SilentlyContinue) {
  Fail "the install has the build's test or debug files"
}
if (Test-Path $exe) { CheckIcon "argo.exe" ([System.Drawing.Icon]::ExtractAssociatedIcon($exe)) }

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
# The window's own icon, the one the taskbar shows (WM_GETICON, ICON_BIG).
$argo.Refresh()
$big = [Argo.Window]::SendMessageW($argo.MainWindowHandle, 0x7F, [IntPtr]1, [IntPtr]0)
if ($argo.MainWindowHandle -eq [IntPtr]::Zero) { Fail "Argo's window wasn't found" }
elseif ($big -eq [IntPtr]::Zero) { Fail "Argo's window has no icon of its own" }
else { CheckIcon "Argo's window" ([System.Drawing.Icon]::FromHandle($big)) }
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

# An update, with Argo opened again before it's done: that copy ends at once instead of holding the files being replaced,
# and the installer opens Argo when it has finished. An agent's argo-mcp.exe doesn't hold it up either.
Get-Process argo -ErrorAction SilentlyContinue | Stop-Process -Force
$updates = Join-Path $env:LOCALAPPDATA "Argo\Updates"
New-Item -ItemType Directory -Force $updates | Out-Null
$old = Join-Path $app "argo.dll"
[System.IO.File]::AppendAllText($old, "the version before")
$before = (Get-Item $old).Length
$mcp = [System.Diagnostics.ProcessStartInfo]::new((Join-Path $app "argo-mcp.exe"))
$mcp.UseShellExecute = $false; $mcp.RedirectStandardInput = $true; $mcp.RedirectStandardOutput = $true
$agent = [System.Diagnostics.Process]::Start($mcp)
$update = Start-Process (Resolve-Path $Setup).Path -ArgumentList "/SILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CURRENTUSER" -PassThru
$null = $update.Handle
[System.IO.File]::WriteAllText((Join-Path $updates "installing"), "$($update.Id)")
Start-Sleep 1
Write-Host "installer check: argo-mcp.exe was $(if ($agent.HasExited) { 'gone' } else { 'running' }) as the update began"
$early = Start-Process $exe -PassThru
$null = $early.Handle
if (-not $early.WaitForExit(10000)) { Fail "Argo opened during its update stayed open"; $early.Kill($true) }
elseif ($early.ExitCode -ne 0) { Fail "Argo opened during its update ended with $($early.ExitCode)" }
if ($update.HasExited) { Fail "the update was over before Argo was opened: this check saw nothing" }
if (-not $update.WaitForExit(180000)) { Fail "the update didn't finish"; $update.Kill($true) }
elseif ($update.ExitCode -ne 0) { Fail "the update ended with $($update.ExitCode)" }
if ((Get-Item $old).Length -eq $before) { Fail "the update left the old argo.dll" }
Start-Sleep 8
$opened = @(Get-Process argo -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne [IntPtr]::Zero })
if (-not $opened) { Fail "Argo didn't open after the update it was opened during" }
if (Test-Path (Join-Path $updates "open-after")) { Fail "the next update would open Argo too" }
Get-Process argo -ErrorAction SilentlyContinue | Stop-Process -Force
if (-not $agent.HasExited) { $agent.Kill() }
Start-Sleep 2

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
Write-Host "installer check: installed with Argo's icon, registered, opened a page file, offered Default apps, uninstalled"
