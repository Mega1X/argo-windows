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
  $line = & $model @arguments | Select-Object -Last 1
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

# Again, as an update would: the earlier registration gives way.
$again = Invoke-Model @("--setup", $Folder)
if (-not $again.ok) { $failures += "setup again failed at $($again.step): $($again.error)" }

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
