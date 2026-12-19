# Checks argo-speak.exe (src/speak) on its own: the English model downloads and passes its SHA-256, Whisper hears a
# sentence Windows' own voice says, through --transcribe and through --listen with a recording, and a silent
# recording, a damaged model and no model give the Mac's errors.
#
#   scripts/check-speak.ps1 build-speak/Release
param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = "Stop"
$exe = Join-Path (Resolve-Path $Build) "argo-speak.exe"
$work = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-speak"
Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $work | Out-Null
$model = Join-Path $work "SpeakModels\ggml-tiny.en.bin"
$failures = @()

function Last($lines) { @($lines | Where-Object { $_ })[-1] }

$status = Last (& $exe --status $model)
Write-Host "status before: $status"
if ($status -notlike '*"model":"missing"*') { $failures += "status: expected missing, got $status" }
if ($status -notlike '*"avx2":true*') { $failures += "status: the runner has no AVX2? $status" }

$started = Get-Date
$install = @(& $exe --install $model)
Write-Host "install: $(Last $install) after $([int]((Get-Date) - $started).TotalSeconds) s, $(@($install | Where-Object { $_ -like 'progress *' }).Count) progress lines"
if ((Last $install) -ne '{"ok":true}') { $failures += "install: $(Last $install)" }
if (-not (Test-Path (Join-Path $work "SpeakModels\Whisper-Licenses.txt"))) { $failures += "install: no Whisper-Licenses.txt" }
$status = Last (& $exe --status $model)
Write-Host "status after: $status"
if ($status -notlike '*"model":"ready"*') { $failures += "status: expected ready, got $status" }

# A sentence in Windows' own voice, 16 kHz mono, as the microphone gives it.
$wave = Join-Path $work "fox.wav"
powershell.exe -NoProfile -Command "Add-Type -AssemblyName System.Speech; `$s = New-Object System.Speech.Synthesis.SpeechSynthesizer; Write-Host ('voices: ' + ((`$s.GetInstalledVoices() | ForEach-Object { `$_.VoiceInfo.Name }) -join ', ')); `$f = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo 16000, ([System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen), ([System.Speech.AudioFormat.AudioChannel]::Mono); `$s.SetOutputToWaveFile('$wave', `$f); `$s.Speak('The quick brown fox jumps over the lazy dog.'); `$s.Dispose()"
Write-Host "recording: $((Get-Item $wave).Length) bytes"

$started = Get-Date
$heard = Last (& $exe --transcribe $model $wave)
Write-Host "transcribe: $heard after $([int]((Get-Date) - $started).TotalSeconds) s"
if ($heard -notmatch '"ok":true' -or $heard -notmatch 'quick brown fox') { $failures += "transcribe: $heard" }

$listened = Last ("stop" | & $exe --listen $model --wav $wave)
Write-Host "listen: $listened"
if ($listened -notmatch '"ok":true' -or $listened -notmatch 'quick brown fox') { $failures += "listen: $listened" }
$cancelled = @("cancel" | & $exe --listen $model --wav $wave)
if (@($cancelled | Where-Object { $_ -like '{*' }).Count -ne 0) { $failures += "cancel: it still answered $(Last $cancelled)" }

# Silence: no speech.
$quiet = Join-Path $work "quiet.wav"
$bytes = New-Object byte[] (44 + 32000)
[System.Text.Encoding]::ASCII.GetBytes("RIFF").CopyTo($bytes, 0); [BitConverter]::GetBytes([uint32](36 + 32000)).CopyTo($bytes, 4)
[System.Text.Encoding]::ASCII.GetBytes("WAVEfmt ").CopyTo($bytes, 8); [BitConverter]::GetBytes([uint32]16).CopyTo($bytes, 16)
[BitConverter]::GetBytes([uint16]1).CopyTo($bytes, 20); [BitConverter]::GetBytes([uint16]1).CopyTo($bytes, 22)
[BitConverter]::GetBytes([uint32]16000).CopyTo($bytes, 24); [BitConverter]::GetBytes([uint32]32000).CopyTo($bytes, 28)
[BitConverter]::GetBytes([uint16]2).CopyTo($bytes, 32); [BitConverter]::GetBytes([uint16]16).CopyTo($bytes, 34)
[System.Text.Encoding]::ASCII.GetBytes("data").CopyTo($bytes, 36); [BitConverter]::GetBytes([uint32]32000).CopyTo($bytes, 40)
[System.IO.File]::WriteAllBytes($quiet, $bytes)
$silent = Last (& $exe --transcribe $model $quiet)
Write-Host "silence: $silent"
if ($silent -ne '{"ok":false,"error":"noSpeech"}') { $failures += "silence: $silent" }

# A damaged model, and none.
$damaged = Join-Path $work "damaged.bin"
$copy = [System.IO.File]::ReadAllBytes($model); $copy[1000] = $copy[1000] -bxor 0xFF
[System.IO.File]::WriteAllBytes($damaged, $copy)
$bad = Last (& $exe --transcribe $damaged $wave)
Write-Host "damaged: $bad"
if ($bad -ne '{"ok":false,"error":"badModel"}') { $failures += "damaged: $bad" }
$none = Last (& $exe --transcribe (Join-Path $work "none.bin") $wave)
if ($none -ne '{"ok":false,"error":"model"}') { $failures += "no model: $none" }

if ($failures.Count) {
  $failures | ForEach-Object { Write-Host "FAILED: $_" }
  exit 1
}
Write-Host "argo-speak.exe: all checks passed"
