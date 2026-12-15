# Checks argo-model.exe on this PC: without its package it has no identity; --setup installs the Windows App
# Runtime's framework package, makes this PC's key, signs and registers Argo's package with external location, after
# which argo-model.exe runs with that identity and asks Windows about its language model; --remove takes it all away.
# A CI runner has no model to lend, so the model's state is printed, not required.
#
#   scripts/check-model.ps1 <folder with argo-model.exe and model\>
param([Parameter(Mandatory = $true)][string]$Folder)
$ErrorActionPreference = "Stop"
$Folder = (Resolve-Path $Folder).Path
$model = Join-Path $Folder "argo-model.exe"
$failures = @()

function Invoke-Model([string[]]$arguments) {
  # Windows may still be finishing a registration for a few seconds ("currently updating").
  $line = $null
  for ($try = 0; $try -lt 10 -and -not $line; $try++) {
    try { $line = & $model @arguments | Select-Object -Last 1 } catch { Write-Host "try $($try + 1): $_"; Start-Sleep 3 }
  }
  Write-Host "argo-model $($arguments -join ' '): $line"
  return ($line | ConvertFrom-Json)
}

$before = Invoke-Model @("--status")
if ($before.identity) { $failures += "argo-model had an identity before setup" }

$setup = Invoke-Model @("--setup", $Folder)
if (-not $setup.ok) { $failures += "setup failed at $($setup.step): $($setup.error)" }
Get-AppxPackage -Name "ArgoWindows" | Format-List Name, Version, Publisher, InstallLocation, IsDevelopmentMode, SignatureKind
Get-AppxPackage -Name "Microsoft.WindowsAppRuntime.2" | Format-List Name, Version, Architecture

$after = Invoke-Model @("--status")
if (-not $after.identity) { $failures += "argo-model had no identity after setup: $($after.error)" }
Write-Host "model state on this PC: $($after.state) $($after.error)"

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
