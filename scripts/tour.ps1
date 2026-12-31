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
$marshPage = "http://127.0.0.1:$((Get-Content $lookoutPort -Raw).Trim())/marsh"
if ($Part -eq 0) {
  $checks += Test-Argo "spaces" $null "new spa{ENTER}||Work{ENTER}||example.com{ENTER}" $null $null "loaded 200 https://example.com/" "check: space renamed to Work"
  . ([scriptblock]::Create((& $cut '  # Two fingers over the sidebar go there too' '  # Next Recent Tab in All Spaces')))
  Reset-Windows "spaces"
  $checks += Test-Argo "t-shift" $null "row:1||shot:shift-before||menubutton:||click:||shot:menu||{ESC}" "spaces" $null "loaded *" $null '{"searchSuggestions": false}' $null 30
}
if ($Part -eq 1) { . ([scriptblock]::Create((& $cut '  # The page pinched inward, which' '  Remove-Item Env:ARGO_TEST_PINCH'))) }
if ($Part -eq 2) {
  $env:ARGO_TEST_PINCH = "2"
  $checks += Test-Argo "t-out" $marshPage "mouse:-80||||||||||shot:pinched-out" $null $null "loaded 200 $marshPage" $null '{"searchSuggestions": false, "httpsOnly": false, "askOnPage": true}' $null 30
  $env:ARGO_TEST_PINCH = "0.5"
  $checks += Test-Argo "t-off" $marshPage "mouse:-80||||||||||shot:pinched-off" $null $null "loaded 200 $marshPage" "check: pinched: nothing to do" '{"searchSuggestions": false, "httpsOnly": false}' $null 30
}
foreach ($n in "swiped", "pinched", "t-out", "t-off") { Get-Content (Join-Path $out "$n.log") -ErrorAction SilentlyContinue | Select-String "check: (swiped|next space|previous space|pinched|ask|sidebar edge)" | ForEach-Object { Write-Host "  $n $($_.Line)" } }
Remove-Item Env:ARGO_TEST_TABS, Env:ARGO_TEST_SCALE, Env:ARGO_TEST_DARK -ErrorAction SilentlyContinue
Write-Host "new checks failed: [$(($checks | Where-Object { $_ }) -join '; ')]"
Write-Host "crashes: $($crashes -join '; ')"
Stop-Job $server -ErrorAction SilentlyContinue
