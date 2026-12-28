# Checks that a release's version reaches the build whole (scripts/configure.ps1), and that CMake refuses one cut short:
# an Argo that thinks it is version "0" finds every release newer than itself, and asks to update for ever.
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $false
$build = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-version"
Remove-Item $build -Recurse -Force -ErrorAction SilentlyContinue
foreach ($version in "0.4.1", "1.10", "2.0.0.3") {
  & (Join-Path $PSScriptRoot "configure.ps1") $build $version 9 -Options "-DARGO_CORE_ONLY=ON" | Out-Host
  $cache = Get-Content (Join-Path $build "CMakeCache.txt")
  foreach ($line in "ARGO_VERSION:STRING=$version", "ARGO_BUILD:STRING=9") {
    if ($cache -notcontains $line) { throw "the build doesn't have $line, but $($cache -match '^ARGO_(VERSION|BUILD):')" }
  }
}
& cmake -S (Join-Path $PSScriptRoot "..") -B $build "-DARGO_CORE_ONLY=ON" "-DARGO_VERSION=0" 2>&1 | Out-Host
if ($LASTEXITCODE -eq 0) { throw "CMake took 0 for a version" }
Write-Host "version check: a release's version reaches the build whole"
exit 0
