# Writes argo-update.json, the feed Check for Updates reads (src/shell/updates.cc, ArgoCore's WindowsUpdate): the
# release's version, where its installer is and the installer's SHA-256. Argo keeps a downloaded installer only when
# its SHA-256 is this one, and fetches it only from the feed's own host.
#
#   scripts\write-update-feed.ps1 build\installer\ArgoSetup.exe 0.1.0 https://github.com/.../ArgoSetup.exe out.json
param(
  [Parameter(Mandatory = $true)][string]$Setup,
  [Parameter(Mandatory = $true)][string]$Version,
  [Parameter(Mandatory = $true)][string]$Address,
  [Parameter(Mandatory = $true)][string]$Out
)
$ErrorActionPreference = "Stop"
$sha = (Get-FileHash -Algorithm SHA256 $Setup).Hash.ToLowerInvariant()
$feed = [ordered]@{ version = $Version; setup = $Address; sha256 = $sha } | ConvertTo-Json -Compress
[System.IO.File]::WriteAllText($Out, $feed)
Write-Host "update feed: $feed"
