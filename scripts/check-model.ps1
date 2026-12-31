# Checks argo-model.exe and argo-identity.exe on this PC: without its package argo-model has no identity; argo-identity --setup installs the Windows App
# Runtime's framework package, makes this PC's key, signs and registers Argo's package with external location, after
# which argo-model.exe runs with that identity and asks Windows about its language model; --remove takes it all away.
# It starts from an older version of the package, as a PC does whose Argo has updated.
# A CI runner has no model to lend, so the model's state is printed, not required.
#
#   scripts/check-model.ps1 <folder with argo-model.exe and model\>
param([Parameter(Mandatory = $true)][string]$Folder)
$ErrorActionPreference = "Stop"
$Folder = (Resolve-Path $Folder).Path
$model = Join-Path $Folder "argo-model.exe"
$identity = Join-Path $Folder "argo-identity.exe"
$failures = @()

function Invoke-Model([string[]]$arguments) {
  $program = if ($arguments[0] -in "--setup", "--remove") { $identity } else { $model }
  # Windows may still be finishing a registration for a few seconds ("currently updating").
  $line = $null
  for ($try = 0; $try -lt 10 -and -not $line; $try++) {
    try { $line = & $program @arguments | Select-Object -Last 1 } catch { Write-Host "try $($try + 1): $_"; Start-Sleep 3 }
  }
  Write-Host "$(Split-Path $program -Leaf) $($arguments -join ' '): $line"
  return ($line | ConvertFrom-Json)
}

$before = Invoke-Model @("--status")
if ($before.identity) { $failures += "argo-model had an identity before setup" }

# An Argo from before an update: the same package with an older version, set up as Argo sets it up. What follows then
# updates it, as turning Max on does after Argo has updated.
$package = Join-Path $Folder "model\argo-identity.msix"
$work = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-model"
Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
New-Item (Join-Path $work "older") -ItemType Directory -Force | Out-Null
Copy-Item $package (Join-Path $work "current.msix")
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead((Join-Path $work "current.msix"))
$reader = New-Object System.IO.StreamReader($zip.GetEntry("AppxManifest.xml").Open())
$manifest = $reader.ReadToEnd()
$reader.Dispose()
$zip.Dispose()
$older = $manifest -replace '(<Identity [^>]*?Version=")([^"]+)"', '${1}0.0.0.9"'
$version = [regex]::Match($manifest, '<Identity [^>]*?Version="([^"]+)"').Groups[1].Value
[System.IO.File]::WriteAllText((Join-Path $work "older\AppxManifest.xml"), $older)
$makeappx = Get-ChildItem "C:\Program Files (x86)\Windows Kits\10\bin\*\x64\makeappx.exe" | Sort-Object FullName | Select-Object -Last 1
& $makeappx.FullName pack /o /nv /d (Join-Path $work "older") /p $package | Out-Host
if ($LASTEXITCODE) { throw "makeappx couldn't pack the older package" }
try { $first = Invoke-Model @("--setup", $Folder) } finally { Copy-Item (Join-Path $work "current.msix") $package -Force }
if (-not $first.ok) { $failures += "setup of an older version failed at $($first.step): $($first.error)" }
$old = Invoke-Model @("--status")
if (-not $old.identity -or $old.package -ne "0.0.0.9") { $failures += "the older version isn't in use before the update: $($old.package)" }

# One argo-model.exe is still at work, waiting for its question, while the package is updated.
$start = New-Object System.Diagnostics.ProcessStartInfo($model, "--ask")
$start.UseShellExecute = $false
$start.RedirectStandardInput = $true
$busy = [System.Diagnostics.Process]::Start($start)
Start-Sleep 2
if ($busy.HasExited) { $failures += "argo-model --ask didn't wait for its question" }

# The update as Argo 0.4.4 and earlier tried it, with nothing ended first: Windows refuses, and can leave a package
# whose program no longer starts. The setup that follows has to mend that too.
$update = Join-Path $work "update.msix"
Copy-Item (Join-Path $work "current.msix") $update
$key = Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq "CN=Argo Local Package" } | Select-Object -First 1
& (Join-Path $makeappx.DirectoryName "signtool.exe") sign /fd SHA256 /sha1 $key.Thumbprint $update | Out-Host
if ($LASTEXITCODE) { throw "signtool couldn't sign the update" }
$refused = $null
try { Add-AppxPackage -Path $update -ExternalLocation $Folder -ErrorAction Stop } catch { $refused = "$_" }
Write-Host "an update with argo-model.exe running: $refused"
if ($refused -notmatch "0x80073D02") { $failures += "Windows didn't refuse to update the package in use: $refused" }
try { Write-Host "argo-model.exe after it: $(& $model --status | Select-Object -Last 1)" } catch { Write-Host "argo-model.exe after it: $_" }

$setup = Invoke-Model @("--setup", $Folder)
if (-not $busy.HasExited) { $busy.Kill() }
if (-not $setup.ok) { $failures += "setup failed at $($setup.step): $($setup.error)" }
Get-AppxPackage -Name "ArgoWindows" | Format-List Name, Version, Publisher, InstallLocation, IsDevelopmentMode, SignatureKind
Get-AppxPackage -Name "Microsoft.WindowsAppRuntime.2" | Format-List Name, Version, Architecture

$after = Invoke-Model @("--status")
if (-not $after.identity) { $failures += "argo-model had no identity after setup: $($after.error)" }
if ($after.package -ne $version) { $failures += "setup left version $($after.package), not $version" }
Write-Host "model state on this PC: $($after.state) $($after.error)"

# Asks Windows for its model where it isn't there yet; the state either way.
$prepared = Invoke-Model @("--prepare")
if (-not $prepared.identity -or -not $prepared.state) { $failures += "--prepare gave no state" }

# A question on its input: answered where Windows has the model, otherwise notReady with the state; never a crash or
# silence. A broken request is an error of its own.
$request = '{"instructions":"You answer from the page.","prompt":"PAGE: Bird counts doubled.\nCURRENT QUESTION: How did bird counts change?","schema":"{\"type\":\"object\",\"properties\":{\"answer\":{\"type\":\"string\"}},\"required\":[\"answer\"]}"}'
$asked = $request | & $model --ask | Select-Object -Last 1
Write-Host "argo-model --ask: $asked"
$answer = $asked | ConvertFrom-Json
if ($after.state -eq "ready") {
  if ($answer.status -ne "complete" -or -not $answer.text) { $failures += "the model didn't answer: $asked" }
} elseif ($answer.status -ne "notReady") { $failures += "--ask without a ready model: $asked" }
$broken = "not json" | & $model --ask | Select-Object -Last 1
if (($broken | ConvertFrom-Json).status -ne "error") { $failures += "--ask took a broken request: $broken" }

# Again, as each turn of Max on does: nothing to do.
$again = Invoke-Model @("--setup", $Folder)
if (-not $again.ok -or $again.step -ne "already") { $failures += "setup again didn't find it set up: $($again.step) $($again.error)" }

$removed = Invoke-Model @("--remove")
if (-not $removed.ok) { $failures += "remove failed: $($removed.error)" }
if (Get-AppxPackage -Name "ArgoWindows") { $failures += "ArgoWindows is still registered after remove" }
if (Get-ChildItem Cert:\CurrentUser\TrustedPeople | Where-Object { $_.Subject -eq "CN=Argo Local Package" }) {
  $failures += "the certificate is still trusted after remove"
}
$gone = Invoke-Model @("--status")
if ($gone.identity) { $failures += "argo-model still had an identity after remove" }

if ($failures.Count) {
  $failures | ForEach-Object { Write-Host "FAIL: $_" }
  exit 1
}
Write-Host "argo-model: identity set up, used and removed"
