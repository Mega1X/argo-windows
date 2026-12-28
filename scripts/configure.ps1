# Configures a build that carries a release's version, as the Release workflow does.
#
#   scripts\configure.ps1 build 0.4.2 11 -Options "-A", "x64", "-DARGO_SWIFT_CORE=ON"
param(
  [Parameter(Mandatory = $true)][string]$Build,
  [Parameter(Mandatory = $true)][string]$Version,
  [Parameter(Mandatory = $true)][string]$Number,
  [string[]]$Options = @()
)
$ErrorActionPreference = "Stop"
# In quotes: PowerShell cuts a bare -DARGO_VERSION=0.4.1 in two at its first dot, and Argo was built as version "0".
& cmake -S (Join-Path $PSScriptRoot "..") -B $Build "-DARGO_VERSION=$Version" "-DARGO_BUILD=$Number" @Options
if ($LASTEXITCODE -ne 0) { throw "cmake failed with $LASTEXITCODE" }
