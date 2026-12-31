# Writes argo-update.json, the feed Check for Updates reads (src/shell/updates.cc, ArgoCore's WindowsUpdate): the
# release's version, where its installer is and the installer's SHA-256. Argo keeps a downloaded installer only when
# its SHA-256 is this one, and fetches it only from the feed's own host.
#
#   scripts\write-update-feed.ps1 build\installer\ArgoSetup.exe 0.1.0 https://github.com/.../ArgoSetup.exe out.json
param(
  [Parameter(Mandatory = $true)][string]$Setup,
  [Parameter(Mandatory = $true)][string]$Version,
  [Parameter(Mandatory = $true)][string]$Address,
  [Parameter(Mandatory = $true)][string]$Out,
  # The key builds check updates against (ARGO_UPDATE_KEY); its private half comes in ARGO_UPDATE_SIGNING_KEY.
  [string]$PublicKey = ""
)
$ErrorActionPreference = "Stop"
$sha = (Get-FileHash -Algorithm SHA256 $Setup).Hash.ToLowerInvariant()
$fields = [ordered]@{ version = $Version; setup = $Address; sha256 = $sha }
# One half without the other would release a build that refuses every update, or a key nothing checks.
if ([bool]$PublicKey -ne [bool]$env:ARGO_UPDATE_SIGNING_KEY) {
  throw "set both the ARGO_UPDATE_KEY variable and the ARGO_UPDATE_SIGNING_KEY secret, or neither"
}
if ($PublicKey) {
  $text = [System.Text.Encoding]::UTF8.GetBytes("argo-update`n$Version`n$sha`n")
  $private = [System.Security.Cryptography.ECDsa]::Create()
  $read = 0
  $private.ImportPkcs8PrivateKey([Convert]::FromBase64String($env:ARGO_UPDATE_SIGNING_KEY), [ref]$read)
  $point = $private.ExportParameters($false).Q
  if ([Convert]::ToBase64String([byte[]]($point.X + $point.Y)) -ne $PublicKey) {
    throw "ARGO_UPDATE_SIGNING_KEY isn't the private half of ARGO_UPDATE_KEY"
  }
  $signature = $private.SignData($text, [System.Security.Cryptography.HashAlgorithmName]::SHA256)
  $fields.signature = [Convert]::ToBase64String($signature)
}
$feed = $fields | ConvertTo-Json -Compress
[System.IO.File]::WriteAllText($Out, $feed)
Write-Host "update feed: $feed"
