# Fails if a file in a built Argo needs a DLL that a fresh Windows doesn't have and
# Argo doesn't ship: the Visual C++ runtime (vcruntime, msvcp, concrt) above all,
# which build machines have in System32 and most new PCs don't.
#
#   scripts\check-dependencies.ps1 build\Release
#
# Other DLLs missing from both the folder and System32 are listed, not failed:
# Chromium names some it loads only on some versions of Windows.
param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = "Stop"

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
$dumpbin = & $vswhere -latest -products * -find "VC\Tools\MSVC\**\bin\Hostx64\x64\dumpbin.exe" | Select-Object -First 1
if (-not $dumpbin) { throw "dumpbin.exe wasn't found" }

$folder = (Resolve-Path $Build).Path
$shipped = @{}
Get-ChildItem $folder -File | ForEach-Object { $shipped[$_.Name.ToLowerInvariant()] = $true }
$system = Join-Path $env:SystemRoot "System32"
$visualCpp = '^(vcruntime|msvcp|concrt|vccorlib|msvcr)\d'

$failures = @()
$files = Get-ChildItem $folder -File | Where-Object { $_.Extension -in ".exe", ".dll" } | ForEach-Object Name
foreach ($file in $files) {
  $lines = & $dumpbin /nologo /dependents (Join-Path $folder $file)
  $needed = $lines | Where-Object { $_ -match '^\s+\S+\.dll\s*$' } | ForEach-Object { $_.Trim().ToLowerInvariant() }
  foreach ($dll in $needed) {
    if ($shipped.ContainsKey($dll) -or $dll -like "api-ms-win-*" -or $dll -like "ext-ms-*") { continue }
    if ($dll -match $visualCpp) {
      $failures += "$file needs $dll, which Argo doesn't ship"
    } elseif (-not (Test-Path (Join-Path $system $dll))) {
      Write-Host "note: $file names $dll, which isn't in Argo's folder or System32"
    }
  }
}
$runtime = $shipped.Keys | Where-Object { $_ -match $visualCpp } | Sort-Object
Write-Host "Visual C++ runtime shipped: $($runtime -join ', ')"
if ($failures) { throw ($failures -join "; ") }
Write-Host "Every DLL Argo needs is in its folder or part of Windows"
