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
$download = Join-Path $folder "download.html"
[System.IO.File]::WriteAllText($download, '<!doctype html><title>Download</title><a id="d" href="data:text/plain,Argo" download="a-rather-long-name-for-a-report-of-2026-final.txt">Download</a><script>document.getElementById("d").click()</script>')
$download = ([System.Uri]$download).AbsoluteUri
$base = '"searchSuggestions": false'
$above = "$base, `"showToolbar`": true, `"toolbarDefaultMigrated`": true"
$floats = "$above, `"autoHideToolbar`": true"
$right = '"sidebarOnRight": true'
$many = ($urls[1..26] -join "|"); $few = ($urls[1..3] -join "|")
function Tour($name, $keys, $settings, $tabs, $page = $one, $scale = "", $dark = $false, $linger = 58) {
  if (($script:turn++ % $Parts) -ne $Part) { return }
  $env:ARGO_TEST_TABS = $tabs; $env:ARGO_TEST_SCALE = $scale; $env:ARGO_TEST_DARK = if ($dark) { "1" } else { "" }
  if (-not $dark) { Remove-Item Env:ARGO_TEST_DARK -ErrorAction SilentlyContinue }
  try { Test-Argo "t-$name" $page $keys $null $null "loaded *" $null "{$settings}" $null $linger | Out-Host } catch { Write-Host "t-$name threw: $_" }
}
Tour "many" "shot:many||size:760,560||shot:many-small||size:420,420||shot:many-tiny||size:1300,900||shot:many-back" $base $many
Tour "above" "size:900,600||shot:above||{F6}||page||shot:above-typing||size:560,500||shot:above-typing-narrow||{ESC}||shot:above-narrow||menubutton:||click:||shot:above-narrow-menu" $above $many
Tour "above-right" "size:1100,700||shot:above-right||menubutton:||click:||shot:above-right-menu||chord:42||chord:0D||shot:above-right-sub" "$above, $right" $few
Tour "right" "size:1100,700||shot:right||{F3}||page||shot:right-find||{ESC}||menubutton:||click:||shot:right-menu||{ESC}||chord:11+53||shot:right-hidden||{F6}||pa||shot:right-peek" "$base, $right" $few
Tour "dark" "size:1100,700||shot:dark||{F3}||page||shot:dark-find||{ESC}||{F6}||page||shot:dark-typing||{ESC}||menubutton:||click:||shot:dark-menu||{ESC}||chord:11+54||shot:dark-start" $base $many $one "" $true
Tour "dark-above" "size:1100,700||shot:dark-above||{F6}||page||shot:dark-above-typing||{ESC}||address:||rclick:||shot:dark-above-context||{ESC}" $above $few $one "" $true
Tour "editor" "{F6}||edit space{ENTER}||shot:editor||size:900,620||shot:editor-short||size:900,420||shot:editor-shorter" $base $few
Tour "editor-dark" "{F6}||edit space{ENTER}||shot:editor-dark" $base $few $one "" $true
Tour "downloads" "size:900,560||shot:downloads-notice||chord:11+10+4A||shot:downloads" $base $many $download
Tour "downloads-dark" "size:900,560||chord:11+10+4A||shot:downloads-dark" $base $many $download "" $true
Tour "floats-right" "size:1000,650||mouse:0||shot:floats-right||chord:11+4C||page||shot:floats-right-typing||size:700,500||shot:floats-right-narrow||{ESC}||chord:11+53||chord:11+4C||shot:floats-alone" "$floats, $right" $few
Tour "split" "size:1000,650||chord:12+10+BB||$($urls[4]){ENTER}||shot:split||size:560,480||shot:split-narrow||chord:11+53||shot:split-narrow-alone" $base $few
Tour "thin" "size:1100,700||edge:||drag:-150||shot:thin||{F6}||page||shot:thin-typing||{ESC}||{F6}||edit space{ENTER}||shot:thin-editor" $base $few
Tour "wide" "size:900,600||edge:||drag:400||shot:wide||size:500,500||shot:wide-narrow" $base $few
Tour "small-dark" "{F6}||keyboard shortcuts{ENTER}||shot:small-essentials||{ESC}||{F6}||privacy snapshot{ENTER}||shot:small-privacy||{ESC}||chord:11+10+45||shot:small-site||{ESC}||{F6}||manage spaces{ENTER}||shot:small-spaces" $base $few "https://example.com/" "" $true
Tour "small-dark2" "chord:12+46||chord:26||chord:26||chord:0D||shot:small-about||{ESC}||chord:11+12+4E||shot:small-little||{ESC}||chord:11+57" $base $few "https://example.com/" "" $true
Tour "full" "chord:7A||shot:full||chord:11+53||shot:full-alone||chord:11+4C||shot:full-typing||{ESC}||chord:7A||shot:full-back" $above $few
Tour "peek" "size:900,600||{F6}||{ESC}||shot:peek-before" $above $few
Tour "switch" "chord:11+54||$($urls[5]){ENTER}||chord:11+54||$($urls[6]){ENTER}||size:560,480||{F6}||chord:11+31" $base $few
Tour "s150" "shot:s150||size:1920,1032||shot:s150-max||menubutton:||click:||shot:s150-menu||{ESC}||{F6}||page||shot:s150-typing||{ESC}||{F6}||edit space{ENTER}||shot:s150-editor" $base $many $one "1.5"
Tour "s150-above" "shot:s150-above||menubutton:||click:||shot:s150-above-menu||{ESC}||{F6}||page||shot:s150-above-typing||{ESC}||edge:||drag:90||shot:s150-drag||row:2||shot:s150-row||rclick:||shot:s150-row-menu||{ESC}" $above $few $one "1.5"
Tour "s125" "shot:s125||menubutton:||click:||shot:s125-menu||{ESC}||row:2||shot:s125-row||{F6}||settings{ENTER}||shot:s125-settings" $base $many $one "1.25"
Tour "s150-small" "{F6}||keyboard shortcuts{ENTER}||shot:s150-essentials||{ESC}||{F6}||privacy snapshot{ENTER}||shot:s150-privacy||{ESC}||chord:11+10+45||shot:s150-site||{ESC}||{F6}||manage spaces{ENTER}||shot:s150-spaces" $base $few "https://example.com/" "1.5"
Tour "s175" "shot:s175||menubutton:||click:||shot:s175-menu||{ESC}||{F6}||edit theme{ENTER}||shot:s175-theme" $base $many $one "1.75"
Tour "stronghold" "{F6}||new stronghold window{ENTER}||shot:stronghold||menubutton:||shot:stronghold-pointed||{F6}||exa||shot:stronghold-typing||{ESC}||{F6}||about{DOWN}" $above $few
Write-Host "crashes: $($crashes -join '; ')"
