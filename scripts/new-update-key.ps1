# Makes the key pair that signs Argo's updates. Run once, with PowerShell 7, on your own PC:
#
#   pwsh scripts/new-update-key.ps1
#
# The public key goes in the repository's Actions variable ARGO_UPDATE_KEY, which builds it into Argo. The private key
# goes in the Actions secret ARGO_UPDATE_SIGNING_KEY, and in a safe place of your own: a copy of Argo built with the
# public key installs no update without it.
$ErrorActionPreference = "Stop"
$key = [System.Security.Cryptography.ECDsa]::Create([System.Security.Cryptography.ECCurve+NamedCurves]::nistP256)
$point = $key.ExportParameters($false).Q
Write-Host "Variable ARGO_UPDATE_KEY (public):"
Write-Host ([Convert]::ToBase64String([byte[]]($point.X + $point.Y)))
Write-Host ""
Write-Host "Secret ARGO_UPDATE_SIGNING_KEY (private, keep it to yourself):"
Write-Host ([Convert]::ToBase64String($key.ExportPkcs8PrivateKey()))
