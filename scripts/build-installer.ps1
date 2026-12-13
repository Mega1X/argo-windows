# Builds Argo's installer (installer\argo.iss, Inno Setup 6) from a built Argo.
#
#   scripts\build-installer.ps1 build\Release build\installer [version]
#
# Writes <out>\ArgoSetup.exe. Inno Setup comes from its usual folder, or Chocolatey when the machine lacks it.
param(
  [Parameter(Mandatory = $true)][string]$Build,
  [Parameter(Mandatory = $true)][string]$Out,
  [string]$Version = "dev"
)
$ErrorActionPreference = "Stop"

function Find-Iscc {
  foreach ($root in @(${env:ProgramFiles(x86)}, $env:ProgramFiles, (Join-Path $env:LOCALAPPDATA "Programs"))) {
    if (-not $root) { continue }
    $iscc = Join-Path $root "Inno Setup 6\ISCC.exe"
    if (Test-Path $iscc) { return $iscc }
  }
  $found = Get-Command iscc.exe -ErrorAction SilentlyContinue
  if ($found) { return $found.Source }
  return $null
}

$iscc = Find-Iscc
if (-not $iscc) {
  Write-Host "Inno Setup not found; installing it with Chocolatey"
  choco install innosetup --no-progress -y | Out-Host
  $iscc = Find-Iscc
}
if (-not $iscc) { throw "Inno Setup 6 (ISCC.exe) isn't installed" }

$buildDir = (Resolve-Path $Build).Path
New-Item -ItemType Directory -Force $Out | Out-Null
$outDir = (Resolve-Path $Out).Path
$script = Join-Path $PSScriptRoot "..\installer\argo.iss"
& $iscc "/DArgoVersion=$Version" "/DBuildDir=$buildDir" "/DOutputDir=$outDir" $script | Out-Host
if ($LASTEXITCODE -ne 0) { throw "ISCC failed with $LASTEXITCODE" }
$setup = Join-Path $outDir "ArgoSetup.exe"
if (-not (Test-Path $setup)) { throw "no ArgoSetup.exe" }
Write-Host "installer: $setup, $([math]::Round((Get-Item $setup).Length / 1MB, 1)) MB"
