# Downloads a CEF binary distribution for 64-bit Windows into third_party\cef.
#
#   scripts\fetch-cef.ps1                 # the newest stable CEF
#   scripts\fetch-cef.ps1 -Version 143.0.10+g1234567+chromium-143.0.7499.40
#
# The archive's SHA-1 is checked against CEF's own index before it is unpacked.
param(
  [string]$Version = $env:CEF_VERSION,
  [string]$Platform = "windows64",
  [string]$Type = "minimal"
)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

$root = Split-Path -Parent $PSScriptRoot
$dest = Join-Path $root "third_party\cef"
$cdn = "https://cef-builds.spotifycdn.com"

$index = Invoke-RestMethod "$cdn/index.json"
$versions = $index.$Platform.versions
if ($Version) {
  $build = $versions | Where-Object { $_.cef_version -eq $Version } | Select-Object -First 1
} else {
  # By version, not the index's order: it lists builds as they're published, so a fix for an old branch comes first.
  # Before CEF 73 a version ended in its commit (3.3683.1920.g9f41a27): only its leading numbers count.
  $build = $versions | Where-Object { $_.channel -eq "stable" } |
    Sort-Object { [version]$_.chromium_version }, { [version][regex]::Match($_.cef_version, '^\d+(\.\d+){1,3}').Value } -Descending |
    Select-Object -First 1
}
if (-not $build) { throw "No CEF build found for $Platform $Version" }
$file = $build.files | Where-Object { $_.type -eq $Type } | Select-Object -First 1
if (-not $file) { throw "CEF $($build.cef_version) has no $Type distribution" }

$marker = Join-Path $dest "ARGO_CEF_VERSION"
if ((Test-Path $marker) -and ((Get-Content $marker -Raw).Trim() -eq $build.cef_version)) {
  Write-Host "CEF $($build.cef_version) is already in $dest"
  exit 0
}

$work = Join-Path ([System.IO.Path]::GetTempPath()) ("argo-cef-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
try {
  $archive = Join-Path $work $file.name
  Write-Host "Downloading CEF $($build.cef_version) (Chromium $($build.chromium_version))"
  Invoke-WebRequest "$cdn/$([uri]::EscapeDataString($file.name))" -OutFile $archive
  $hash = (Get-FileHash $archive -Algorithm SHA1).Hash.ToLower()
  if ($hash -ne $file.sha1.ToLower()) { throw "SHA-1 mismatch: got $hash, expected $($file.sha1)" }

  # Windows 10 and 11 ship bsdtar, which reads .tar.bz2.
  tar -xjf $archive -C $work
  if ($LASTEXITCODE -ne 0) { throw "tar failed" }
  $unpacked = Get-ChildItem $work -Directory | Where-Object { $_.Name -like "cef_binary_*" } | Select-Object -First 1

  if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
  New-Item -ItemType Directory -Path (Split-Path $dest) -Force | Out-Null
  Move-Item $unpacked.FullName $dest
  Set-Content -Path $marker -Value $build.cef_version
  Write-Host "CEF $($build.cef_version) is in $dest"
} finally {
  Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
}
