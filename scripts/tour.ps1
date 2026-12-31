param([Parameter(Mandatory)][string]$Build, [int]$Part = 0, [int]$Parts = 1)
$source = [System.IO.File]::ReadAllText((Join-Path $PSScriptRoot "check-website.ps1"))
$head = $source.Substring(0, $source.IndexOf('$crashes = @()'))
$head = $head.Substring($head.IndexOf('$ErrorActionPreference'))
. ([scriptblock]::Create($head))
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
namespace Tour { public static class Screen {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)] public struct Mode {
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Device; public short Spec, Driver, Size, Extra; public int Fields;
    public int X, Y, Orientation, Fixed; public short Color, Duplex, YRes, TT, Collate;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Form; public short Log; public int Bits, Width, Height, Flags, Hz;
    public int A, B, C, D, E, F, G, H; }
  [DllImport("user32.dll", CharSet = CharSet.Ansi)] static extern int EnumDisplaySettings(string d, int n, ref Mode m);
  [DllImport("user32.dll", CharSet = CharSet.Ansi)] static extern int ChangeDisplaySettings(ref Mode m, int flags);
  [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
  public static string Set(int w, int h) { SetProcessDPIAware(); Mode m = new Mode(); m.Size = (short)Marshal.SizeOf(typeof(Mode));
    EnumDisplaySettings(null, -1, ref m); string was = m.Width + "x" + m.Height; m.Width = w; m.Height = h; m.Fields = 0x180000;
    return was + " -> " + ChangeDisplaySettings(ref m, 0); } } }
'@
# Whole pictures here.
function Save-Screen($name) {
  $screen = [System.Windows.Forms.SystemInformation]::PrimaryMonitorSize
  $shot = New-Object System.Drawing.Bitmap $screen.Width, $screen.Height
  [System.Drawing.Graphics]::FromImage($shot).CopyFromScreen(0, 0, 0, 0, $screen)
  $stream = New-Object System.IO.MemoryStream
  $shot.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
  Write-Host "screenshot-base64-begin $name"
  Write-Host ([Convert]::ToBase64String($stream.ToArray()))
  Write-Host "screenshot-base64-end"
}
$ErrorActionPreference = "Continue"
$crashes = @()
$turn = 0
Write-Host "screen: $([Tour.Screen]::Set(1920, 1080))"
$folder = Join-Path ([System.IO.Path]::GetTempPath()) "argo-tour"
New-Item -ItemType Directory -Force $folder | Out-Null
$urls = foreach ($n in 1..30) {
  $file = Join-Path $folder "p$n.html"
  $title = if ($n % 3) { "Page $n" } else { "Page $n with a much longer title than the sidebar has room to show at once" }
  [System.IO.File]::WriteAllText($file, "<!doctype html><title>$title</title><body style='font:20px sans-serif;background:#cde'><h1>Page $n</h1><a href='p1.html'>Link</a>" + ("<p>Words on the page.</p>" * 40))
  ([System.Uri]$file).AbsoluteUri
}
$one = $urls[0]

$cut = { param($from, $to) $a = $source.IndexOf($from); $source.Substring($a, $source.IndexOf($to, $a) - $a) }
. ([scriptblock]::Create((& $cut '  $lookoutLog = Join-Path' '  # Lookout off in settings.json first')))
$local = '{"searchSuggestions": false, "httpsOnly": false, "lookout": false}'
$checks = @()
Write-Host "sound devices: $((Get-CimInstance Win32_SoundDevice | ForEach-Object Name) -join ', ')"
$few = ($urls[1..3] -join "|")
$song = "mouse:0||mouse:-80||click:||chord:11+54||$($lookoutPage)next{ENTER}||until:check: now playing card: playing"
function Tour($part, $name, $keys, $page, $settings = $local, $tabs = "", $dark = $false, $scale = "", $linger = 55) {
  if ($part -ne $Part_) { return }
  $env:ARGO_TEST_TABS = $tabs; $env:ARGO_TEST_SCALE = $scale
  if (-not $tabs) { Remove-Item Env:ARGO_TEST_TABS -ErrorAction SilentlyContinue }
  if ($dark) { $env:ARGO_TEST_DARK = "1" } else { Remove-Item Env:ARGO_TEST_DARK -ErrorAction SilentlyContinue }
  try { Test-Argo "t-$name" $page $keys $null $null "loaded *" $null $settings $null $linger | Out-Host } catch { Write-Host "t-$name threw: $_" }
  Get-Content (Join-Path $out "t-$name.log") -ErrorAction SilentlyContinue | Select-String "check: (now playing|a page sounds|recording|capture|title|notice)" | Select-Object -Last 30 | ForEach-Object { Write-Host "  $($_.Line)" }
}
$Part_ = $Part
if ($Part -eq 0) {
  . ([scriptblock]::Create((& $cut '  # Now playing: a page' '  # Capture part of the page: dragged')))
  . ([scriptblock]::Create((& $cut '  # Capture part of the page: dragged' '  $env:ARGO_TEST_TABS = "$($lookoutPage)next"')))
}
if ($Part -eq 1) {
  $port = (Get-Content $lookoutPort -Raw).Trim()
  . ([scriptblock]::Create((& $cut '  $env:ARGO_TEST_FAKE_CAMERA = "1"' '  $locationPage = ')))
}
if ($Part -eq 2) {
  $page = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-blocked.html"
  [System.IO.File]::WriteAllText($page, '<!doctype html><title>Blocked</title><script src="https://doubleclick.net/argo-check.js"></script><p>Argo blocked a script here.</p>')
  $checks += Test-Argo "blocked" ([System.Uri]$page).AbsoluteUri $null $null $null "loaded * file:*" "check: blocked script by domain"
  $kept = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-blocked\blocking-savings.json"
  if (-not (Test-Path $kept)) { $checks += "blocked: not kept" } else { Write-Host (Get-Content -Raw $kept) }
  $env:ARGO_TEST_TABS = $few
  $null = Test-Argo "t-settings" ([System.Uri]$page).AbsoluteUri "{F6}||settings{ENTER}||shot:settings-top||{PGDN}||shot:settings-line||{PGDN}||shot:settings-more" "blocked" $null "loaded *" $null $null $null 40
}
Tour 0 "area-menu" "size:1200,760||mouse:-200||rclick:||shot:area-page-menu||{ESC}||menubutton:||click:||shot:area-menu||{ESC}||chord:11+10+32||mouse:0||mouse:-300||shot:area-hover" "https://example.com/"
Tour 1 "song-many" "$song||shot:song-many||row:2||shot:song-row||at:now playing button||move:-60||shot:song-title||menubutton:||click:||shot:song-menu" "$($lookoutPage)song" $local $few
Tour 1 "song-thin" "size:900,560||$song||edge:||drag:-150||shot:song-thin||mouse:0||edge:||drag:260||shot:song-wide" "$($lookoutPage)song" $local $few
Tour 3 "song-dark" "$song||shot:song-dark||at:now playing button||click:||shot:song-dark-paused" "$($lookoutPage)song" $local $few $true
Tour 3 "song-150" "$song||shot:song-150||at:now playing button||shot:song-150-toggle" "$($lookoutPage)song" $local $few $false "1.5"
Tour 3 "song-right" "$song||shot:song-right" "$($lookoutPage)song" '{"searchSuggestions": false, "httpsOnly": false, "lookout": false, "sidebarSide": "right"}' $few
Tour 4 "youtube" "||||shot:youtube-1||mouse:200||shot:youtube-2||||shot:youtube-3||chord:11+54||example.com{ENTER}||||shot:youtube-4" "https://www.youtube.com/watch?v=jNQXAC9IVRw"
Tour 4 "youtube-again" "||||shot:youtube-again" "https://www.youtube.com/watch?v=dQw4w9WgXcQ"
Remove-Item Env:ARGO_TEST_TABS, Env:ARGO_TEST_SCALE, Env:ARGO_TEST_DARK -ErrorAction SilentlyContinue
Write-Host "new checks failed: [$(($checks | Where-Object { $_ }) -join '; ')]"
Write-Host "crashes: $($crashes -join '; ')"
Stop-Job $server -ErrorAction SilentlyContinue
