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
$right = '"sidebarSide": "right"'
$many = ($urls[1..26] -join "|"); $few = ($urls[1..3] -join "|")
function Tour($name, $keys, $settings, $tabs, $page = $one, $scale = "", $dark = $false, $linger = 58) {
  if (($script:turn++ % $Parts) -ne $Part) { return }
  $env:ARGO_TEST_TABS = $tabs; $env:ARGO_TEST_SCALE = $scale; $env:ARGO_TEST_DARK = if ($dark) { "1" } else { "" }
  if (-not $dark) { Remove-Item Env:ARGO_TEST_DARK -ErrorAction SilentlyContinue }
  try { Test-Argo "t-$name" $page $keys $null $null "loaded *" $null "{$settings}" $null $linger | Out-Host } catch { Write-Host "t-$name threw: $_" }
}
Tour "many" "size:900,600||chord:11+31||chord:11+39||shot:many-last||tabbar:||pull:-600||shot:many-up||row:4||wheel:-5||shot:many-wheel||chord:11+54||$($urls[28]){ENTER}||shot:many-new" $base $many
Tour "few" "size:1100,700||shot:few||edge:||drag:-150||shot:thin||edge:||drag:300||shot:wide||{F6}||edit space{ENTER}||shot:wide-editor||size:900,420||shot:wide-editor-short" $base $few
Tour "right" "size:1100,700||shot:right||tabbar:||shot:right-bar||{F3}||page||shot:right-find||{ESC}||menubutton:||click:||shot:right-menu||{ESC}||chord:11+53||shot:right-hidden" "$base, $right" $many
Tour "above-right" "size:1100,700||shot:above-right||menubutton:||click:||shot:above-right-menu||{ESC}||{F6}||page||shot:above-right-typing||size:700,500||shot:above-right-narrow" "$above, $right" $few
Tour "floats-right" "size:1000,650||mouse:0||shot:floats-right||chord:11+4C||page||shot:floats-right-typing||{ESC}||chord:11+53||chord:11+4C||shot:floats-alone" "$floats, $right" $few
Tour "dark" "size:1100,700||chord:11+39||shot:dark-many||menubutton:||click:||shot:dark-menu||{ESC}||row:2||rclick:||shot:dark-row-menu||{ESC}||edge:||drag:-150||shot:dark-thin" $base $many $one "" $true
Tour "dark-above" "size:900,600||shot:dark-above||{F6}||page||shot:dark-above-typing||size:660,500||shot:dark-above-narrow||{ESC}||shot:dark-above-back" $above $many $one "" $true
Tour "downloads" "size:900,560||shot:downloads-notice||chord:11+10+4A||shot:downloads" $base $many $download
Tour "downloads-dark" "size:900,560||chord:11+10+4A||shot:downloads-dark" $base $many $download "" $true
Tour "little-dark" "{F6}||new little window{ENTER}||shot:little-dark||$($urls[4]){ENTER}||shot:little-dark-page" $base $few $one "" $true
Tour "little" "{F6}||new little window{ENTER}||shot:little||$($urls[4]){ENTER}||shot:little-page" $base $few
Tour "stronghold" "{F6}||new stronghold window{ENTER}||shot:stronghold||menubutton:||click:||shot:stronghold-menu" $above $few
Tour "s150" "size:1500,900||chord:11+39||shot:s150-many||menubutton:||click:||shot:s150-menu||{ESC}||row:3||shot:s150-row||rclick:||shot:s150-row-menu||{ESC}||tabbar:||pull:-900||shot:s150-up" $base $many $one "1.5"
Tour "s150-above" "size:1500,900||shot:s150-above||menubutton:||click:||shot:s150-above-menu||{ESC}||{F6}||page||shot:s150-above-typing||{ESC}||edge:||drag:90||shot:s150-drag" $above $few $one "1.5"
Tour "s125" "chord:11+39||shot:s125||menubutton:||click:||shot:s125-menu||{ESC}||{F6}||edit space{ENTER}||shot:s125-editor" $base $many $one "1.25"
Tour "s150-small" "{F6}||keyboard shortcuts{ENTER}||shot:s150-essentials||{ESC}||{F6}||privacy snapshot{ENTER}||shot:s150-privacy||{ESC}||{F6}||about{ENTER}||shot:s150-about" $base $few "https://example.com/" "1.5"
Tour "s175" "shot:s175||menubutton:||click:||shot:s175-menu||{ESC}||{F6}||edit theme{ENTER}||shot:s175-theme" $base $many $one "1.75"
Tour "s200" "shot:s200||menubutton:||click:||shot:s200-menu||{ESC}||{F6}||edit space{ENTER}||shot:s200-editor" $base $few $one "2"
if ($Part -eq $Parts - 1) {
  Remove-Item Env:ARGO_TEST_TABS, Env:ARGO_TEST_SCALE, Env:ARGO_TEST_DARK -ErrorAction SilentlyContinue
  $from = $source.IndexOf("  # Pulled as small as it goes"); $to = $source.IndexOf("  # The mouse: a press on History in it")
  $checks = @()
  . ([scriptblock]::Create($source.Substring($from, $to - $from)))
  Write-Host "new checks failed: [$(($checks | Where-Object { $_ }) -join '; ')]"
}
Write-Host "crashes: $($crashes -join '; ')"
