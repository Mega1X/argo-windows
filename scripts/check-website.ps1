# Opens example.com in a built Argo, the way a person would, and fails unless it
# loads. Used by the Windows build; runs on any Windows desktop.
#
#   scripts\check-website.ps1 build\Release
#
# The build is first copied to a new folder, as a downloaded zip would be, so it
# has none of the build folder's permissions. The checks:
#   typed     - starts Argo, types example.com in the address bar, presses Enter
#   click-address - example.com, then a click in the address field and "example.org": it replaces the address
#   argument  - starts Argo with https://example.com/ as its argument
#   restored  - with ArgoCoreC.dll: starts Argo again on typed's data, with nothing
#               typed or given, and expects the saved example.com tab to come back
#   completed - with ArgoCoreC.dll: a history.json that has example.com typed twice,
#               then "exam" and Enter in the address bar: the command bar completes
#               it and opens https://example.com/ (without it, Enter would search)
#   spaces    - with ArgoCoreC.dll: "new spa" and Enter runs New Space from the
#               command bar, its editor names it Work, then example.com opens in it
#   switched  - Argo again on spaces' data, which opens the first space: "work",
#               Down and Enter switches to Work, whose example.com tab loads
#   shared    - Argo again on spaces' data: example.org added to the first space's
#               favorites, Share Favorites from the bar, then Work: it lists it too
#   suggested - with ArgoCoreC.dll: "argo ship" typed, then a pause, Down and
#               Enter: the search engine's first suggestion, the second row, opens
#   reopened  - with ArgoCoreC.dll: an archive.json that has example.com closed,
#               then Ctrl+Shift+T on the start page: Restore Last Closed Tab
#               opens it again
#   archived  - with reopened's archive.json, example.com, then View Archive… from the
#               bar: Argo's archive page lists the closed example.com
#   blocked   - with ArgoCoreC.dll: a page on this PC that loads a script from
#               doubleclick.net, which Argo's list stops before it leaves
#   secure    - http://example.com/ as the argument opens https://example.com/:
#               "Always use secure connections" (HTTPS-Only Mode) is on
#   listed    - with EasyList switched on in settings.json, a page on this PC that
#               keeps asking example.com for /pagead/conversion.js: only EasyList
#               lists it, so it's stopped once Argo has fetched and loaded the list
#   hidden    - with EasyList switched on, example.com: once the list is in, the
#               page adds an element EasyList hides (.ad_banner) and reads its
#               display into its title, which Argo's stylesheet has made "none"
#   found     - example.com, then F3 and "domain": the find bar opens over the
#               page and finds the word in its heading
#   zoomed    - example.com, then "zoom in" from the bar: the page is at 110%
#   zoom-kept - Argo again on zoomed's data: example.com opens at 110% again
#   downloaded - a page on this PC that downloads a small file: it goes to the
#               Downloads folder and is kept in downloads.json
#   numbered  - Argo again on pinned's data with example.org: F6, then Ctrl+1
#               goes to the first tab, the pinned example.com
#   stepped   - Argo again on spaces' data: F6, then Ctrl+Alt+Right goes to the
#               next space, Work
#   swiped    - the same with two fingers sideways over the sidebar, and back; pinched: a page pinched inward is summarized
#   sidebar   - example.com, then Hide Sidebar from the bar: the sidebar hides
#   sidebar-kept - Argo again on sidebar's data: it opens with the sidebar hidden
#   history   - with completed's history.json, example.com, then Ctrl+Y on the page:
#               View History opens Argo's history page, which lists example.com
#   cleared   - with completed's history.json, example.com, then Clear History… from
#               the bar, Shift+Tab to Clear and Space: the last hour's visit goes
#   renamed   - example.com, then Rename Tab… from the bar and "Docs": the tab keeps
#               the name, in sidebar.json
#   tab-icon  - example.com, then Change Icon… from the bar, Tab and Space for the first symbol, and Enter back in the
#               field: Windows draws it in colour
#   tab-icon-kept - the same data opened again: the tab has its icon from the file
#   tab-icon-site - then Use Site Icon: the site's is back
#   muted     - example.com, then Mute / Unmute Tab from the bar: the engine mutes
#               the page
#   cookies   - example.com, then Clear Cookies and Refresh from the bar: the engine
#               clears example.com's cookies and the page loads again
#   pasted    - example.com and "example.org" on the check's clipboard, then Ctrl+Alt+V
#               with the page's keys: the page says it isn't typing
#   paste-bar - the same, then Paste and Go from the bar: it opens example.org as an address
#   settings  - example.com, then Settings… from the bar and Down on its first control:
#               the search engine becomes DuckDuckGo in settings.json
#   settings-switch - the same, then Tab and Space: search suggestions turn on
#   windows   - example.com, then Ctrl+N: a second window opens, on a new space since
#               the only one is shown
#   windows-kept - Argo again on windows' data, with example.org: both windows open
#               again (windows.json), example.org in the one in front
#   split     - example.com, then Add Split View from the bar and example.org typed in
#               the new pane: the window shows both, side by side
#   split-kept - Argo again on split's data: the split comes back with its two panes
#   imported  - example.com, then Import Bookmarks… from the bar with a Chrome profile the
#               check makes (ARGO_TEST_LOCALAPPDATA): its bookmark comes over as a space, and its
#               last session's open tab in that space's Today
#   markdown  - example.com, then Ctrl+Alt+Shift+C: Copy URL as Markdown copies
#               "[Example Domain](https://example.com/)"
#   shield    - example.com with no history: it opens shielded, the engine's JIT setting
#               for it blocked, and the page has neither WebAssembly nor WebGPU
#   shield-familiar - example.com with three visits in history.json: it opens as usual,
#               with WebAssembly
#   shield-off - example.com, then Extra Protection on This Site from the bar: the shield
#               turns off for it
#   duplicated - example.com, then Duplicate Tab from the bar: a copy goes right after it,
#               in the background
#   revealed  - example.com, Ctrl+S to hide the sidebar, then Reveal Tab in Sidebar from the
#               bar: the sidebar comes back
#   quote     - a page on this PC whose text is selected, then Copy URL as Quote from the
#               bar: it copies the words in quotes with a link that scrolls to them
#   pip       - a page on this PC playing a canvas's stream in a muted video, then
#               Picture in Picture from the bar: the page's video pops out
#   auto-pip - a video playing with sound, then Ctrl+Page Up to another tab: it pops out, and comes home on the way back
#   paused    - the same page, then Pause All Media from the bar: its video pauses,
#               and the toast says "Paused 1 Tab"
#   saved     - example.com, then Ctrl+Shift+S: Save Page As saves it as MHTML into the
#               check's folder (ARGO_TEST_SAVE_FOLDER), in place of the dialog
#   folder-preview, folder-preview-pick - the pointer rests on the closed folder: its tabs in a card, one
#               searched for and gone to with Enter
#   recent-pages - the pointer rests on a pinned tab at linear.app: the issues in history in a card, and a click opens one
#   mail-card, outlook-card, calendar-card - the same at Gmail, Outlook and Google Calendar, whose answers this PC's server gives: an unread mail and
#               a call that is on, and a click opens it
#   bar-spaces - "Only this space's tabs" off, then an address open in the space Work: the bar goes to its tab there
#   peek-in-tab - Ctrl-click on a Peek's Open as Tab, with the setting on: the page goes in the tab under it
#   new-document - New documents set to Google Docs in settings.json, then New Google Doc from the bar
#   exported  - Export Spaces from the bar writes a bookmarks file (ARGO_TEST_SAVE_FOLDER)
#   collapsed - Argo again on foldered's data: Collapse All Folders from the bar
#               closes Recipes, and the next launch (folders-closed) keeps it closed
#   stopped   - a page on this PC that goes on to an address that never answers, then
#               Ctrl+.: Stop Loading stops it
#   recent    - example.com, then example.org in a new tab and Ctrl+Tab: Next Recent Tab
#               goes back to example.com
#   tab-closed - example.com, then example.org in a new tab and Ctrl+W: the tab goes from the
#               sidebar and example.com is shown again (a page's close had waited forever)
#   last-tab  - example.com as the only tab and Ctrl+W: a new tab takes its place and Argo stays open
#   icons     - the space editor with three icons pressed in turn; icon-saved, icon-let-go and icon-typed save
#               one over a typed one, take it out by pressing it again, and type one beside another
#   reset     - example.com pinned, example.org typed in its tab, then Reset Pinned Tab from the
#               bar: it goes back to example.com
#   reset-all - the same, with Reset all tabs in this Space from the bar
#   appearance - example.com, then Switch to Dark Mode from the bar: the page prefers dark
#   split-pane - example.com, a split with example.org, then Switch to Next Split View: pane 1
#   capture   - example.com, then Capture Full Page (and capture-portrait: Capture in Portrait
#               Mode) from the bar: the page is copied as a picture, the portrait one 1170x2532
#   menu, menu-about - the menu button opens Argo's menu, and About Argo in it the About window (about-close: Escape)
#   about-screen - the About window opens on the screen Argo is on
#   menu-zoom, menu-bookmarks, menu-saved, menu-mouse, menu-beside, menu-again - zoom from its row, the page added to the favorites and
#               opened from Bookmarks, a row pressed, and the menu closed by a press on the page or on its button
#   menu-updates - Check for updates in the menu (Alt+F): the About window finds one ready, and its button restarts
#   now-playing - a page's song goes on in a tab behind: a card at the sidebar's foot pauses it, plays it and goes to it
#   video-ad  - a video ad run to its end, and its card's Skip button given a real press
#   capture-area - Ctrl+Shift+2 and a drag on the page: that part is copied; capture-area-off: Esc calls it off
#   back      - example.com, example.org typed over it, then Go Back from the bar
#   split-copy - example.com, a split with example.org, then Copy Split as Markdown: both as links
#   collapse  - Argo again on pinned's data with example.org, then Collapse / Expand Pinned Tabs
#               from the bar: the pinned row goes; collapse-kept: the next launch keeps it collapsed
#   recent-spaces - Argo again on spaces' data with example.org, Next Space to Work, then Ctrl+`:
#               Next Recent Tab in All Spaces goes back to example.org in the first space
#   lookout   - a page from a server on this PC whose link fills it, and the pointer resting on
#               it: Lookout loads the linked page ahead (the server sees Sec-Purpose: prefetch)
#   lookout-off - the same page and rest with "lookout": false: nothing is loaded ahead
#   lookout-press - the same page, the pointer resting on the link and a click: the press
#               prerenders the linked page before the click lands
#   lookout-typed - example.org typed on the start page and a pause before Enter: Lookout
#               loads it in a hidden page, and Enter's tab takes that page
#   incognito - example.com, then New Incognito Window from the bar and example.org typed
#               in it: it loads there in a dark sidebar, and history.json, sidebar.json
#               and windows.json keep nothing of it
#   library  - View Media from the bar over a folder of the check's own (ARGO_TEST_MEDIA_FOLDER) with a picture, a
#               video and a text file: the page lists the two with Windows' small copy of the picture, and Tab, Tab, Tab,
#               Enter (Hide from Library on the newest) puts its path in settings.json's mediaHidden
#   library-preview - the same folder: the picture's tile opens its preview with Windows' bigger copy, Left steps to the
#               video, Right back, and Copy Image from its ⋯ menu puts it on the clipboard as a file and a picture
#   developer - example.com, then Toggle Developer Mode for this Site from the bar (its tabs show example.com) and
#               Ctrl+Shift+D: off again
#   popups   - the local server's /popup, whose script opens /popped without a click: the pop-up is held back, and
#               Open Blocked Pop-ups from the bar opens it as a tab
#   popups-allow - the same page, then Allow Pop-ups on This Site from the bar and Refresh the Page: it opens
#   sign-in-prompt - a page that asks the browser for a "Sign in with" prompt (FedCM), as Reddit does with Google's:
#               Argo goes on, and the page shows its own
#   toolbar-show, toolbar-kept, toolbar-hide - a right click beside the menu button puts the toolbar above the page, the next
#               launch has it there, with the sidebar hidden too, and its own menu puts it back
#   toolbar-floats, toolbar-pointer, toolbar-split - Automatically Hide Toolbar: Ctrl+L or the pointer at the page's top brings it
#               out over the page, and a split keeps it
#   sidebar-right - Settings from the bar, then Space on Sidebar on the right (the eighteenth control): it moves over
#   secure-dns - Settings from the bar, then Down on Secure DNS (the twenty-fifth control): the engine's Local State
#               turns it off
#   spell-check - Settings from the bar, then Space on Check spelling while typing (the one after it): off in the profile
#   page-lens - example.com, then Page Lens from the bar: the lens shows the page magnified in the middle, Right moves it
#               12 points and Escape closes it
#   speak     - Argo Speak on this PC's text field page with the English model and a sentence in Windows' voice:
#               Ctrl+Shift+Space twice (speak), the right Ctrl key held (speak-hold) and the address field
#               (speak-address) type the sentence; Escape cancels (speak-cancel); a password field (speak-secret) and a
#               profile without the model (speak-no-model) get nothing
#   tidy-download - a finished download with Tidy Downloads on gets a readable name (a stand-in for the model)
#   tidy-title - a tab pinned with Tidy Tab Titles on gets a shorter name (a stand-in for the model)
#   tidy-tabs - six Today tabs and Tidy Tabs from the bar: two groups (a stand-in for the model), which sidebar.json
#               keeps as the Mac's tab groups
#   tidy-groups - the same data folder again: the groups come back with their tabs
#   preview  - a rest on a link to example.com with Shift held and 5-Second Previews on: its card opens and is
#               answered (a stand-in for the model)
#   peek      - a link clicked with Shift held opens over the page, and Esc closes it (peek-expand: Ctrl+O makes it a tab;
#               peek-pinned: a pinned tab's link to another site)
#   tab-sleep - a tab out of sight sleeps and loads again when it's shown (tab-sleep-typed: not with text typed in it)
#   page-hung - a page that stops answering after a click: Argo asks after fifteen seconds, and Reload loads it again
#   page-stopped - every page process ended from outside: Argo asks, and Reload loads the page again
#   menu-pin, menu-favorite - a tab pinned, and added to the favorites, from its menu in the sidebar
#   page-pin - the tab pinned from the menu of a right click on its page
#   history-menu - a link followed, then a right click on Back: Down and Return go to the page before
#               (history-hold: the same with the button held down; history-tab: a click with Ctrl opens it in a new tab)
#   site-search - "youtu", Tab and words: YouTube's own search opens
#   scope-tabs, scope-actions - "%" Tab scopes the bar to the open tabs and Backspace takes it back; Tab on the empty
#               field lists the browser's actions
#   instant-links - Shift+Enter on a search with Instant Links on: its top two results from a stand-in results page
#               open as tabs (a stand-in for the model)
#   proof    - a draft on this PC, then Alt+Shift+P: Argo Proof's engine page loads and its two suggestions come back,
#               and the draft never reaches the log
#   proof-release - the engine's page goes after a while, and the window stays
#   proof-auto - the same with the site in proofSites and no key: the draft is checked by itself
#   proof-site - Check Writing on This Site from the bar: settings.json keeps the site and the draft is checked
#   proof-off - Alt+Shift+P with Settings ▸ Argo Proof off: nothing runs, even on a site turned on
#   proof-rewrite - selected words, then Alt+Shift+R: Fix just this opens on them
#   proof-desk - Open Writing Desk from the bar, then Try an example: its two suggestions come back
#   proof-instruct - Rewrite with an Instruction, typed: only its style reaches the page's Fix just this
#   proof-instruct-none - the same with nothing selected: Argo says to select text
#   proof-instruct-speak - the same, spoken (a recording) and heard by argo-speak.exe
#   max      - Settings, then Ask About This Page switched on: argo-model.exe is set up with its package identity
#   ask-off  - a page on this PC, then Ask About This Page from the bar: off until Settings turns it on
#   ask      - the same with askOnPage on: the Ask window finds the question's passage, Summarize This Page the page's
#               three, and a passage pressed finds itself on the page
#   live-folder - New Live Folder… from the bar, GitLab at a server on this PC: signed in by the page's cookie, the
#               folder fills with its two merge requests and sidebar.json keeps them
#   agents-on - Agents… from the bar and its switch: Argo listens for agents on this PC
#   agents   - an agent (scripts/check-agent-client.ps1) starts argo-mcp.exe: Argo asks, Tab and Enter allow it, and
#               it works in a tab of its own behind the person's
#   agents-take-over - the same agent again: PowerShell started it, so Argo asks again, and at work, Ctrl+.
#               disconnects it
#   link-route - Air Traffic Control… from the bar, a new route for example.org to the first space, then Argo started
#               again with that page: it opens in the space, not a Little Window
#   link-typed - the same address typed in a new window, on another space: it opens in the route's space
#   theme    - Edit Theme Color… from the bar, then Tab past the pad and Appearance to the sixth preset and Space: the space's sidebar takes it
#   theme-dark, windows-dark - Appearance's Dark turns the sidebar dark at once; a space on Automatic is dark while Windows is
#   sync-one, sync-two, sync-add, sync-back - Settings sync through a folder: a second Argo takes the first one's
#               sidebar, adds a tab, and the first shows it beside its own
#   zap      - a page with an ad: New Boost, Zap in its editor, a click on the ad and "Zap this": the boost hides it
#   shortcuts - Change Keyboard Shortcuts… from the bar: New Folder… gets Ctrl+Shift+1, which then makes one (shortcuts-key),
#               and does so after the page when websites come first (shortcuts-websites)
#   boost    - example.com with its boost in boosts.json: the page gets its stylesheet and script; New Boost from the
#               bar opens it beside the window, and Invert lightness turned on there is kept in boosts.json
#   tasks    - example.com, then Open Task Manager from the bar: the page lists the browser's process first and
#               example.com's page among the processes
#   stronghold - example.com, then New Stronghold Window from the bar and example.org typed in it: it loads there
#               in Midnight, shielded (no JIT), and history.json, sidebar.json and windows.json keep nothing of it
#   banners   - with "Block cookie banners" on in settings.json, a page on this PC
#               with a OneTrust banner: the page reads the banner's display into
#               its title, and Argo's stylesheet has made it "none"
# A build with ArgoCoreC.dll beside argo.exe must also log that ArgoCore loaded.
# Each leaves a screenshot and Argo's log in .\check, and prints a half-size
# screenshot as base64 between "screenshot-base64-begin/end" lines.
param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
# A chord pressed key by key ("chord:11+31" is Ctrl+1), each key down before the
# next and up in reverse: SendKeys can let Ctrl up before the key it holds.
Add-Type -Namespace Argo -Name Keys -MemberDefinition '[DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra); [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y); [DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra); [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window); [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr window, IntPtr after, int x, int y, int width, int height, uint flags); [DllImport("user32.dll")] public static extern int GetWindowTextLength(IntPtr window); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr window, out uint process);'
# Argo's log says where things are in its own points; the pointer goes by the screen's pixels (ARGO_TEST_SCALE of them a point).
function Get-Scaled($value) { [int]([double]$value * $(if ($env:ARGO_TEST_SCALE) { [double]$env:ARGO_TEST_SCALE } else { 1 })) }
function Set-Pointer($x, $y) { $null = [Argo.Keys]::SetCursorPos((Get-Scaled $x), (Get-Scaled $y)) }
function Send-Chord($keys) {
  $codes = @($keys -split '\+' | ForEach-Object { [byte][Convert]::ToInt32($_, 16) })
  foreach ($code in $codes) { [Argo.Keys]::keybd_event($code, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 80 }
  [array]::Reverse($codes)
  foreach ($code in $codes) { [Argo.Keys]::keybd_event($code, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 80 }
}

# "hold:11+09+09": the first key held down while each of the others is tapped, 700 ms apart, then let go 700 ms later
# (the tab switcher stays open while Ctrl is held).
# The right-hand Ctrl and Alt (A3, A5) go as the extended keys they are.
function Send-Held($keys) {
  $codes = @($keys -split '\+' | ForEach-Object { [byte][Convert]::ToInt32($_, 16) })
  $extended = if ($codes[0] -eq 0xA3 -or $codes[0] -eq 0xA5) { 1 } else { 0 }
  [Argo.Keys]::keybd_event($codes[0], 0, $extended, [UIntPtr]::Zero)
  foreach ($code in ($codes | Select-Object -Skip 1)) {
    Start-Sleep -Milliseconds 700
    [Argo.Keys]::keybd_event($code, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 60
    [Argo.Keys]::keybd_event($code, 0, 2, [UIntPtr]::Zero)
  }
  Start-Sleep -Milliseconds 700
  [Argo.Keys]::keybd_event($codes[0], 0, 2 + $extended, [UIntPtr]::Zero)
}

$copy = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-copy"
if (Test-Path $copy) { Remove-Item $copy -Recurse -Force }
Copy-Item $Build $copy -Recurse
$exe = Join-Path $copy "argo.exe"
$out = Join-Path (Get-Location) "check"
New-Item -ItemType Directory -Force $out | Out-Null

function Save-Screen($name) {
  $screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $shot = New-Object System.Drawing.Bitmap $screen.Width, $screen.Height
  [System.Drawing.Graphics]::FromImage($shot).CopyFromScreen($screen.Location, [System.Drawing.Point]::Empty, $screen.Size)
  $shot.Save((Join-Path $out "$name.png"))
  $small = New-Object System.Drawing.Bitmap $shot, ([int]($screen.Width / 2)), ([int]($screen.Height / 2))
  $stream = New-Object System.IO.MemoryStream
  $small.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
  Write-Host "screenshot-base64-begin $name"
  Write-Host ([Convert]::ToBase64String($stream.ToArray()))
  Write-Host "screenshot-base64-end"
}

# The last line of Argo's log like $pattern. A slow machine takes its time to open the page that writes it: ten seconds
# at most.
function Wait-Said($log, $pattern) {
  for ($wait = 0; ; $wait++) {
    $said = Select-String -Path $log -Pattern $pattern | Select-Object -Last 1
    if ($said -or $wait -ge 10) { return $said }
    Start-Sleep 1
  }
}

function Test-Argo($name, $argument, $typed, $reuse, $history, $expect, $logged, $settings, $archive, $linger, $closes) {
  $data = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-$(if ($reuse) { $reuse } else { $name })"
  $result = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-$name.txt"
  Remove-Item $result -Force -ErrorAction SilentlyContinue
  if (-not $reuse) { Remove-Item $data -Recurse -Force -ErrorAction SilentlyContinue }
  if ($history -or $settings -or $archive) { New-Item -ItemType Directory -Force $data | Out-Null }
  if ($archive) { [System.IO.File]::WriteAllText((Join-Path $data "archive.json"), $archive) }
  if ($history) { [System.IO.File]::WriteAllText((Join-Path $data "history.json"), $history) }
  if ($settings) { [System.IO.File]::WriteAllText((Join-Path $data "settings.json"), $settings) }
  $env:ARGO_DATA_DIR = $data
  $env:ARGO_CHECK_FILE = $result
  # Seconds the window stays after the page loads, for keys typed after it.
  $env:ARGO_CHECK_LINGER = if ($linger) { "$linger" } else { "" }
  if ($argument) {
    $argo = Start-Process $exe -ArgumentList $argument -PassThru
  } else {
    $argo = Start-Process $exe -PassThru
  }
  $null = $argo.Handle  # kept, so its exit code can be read
  if ($typed) {
    # The start page puts the cursor in the address bar.
    Start-Sleep 10
    $shell = New-Object -ComObject WScript.Shell
    $null = $shell.AppActivate($argo.Id)
    Start-Sleep 1
    # Now and then that leaves another window in front, or one of Argo's own without a title, and every key is lost.
    for ($try = 1; $try -le 5; $try++) {
      $front = [Argo.Keys]::GetForegroundWindow()
      [uint32]$owner = 0
      $null = [Argo.Keys]::GetWindowThreadProcessId($front, [ref]$owner)
      if ($owner -eq $argo.Id -and [Argo.Keys]::GetWindowTextLength($front) -gt 0) { break }
      Write-Host "$name`: process $owner is in front, not Argo's window ($($argo.Id)): bringing it back, try $try"
      # Windows lets the program that sent the last key choose the window in front; F24 does nothing.
      [Argo.Keys]::keybd_event(0x87, 0, 0, [UIntPtr]::Zero); [Argo.Keys]::keybd_event(0x87, 0, 2, [UIntPtr]::Zero)
      $argo.Refresh()
      $null = [Argo.Keys]::SetForegroundWindow($argo.MainWindowHandle)
      Start-Sleep 1
    }
    # "||" between keystrokes waits two seconds there.
    foreach ($part in ($typed -split '\|\|')) {
      if ($part.StartsWith("chord:")) { Send-Chord $part.Substring(6) }
      elseif ($part.StartsWith("hold:")) { Send-Held $part.Substring(5) }
      elseif ($part.StartsWith("mouse:")) {
        # "mouse:-80" puts the pointer 80 pixels left of the screen's middle, where the page is.
        $screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
        $null = [Argo.Keys]::SetCursorPos([int]($screen.Width / 2) + [int]$part.Substring(6), [int]($screen.Height / 2))
      }
      elseif ($part.StartsWith("launch:")) {
        # Argo started again with a page, as a link from another app starts it: the running one takes it.
        $null = Start-Process $exe -ArgumentList $part.Substring(7) -PassThru
      }
      elseif ($part.StartsWith("until:")) {
        # Waits for a line of Argo's log, thirty seconds at most: a slow machine takes its time to hear words.
        for ($wait = 0; $wait -lt 30; $wait++) {
          if (Select-String -Path (Join-Path $data "argo.log") -Pattern $part.Substring(6) -SimpleMatch -Quiet) { break }
          Start-Sleep 1
        }
      }
      elseif ($part -eq "endpages:") {
        # Ends the processes of Argo's pages, as Windows does to one that crashes.
        Get-CimInstance Win32_Process | Where-Object { $_.ParentProcessId -eq $argo.Id -and $_.CommandLine -like "*--type=renderer*" } |
          ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
      }
      elseif ($part -eq "back:") {
        # The pointer over the Back button, where Argo's log says it is.
        $at = Wait-Said (Join-Path $data "argo.log") "check: back is at (\d+) (\d+)"
        if ($at) { Set-Pointer $at.Matches[0].Groups[1].Value $at.Matches[0].Groups[2].Value }
        else { Write-Host "$name`: the log doesn't say where Back is" }
      }
      elseif ($part -eq "address:") {
        # The pointer over the address field, where Argo's log says it is.
        $at = Wait-Said (Join-Path $data "argo.log") "check: address field is at (\d+) (\d+)"
        if ($at) { Set-Pointer $at.Matches[0].Groups[1].Value $at.Matches[0].Groups[2].Value }
        else { Write-Host "$name`: the log doesn't say where the address field is" }
      }
      elseif ($part -match "^size:(\d+),(\d+)$") {
        # "size:700,500" makes the window in front that big, as dragging its edge does, in the screen's corner.
        $null = [Argo.Keys]::SetWindowPos([Argo.Keys]::GetForegroundWindow(), [IntPtr]::Zero, 0, 0, [int]$Matches[1], [int]$Matches[2], 0x14)
      }
      elseif ($part.StartsWith("shot:")) {
        # A picture now: the one at the end comes once Argo's windows have gone.
        Save-Screen $part.Substring(5)
      }
      elseif ($part -eq "menubutton:") {
        # The pointer over the menu button, where Argo's log says it is.
        $at = Wait-Said (Join-Path $data "argo.log") "check: menu button is at (\d+) (\d+)"
        if ($at) { Set-Pointer $at.Matches[0].Groups[1].Value $at.Matches[0].Groups[2].Value }
        else { Write-Host "$name`: the log doesn't say where the menu button is" }
      }
      elseif ($part -eq "tabbar:") {
        # The pointer over the tab list's scroll bar, where Argo's log says it is.
        $at = Wait-Said (Join-Path $data "argo.log") "check: tab bar is at (\d+) (\d+)"
        if ($at) {
          # The picture has to show it, too: what the rows scroll in can lie over it, or the engine's
          # bar, which is wider and of another colour than the sidebar.
          $x = Get-Scaled $at.Matches[0].Groups[1].Value; $y = Get-Scaled $at.Matches[0].Groups[2].Value
          $spot = New-Object System.Drawing.Bitmap 19, 1
          [System.Drawing.Graphics]::FromImage($spot).CopyFromScreen($x - 8, $y, 0, 0, (New-Object System.Drawing.Size 19, 1))
          $beside = $spot.GetPixel(3, 0).ToArgb()
          $script:tabBarSeen = $spot.GetPixel(8, 0).ToArgb() -ne $beside -and $spot.GetPixel(18, 0).ToArgb() -eq $beside
          Set-Pointer $at.Matches[0].Groups[1].Value $at.Matches[0].Groups[2].Value
        }
        else { Write-Host "$name`: the log doesn't say where the tabs' scroll bar is" }
      }
      elseif ($part -match "^icon:(\d+)$") {
        # The pointer over one of the space editor's icons, where Argo's log says it is; "icon:25" is Save, after the 24.
        $number = [int]$Matches[1]
        $at = Wait-Said (Join-Path $data "argo.log") "check: icons \d+ of \d+ in sight, at (.*)$"
        $places = if ($at) { @($at.Matches[0].Groups[1].Value.Trim() -split " ") } else { @() }
        if ($places.Count -ge $number) { $xy = $places[$number - 1] -split ","; Set-Pointer $xy[0] $xy[1] }
        else { Write-Host "$name`: the log doesn't say where icon $number is" }
      }
      elseif ($part -eq "peekexpand:") {
        # The pointer over a Peek's Open as Tab, where Argo's log says it is.
        $at = Wait-Said (Join-Path $data "argo.log") "check: peek expand is at (\d+) (\d+)"
        if ($at) { Set-Pointer $at.Matches[0].Groups[1].Value $at.Matches[0].Groups[2].Value }
        else { Write-Host "$name`: the log doesn't say where the Peek's Open as Tab is" }
      }
      elseif ($part.StartsWith("at:")) {
        # "at:now playing button" puts the pointer where Argo's log says that is.
        $what = $part.Substring(3)
        $at = Wait-Said (Join-Path $data "argo.log") "check: $what is at (\d+) (\d+)"
        if ($at) { Set-Pointer $at.Matches[0].Groups[1].Value $at.Matches[0].Groups[2].Value }
        else { Write-Host "$name`: the log doesn't say where the $what is" }
      }
      elseif ($part -eq "zapthis:") {
        # The pointer over "Zap this", where Argo's log says it is.
        $at = Wait-Said (Join-Path $data "argo.log") "check: zap asks at (\d+) (\d+)"
        if ($at) { Set-Pointer $at.Matches[0].Groups[1].Value $at.Matches[0].Groups[2].Value }
        else { Write-Host "$name`: the log doesn't say where Zap this is" }
      }
      elseif ($part -match "^(row|dragto):(\d+)(?:,(-?\d+))?$|^edge:(?<down>\d+)?$|^drag:(-?\d+)(?:,(?<fall>-?\d+))?$|^pull:(?<pull>-?\d+)$") {
        # The sidebar's rows and edge, where Argo's log says they are: "row:2" and "edge:" put the pointer there,
        # "edge:240" on the edge's line 240 below where the pointer is,
        # "dragto:3,10" drags from the pointer to 10 pixels below the middle of the third row, "drag:60" 60 to the right, "drag:60,40" 40 down as well,
        # "pull:60" 60 down.
        $row = $Matches[2]; $below = [int]$Matches[3]; $right = $Matches[4]; $down = $Matches["down"]; $pull = $Matches["pull"]; $fall = [int]$Matches["fall"]; $drags = $pull -or $part.StartsWith("drag")
        $from = [System.Windows.Forms.Cursor]::Position
        $to = $null
        $at = Wait-Said (Join-Path $data "argo.log") "check: sidebar edge (\d+) (\d+), rows(.*)$"
        if ($pull) { $to = @($from.X, ($from.Y + [int]$pull)) }
        elseif ($right) { $to = @(($from.X + [int]$right), ($from.Y + $fall)) }
        elseif ($at -and -not $row) { $to = @((Get-Scaled $at.Matches[0].Groups[1].Value), $(if ($down) { $from.Y + [int]$down } else { Get-Scaled $at.Matches[0].Groups[2].Value })) }
        elseif ($at) {
          $places = $at.Matches[0].Groups[3].Value.Trim() -split " "
          if ($places.Count -ge [int]$row) { $xy = $places[[int]$row - 1] -split ","; $to = @((Get-Scaled $xy[0]), ((Get-Scaled $xy[1]) + $below)) }
        }
        if (-not $to) { Write-Host "$name`: the log doesn't say where $part is" }
        elseif (-not $drags) { $null = [Argo.Keys]::SetCursorPos($to[0], $to[1]) }
        else {
          [Argo.Keys]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 200
          foreach ($step in 1..10) {
            $null = [Argo.Keys]::SetCursorPos($from.X + [int](($to[0] - $from.X) * $step / 10), $from.Y + [int](($to[1] - $from.Y) * $step / 10))
            Start-Sleep -Milliseconds 80
          }
          Start-Sleep -Milliseconds 300
          [Argo.Keys]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero)
        }
      }
      elseif ($part -match "^move:(-?\d+)(?:,(-?\d+))?$") {
        # "move:200,-40" puts the pointer 200 pixels right of where it is and 40 above.
        $from = [System.Windows.Forms.Cursor]::Position
        $null = [Argo.Keys]::SetCursorPos($from.X + [int]$Matches[1], $from.Y + [int]$Matches[2])
      }
      elseif ($part -match "^wheel:(-?\d+)$") {
        # "wheel:-3" turns the wheel three notches down where the pointer is.
        $turn = [BitConverter]::ToUInt32([BitConverter]::GetBytes([int]$Matches[1] * 120), 0)
        [Argo.Keys]::mouse_event(0x800, 0, 0, $turn, [UIntPtr]::Zero)
      }
      elseif ($part -match "^swipe:(-?\d+)$") {
        # "swipe:300" is two fingers going 300 sideways on a touchpad, towards the next space, as Windows tells of them:
        # a wheel turned sideways in small steps.
        $steps = [Math]::Max(1, [int]([Math]::Abs([int]$Matches[1]) / 30))
        $turn = [BitConverter]::ToUInt32([BitConverter]::GetBytes([int]([int]$Matches[1] / $steps)), 0)
        foreach ($step in 1..$steps) { [Argo.Keys]::mouse_event(0x1000, 0, 0, $turn, [UIntPtr]::Zero); Start-Sleep -Milliseconds 10 }
      }
      elseif ($part -eq "press:") {
        # A left press held for a second.
        [Argo.Keys]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep 1
        [Argo.Keys]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero)
      }
      elseif ($part -eq "rclick:") {
        # A right press and release where the pointer is.
        [Argo.Keys]::mouse_event(8, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::mouse_event(16, 0, 0, 0, [UIntPtr]::Zero)
      }
      elseif ($part -eq "rhold:") {
        # A right press held for a second.
        [Argo.Keys]::mouse_event(8, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep 1
        [Argo.Keys]::mouse_event(16, 0, 0, 0, [UIntPtr]::Zero)
      }
      elseif ($part -eq "ctrlclick:") {
        # A left press and release where the pointer is, with Ctrl held.
        [Argo.Keys]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero)
      }
      elseif ($part -eq "ctrlaltclick:") {
        # A left press and release where the pointer is, with Ctrl and Alt held.
        foreach ($key in 0x11, 0x12) { [Argo.Keys]::keybd_event($key, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120 }
        [Argo.Keys]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        foreach ($key in 0x12, 0x11) { [Argo.Keys]::keybd_event($key, 0, 2, [UIntPtr]::Zero) }
      }
      elseif ($part -eq "shiftclick:") {
        # A left press and release where the pointer is, with Shift held.
        [Argo.Keys]::keybd_event(0x10, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::keybd_event(0x10, 0, 2, [UIntPtr]::Zero)
      }
      elseif ($part -eq "click:") {
        # A left press and release where the pointer is.
        [Argo.Keys]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 120
        [Argo.Keys]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero)
      }
      else { $shell.SendKeys($part) }
      Start-Sleep 2
    }
  }
  $deadline = (Get-Date).AddSeconds(90)
  while (-not (Test-Path $result) -and (Get-Date) -lt $deadline) { Start-Sleep 1 }
  Start-Sleep 2
  Save-Screen $name
  # Seconds Argo gets to close by itself after that ($closes: longer for work that goes on after the keys).
  $ended = $argo.WaitForExit(1000 * $(if ($closes) { $closes } else { 30 }))
  $closed = -not $ended -and (Test-Path (Join-Path $data "argo.log")) -and (Select-String -Path (Join-Path $data "argo.log") -SimpleMatch "check: window closes" -Quiet)
  # The window may have closed just now: Argo gets its time to end from there.
  if ($closed) { $ended = $argo.WaitForExit(20000) }
  if (-not $ended) {
    $argo.Kill(); Write-Host "$name`: Argo was still running"
    # Its window went and Argo stayed: nothing after its end happens either.
    if ($closed) { $script:crashes += "$name`: Argo stayed after its window closed" }
  }
  # A crash on the way out loses what comes after it: a kept update's installer never starts.
  elseif ($argo.ExitCode -ne 0) { $script:crashes += "$name`: Argo ended with 0x$('{0:X}' -f $argo.ExitCode)"; Write-Host $script:crashes[-1] }
  $log = Join-Path $data "argo.log"
  if (Test-Path $log) {
    Copy-Item $log (Join-Path $out "$name.log")
    Get-Content $log | Select-String "check:|argocore:|blocker:" | ForEach-Object { Write-Host "$name`: $_" }
  }
  # A build that ships ArgoCore must run on it, not on the C++ stand-ins.
  if ((Test-Path (Join-Path $copy "ArgoCoreC.dll")) -and
      -not ((Test-Path $log) -and (Select-String -Path $log -Pattern "argocore: ArgoCore " -Quiet))) {
    return "$name`: ArgoCoreC.dll is there but Argo didn't load it"
  }
  # A row that grows pushes New tab and the tabs out of sight: every check after it would fail too, two hours later.
  if ((Test-Path $log) -and (Select-String -Path $log -SimpleMatch "check: a sidebar row is too tall" -Quiet)) {
    throw "$name`: a sidebar row is too tall"
  }
  if ((Test-Path $log) -and (Select-String -Path $log -SimpleMatch "check: the engine's scroll bar is in sight" -Quiet)) {
    return "$name`: Windows' own scroll bar beside the tabs"
  }
  if ((Test-Path $log) -and (Select-String -Path $log -SimpleMatch "check: scroll bars around tabs that fit" -Quiet)) {
    return "$name`: scroll bars around tabs that fit"
  }
  $sidebar = Join-Path $data "sidebar.json"
  if (Test-Path $sidebar) { Write-Host "$name`: sidebar.json has $((Get-Item $sidebar).Length) bytes" }
  if (-not (Test-Path $result)) { return "$name`: never finished loading" }
  $text = (Get-Content $result -Raw).Trim()
  Write-Host "$name`: $text"
  if ($logged -and -not ((Test-Path $log) -and (Select-String -Path $log -Pattern $logged -SimpleMatch -Quiet))) {
    return "$name`: the log has no '$logged'"
  }
  if ($expect) {
    if ($text -like $expect) { return $null }
    return "$name`: $text, expected $expect"
  }
  if ($text.StartsWith("loaded 200 ")) { return $null }
  return "$name`: $text"
}

# Argo's window stayed open until the check was done with it: a hidden page closing must not take it along.
function Test-StaysOpen($name) {
  $log = Join-Path $out "$name.log"
  if (-not (Test-Path $log)) { return "$name`: no log" }
  $first = Select-String -Path $log -Pattern "check: check done", "check: window closes" | Select-Object -First 1
  if (-not $first -or $first.Line -notlike "*check done*") { return "$name`: the window closed by itself" }
  return $null
}

# A line that an earlier check's log has too, and as the last of its kind: what the window came to, not what it passed.
function Test-Log($name, $kind, $pattern) {
  $log = Join-Path $out "$name.log"
  if (-not (Test-Path $log)) { return "$name`: no log" }
  $last = Select-String -Path $log -Pattern $kind | Select-Object -Last 1
  if (-not $last) { return "$name`: the log has no '$kind'" }
  if ($last.Line -notmatch $pattern) { return "$name`: '$($last.Line)', expected '$pattern'" }
  return $null
}

# The checks on spaces' data start on the first space: Argo reopens its window on the
# space it showed last (windows.json), so that's forgotten before each.
function Reset-Windows($name) {
  Remove-Item (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-$name\windows.json") -Force -ErrorAction SilentlyContinue
}

$crashes = @()
$checks = @(
  (Test-Argo "typed" $null "example.com{ENTER}"),
  (Test-Argo "argument" "https://example.com/" $null)
)
if (Test-Path (Join-Path $copy "ArgoCoreC.dll")) {
  $checks += Test-Argo "restored" $null $null "typed"
  # The sidebar in the space's colour from edge to edge, and the shown tab's row in its own.
  $checks += Test-Log "restored" "check: sidebar (in its colors|colors wrong)" "in its colors"
  # A click in the address field selects the address, so what's typed next replaces it.
  $checks += Test-Argo "click-address" "https://example.com/" "address:||click:||example.org{ENTER}" $null $null "loaded 200 https://example.com/" "check: address https://example.org/" '{"searchSuggestions": false}' $null 20
  $seen = '[{"url":"https://example.com/","title":"Example Domain","lastVisit":"2026-12-01T09:00:00Z","visitCount":3,"typedCount":2}]'
  $checks += Test-Argo "completed" $null "exam{ENTER}" $null $seen "loaded 200 https://example.com/"
  $checks += Test-Argo "cleared" "https://example.com/" "{F6}||clear hist{ENTER}||chord:10+09||chord:20" $null $seen "loaded 200 https://example.com/" "check: cleared history, Last hour: 1 pages" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "renamed" "https://example.com/" "{F6}||rename tab{ENTER}||Docs{ENTER}" $null $null "loaded 200 https://example.com/" "check: tab named 'Docs'" '{"searchSuggestions": false}' $null 20
  # Settings > "Start on a new tab": that tab is in the sidebar, and a new one is shown.
  $checks += Test-Argo "start-new-tab" $null "example.com{ENTER}" "renamed" $null "loaded 200 https://example.com/" "check: starts on a new tab" '{"searchSuggestions": false, "startOnNewTab": true}' $null 15
  # Settings > "Warn before quitting": Quit asks, and Escape calls it off.
  $checks += Test-Argo "quit-asks" "https://example.com/" "{F6}||quit{ENTER}||until:check: quit asks: Quit Argo?||{ESC}" $null $null "loaded 200 https://example.com/" "check: quit called off" '{"searchSuggestions": false, "warnBeforeQuitting": true}' $null 25
  $checks += Test-Argo "tab-icon" "https://example.com/" "{F6}||change icon{ENTER}||{TAB}||{ }||chord:10+09||{ENTER}" $null $null "loaded 200 https://example.com/" "check: tab icon: in color" '{"searchSuggestions": false}' $null 25
  $checks += Test-Argo "tab-icon-kept" $null $null "tab-icon" $null "loaded 200 https://example.com/" "check: restored a tab's icon: in color"
  $checks += Test-Argo "tab-icon-site" $null "{F6}||use site icon{ENTER}" "tab-icon" $null "loaded 200 https://example.com/" "check: tab icon: the site's" $null $null 15
  $checks += Test-Argo "muted" "https://example.com/" "{F6}||mute tab{ENTER}" $null $null "loaded 200 https://example.com/" "check: tab muted, engine says muted" '{"searchSuggestions": false}' $null 20
  # Clear Browsing Data… (the Mac's ⇧⌘⌫): history from the time, and every cookie and cached file.
  $checks += Test-Argo "cleared-all" "https://example.com/" "{F6}||clear browsing{ENTER}||chord:10+09||chord:20" $null $seen "loaded 200 https://example.com/" "check: cleared browsing data: cookies in 1 profiles, cache through 1 windows" '{"searchSuggestions": false}' $null 20
  # Share… (the Mac's File ▸ Share…): Windows takes the page's link for its Share window, which the check doesn't open.
  $checks += Test-Argo "share" "https://example.com/" "{F6}||send link{ENTER}" $null $null "loaded 200 https://example.com/" "check: share: ready https://example.com/" '{"searchSuggestions": false}' $null 15
  # Language Settings: the codes typed become the profile's intl.accept_languages.
  $checks += Test-Argo "languages" "https://example.com/" "{F6}||language settings{ENTER}||fr; en{ENTER}" $null $null "loaded 200 https://example.com/" "check: languages: set fr,en (French, English)" '{"searchSuggestions": false}' $null 15
  # Change Profile: the space's editor, where its profile is chosen.
  $checks += Test-Argo "change-profile" "https://example.com/" "{F6}||change profile{ENTER}" $null $null "loaded 200 https://example.com/" "check: change profile: the space's editor" '{"searchSuggestions": false}' $null 15
  $checks += Test-Argo "cookies" "https://example.com/" "{F6}||clear cookies{ENTER}" $null $null "loaded 200 https://example.com/" "site data: cleared cookies of https://example.com, reloading" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "history" "https://example.com/" "chord:11+59" $null $seen "loaded 200 https://example.com/" "check: history page lists 1 pages" '{"searchSuggestions": false}' $null 20
  # Argo's own page has no address to show: not the last page's.
  $checks += Test-Log "history" "check: address field says" "says '', cursor at 0"
  # Paste and Go with the check's own clipboard: Ctrl+Alt+V with the page's keys (the page says
  # it isn't typing), then the bar's command, which opens example.org in a new tab.
  $env:ARGO_TEST_CLIPBOARD = "example.org"
  $checks += Test-Argo "pasted" "https://example.com/" "chord:11+12+56" $null $null "loaded 200 https://example.com/" "check: paste and go: page typing no" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "paste-bar" "https://example.com/" "{F6}||paste and go{ENTER}" $null $null "loaded 200 https://example.com/" "check: paste and go: address" '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_TEST_CLIPBOARD
  # Settings… from the bar: its first control (the search engine) has the keys, so Down picks
  # DuckDuckGo; then Tab and Space turn on search suggestions, which settings.json had off.
  $checks += Test-Argo "settings" "https://example.com/" "{F6}||settings{ENTER}||{DOWN}" $null $null "loaded 200 https://example.com/" "check: setting searchEngine=duckduckgo saved" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "settings-switch" "https://example.com/" "{F6}||settings{ENTER}||{TAB}||{ }" $null $null "loaded 200 https://example.com/" "check: setting searchSuggestions=1 saved" '{"searchSuggestions": false}' $null 20
  # New Window (Ctrl+N) with the one space shown: the second window gets a new space.
  $checks += Test-Argo "windows" "https://example.com/" "chord:11+4E" $null $null "loaded 200 https://example.com/" "check: new window on space" '{"searchSuggestions": false}' $null 20
  # Add Split View from the bar opens a pane beside example.com with the cursor in the address
  # field; example.org typed there loads in it, and the next launch has the split again.
  $checks += Test-Argo "split" "https://example.com/" "{F6}||add split{ENTER}||example.org{ENTER}" $null $null "loaded 200 https://example.com/" "check: split view: 2 panes" '{"searchSuggestions": false}' $null 20
  # The split's panes load beside the new page, so whichever page finishes first ends the check.
  $checks += Test-Argo "split-kept" "https://example.net/" $null "split" $null "loaded 200 https://example.*" "check: restored a split of 2 panes"
  # Import Bookmarks… from the bar, with the check's own Chrome profile in place of the PC's:
  # Shift+Tab to Import and Space, and its bookmark comes over as a new space.
  $importRoot = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-import"
  Remove-Item $importRoot -Recurse -Force -ErrorAction SilentlyContinue
  $chromeProfile = Join-Path $importRoot "Google\Chrome\User Data\Default"
  New-Item -ItemType Directory -Force $chromeProfile | Out-Null
  [System.IO.File]::WriteAllText((Join-Path $chromeProfile "Bookmarks"), '{"roots": {"bookmark_bar": {"type": "folder", "name": "Bookmarks bar", "children": [{"type": "url", "name": "Example", "url": "https://example.org/"}]}}}')
  # And its last session (a Sessions/Session_* file): one open tab on example.net, which comes over in Today.
  New-Item -ItemType Directory -Force (Join-Path $chromeProfile "Sessions") | Out-Null
  $sessionUrl = [System.Text.Encoding]::UTF8.GetBytes("https://example.net/")
  $fields = [System.Collections.Generic.List[byte]]::new()
  $fields.AddRange([System.BitConverter]::GetBytes([int32]7)); $fields.AddRange([System.BitConverter]::GetBytes([int32]0))
  $fields.AddRange([System.BitConverter]::GetBytes([int32]$sessionUrl.Length)); $fields.AddRange($sessionUrl)
  while ($fields.Count % 4) { $fields.Add(0) }
  $fields.AddRange([System.BitConverter]::GetBytes([int32]0))
  $session = [System.Collections.Generic.List[byte]]::new()
  $session.AddRange([System.Text.Encoding]::ASCII.GetBytes("SNSS")); $session.AddRange([System.BitConverter]::GetBytes([int32]3))
  $session.AddRange([System.BitConverter]::GetBytes([uint16]9)); $session.Add(0)
  $session.AddRange([System.BitConverter]::GetBytes([int32]1)); $session.AddRange([System.BitConverter]::GetBytes([int32]7))
  $session.AddRange([System.BitConverter]::GetBytes([uint16]($fields.Count + 5))); $session.Add(6)
  $session.AddRange([System.BitConverter]::GetBytes([int32]$fields.Count)); $session.AddRange($fields)
  [System.IO.File]::WriteAllBytes((Join-Path $chromeProfile "Sessions\Session_13380000000000000"), $session.ToArray())
  $env:ARGO_TEST_LOCALAPPDATA = $importRoot
  $checks += Test-Argo "imported" "https://example.com/" "{F6}||import book{ENTER}||chord:10+09||chord:20" $null $null "loaded 200 https://example.com/" "check: imported 1 bookmarks and 1 open tabs from Chrome into 1 spaces" '{"searchSuggestions": false}' $null 20
  # The first launch's welcome over the window: through its steps, Chrome imported (Shift+Tab twice from Continue to its
  # button) and Canva picked for the favorites. Done, it doesn't come back.
  $env:ARGO_TEST_WELCOME = "12"
  $checks += Test-Argo "welcome" "https://example.com/" "until:check: welcome open, 1 browsers||{ENTER}||{ENTER}||{ENTER}||chord:10+09||chord:10+09||chord:20||{ENTER}||chord:10+09||chord:10+09||chord:20||{TAB}{TAB}{ENTER}||{ENTER}||{ENTER}" $null $null "loaded 200 https://example.*/" "check: welcome finished, saved" '{"searchSuggestions": false}' $null 55
  $welcomeLog = Join-Path $out "welcome.log"
  foreach ($line in @("check: welcome imported 1 bookmarks and 1 open tabs from Chrome into 1 spaces", "check: welcome favorites 11 added")) {
    if (-not ((Test-Path $welcomeLog) -and (Select-String -Path $welcomeLog -Pattern $line -SimpleMatch -Quiet))) { $checks += "welcome: the log has no '$line'" }
  }
  # With nothing open yet, the import takes the place of the empty first space.
  $checks += Test-Argo "welcome-empty" $null "until:check: welcome open, 1 browsers||{ENTER}||{ENTER}||{ENTER}||chord:10+09||chord:10+09||chord:20" $null $null "loaded *" "check: welcome: the empty space went" '{"searchSuggestions": false}' $null 10
  $env:ARGO_TEST_WELCOME = "1"
  $checks += Test-Argo "welcome-once" "https://example.com/" $null "welcome" $null "loaded 200 https://example.*/" $null $null $null 5
  if (Select-String -Path (Join-Path $out "welcome-once.log") -Pattern "check: welcome open" -SimpleMatch -Quiet) { $checks += "welcome-once: the welcome came back" }
  # Firefox in place of Chrome (tests/fixtures/firefox): its bookmarks and open tab come over, and the favorites step then
  # offers the sites visited most in it, picked.
  $firefoxRoot = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-import-firefox"
  Remove-Item $firefoxRoot -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force (Join-Path $firefoxRoot "Mozilla") | Out-Null
  Copy-Item (Join-Path (Split-Path -Parent $PSScriptRoot) "tests\fixtures\firefox") (Join-Path $firefoxRoot "Mozilla\Firefox") -Recurse
  $env:ARGO_TEST_LOCALAPPDATA = $firefoxRoot
  $env:ARGO_TEST_WELCOME = "12"
  $checks += Test-Argo "welcome-firefox" "https://example.com/" "until:check: welcome open, 1 browsers||{ENTER}||{ENTER}||{ENTER}||chord:10+09||chord:10+09||chord:20||until:check: welcome offers Zephyr first||{ENTER}||{ENTER}||{ENTER}||{ENTER}" $null $null "loaded 200 https://example.*/" "check: welcome favorites 0,1,2 added" '{"searchSuggestions": false}' $null 45
  $welcomeLog = Join-Path $out "welcome-firefox.log"
  if (-not ((Test-Path $welcomeLog) -and (Select-String -Path $welcomeLog -Pattern "check: welcome imported 4 bookmarks and 1 open tabs from Firefox into 1 spaces" -SimpleMatch -Quiet))) {
    $checks += "welcome-firefox: Firefox's bookmarks and tab didn't come over"
  }
  Remove-Item Env:ARGO_TEST_WELCOME
  # Arc's spaces from the bar (tests/fixtures/arc), in the folder Windows gives an installed app.
  $arcRoot = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-import-arc"
  Remove-Item $arcRoot -Recurse -Force -ErrorAction SilentlyContinue
  $arcFolder = Join-Path $arcRoot "Packages\TheBrowserCompany.Arc_check\LocalCache\Local\Arc"
  New-Item -ItemType Directory -Force $arcFolder | Out-Null
  Copy-Item (Join-Path (Split-Path -Parent $PSScriptRoot) "tests\fixtures\arc\StorableSidebar.json") $arcFolder
  Copy-Item (Join-Path (Split-Path -Parent $PSScriptRoot) "tests\fixtures\arc\StorableLinkRouting.json") $arcFolder
  $env:ARGO_TEST_LOCALAPPDATA = $arcRoot
  $checks += Test-Argo "imported-arc" "https://example.com/" "{F6}||import book{ENTER}||chord:10+09||chord:20" $null $null "loaded 200 https://example.com/" "check: imported 6 bookmarks and 5 open tabs from Arc into 2 spaces" '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_TEST_LOCALAPPDATA
  # Argo again on windows' data: both windows open again, the new one in front with the page given.
  $checks += Test-Argo "windows-kept" "https://example.org/" $null "windows" $null "loaded * https://example.org/" "check: restoring 2 windows"
  # A muted video playing a canvas's stream (no codec needed), for Picture in Picture and Pause All Media.
  $video = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-video.html"
  [System.IO.File]::WriteAllText($video, '<!doctype html><title>Video</title><canvas id="c" width="320" height="240"></canvas><video id="v" autoplay muted playsinline width="320" height="240"></video><script>const c=document.getElementById("c"),x=c.getContext("2d");let n=0;const draw=()=>{x.fillStyle="hsl("+(n++*7%360)+",60%,50%)";x.fillRect(0,0,320,240)};draw();setInterval(draw,50);const v=document.getElementById("v");v.onplaying=()=>{document.title="Video playing"};v.onpause=()=>{document.title="Video paused"};v.srcObject=c.captureStream(20);v.play().catch(e=>{document.title="Video "+e.name})</script>')
  $checks += Test-Argo "pip" ([System.Uri]$video).AbsoluteUri "{F6}||picture in picture{ENTER}" $null $null "loaded * file:*" "check: picture in picture: entered" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "paused" ([System.Uri]$video).AbsoluteUri "{F6}||pause all media{ENTER}" $null $null "loaded * file:*" "check: pause all media: Paused 1 Tab" '{"searchSuggestions": false}' $null 20
  # Save Page As (Ctrl+Shift+S) without the dialog: the page goes to the check's own folder as MHTML.
  $saveFolder = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-saved"
  Remove-Item $saveFolder -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force $saveFolder | Out-Null
  $env:ARGO_TEST_SAVE_FOLDER = $saveFolder
  $checks += Test-Argo "saved" "https://example.com/" "chord:11+10+53" $null $null "loaded 200 https://example.com/" "check: saved page mhtml " '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_TEST_SAVE_FOLDER
  $savedFile = Join-Path $saveFolder "Example Domain.mhtml"
  if (-not ((Test-Path $savedFile) -and (Select-String -Path $savedFile -Pattern "Example Domain" -SimpleMatch -Quiet))) {
    $checks += "saved: no Example Domain.mhtml with the page in it"
  }
  # New Incognito Window from the bar, example.org typed in it: it loads, and nothing of it is kept.
  $checks += Test-Argo "incognito" "https://example.com/" "{F6}||new incognito window{ENTER}||example.org{ENTER}" $null $null "loaded 200 https://example.com/" "check: incognito page 200 https://example.org/, kept nowhere" '{"searchSuggestions": false}' $null 20
  $incognitoData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-incognito"
  foreach ($kept in @("history.json", "sidebar.json", "windows.json", "archive.json")) {
    $keptFile = Join-Path $incognitoData $kept
    if ((Test-Path $keptFile) -and (Select-String -Path $keptFile -Pattern "example.org" -SimpleMatch -Quiet)) {
      $checks += "incognito: $kept keeps example.org"
    }
  }
  if (Select-String -Path (Join-Path $incognitoData "argo.log") -Pattern "check: kept 2 windows" -SimpleMatch -Quiet) {
    $checks += "incognito: windows.json kept the incognito window"
  }
  # Its sidebar is dark, as the Mac's incognito window: light text over near-black.
  if (-not (Select-String -Path (Join-Path $incognitoData "argo.log") -Pattern "check: incognito window opened, look #1B1922, text #F2F2F3" -SimpleMatch -Quiet)) {
    $checks += "incognito: the window's sidebar isn't dark"
  }
  # And it looks dark: the screenshot's sidebar, under the incognito window's tabs, left of the screen's middle.
  $shot = [System.Drawing.Bitmap]::FromFile((Join-Path $out "incognito.png"))
  $pixel = $shot.GetPixel(60, [int]($shot.Height * 0.6))
  $shot.Dispose()
  Write-Host "incognito: sidebar pixel $($pixel.R),$($pixel.G),$($pixel.B)"
  if ($pixel.R + $pixel.G + $pixel.B -gt 240) { $checks += "incognito: the sidebar shows light ($($pixel.R),$($pixel.G),$($pixel.B))" }
  # View Media over the check's own folder: a picture, a video and a text file, the video newest.
  $mediaFolder = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-media"
  Remove-Item $mediaFolder -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Path $mediaFolder | Out-Null
  $picture = New-Object System.Drawing.Bitmap 320, 200
  $paint = [System.Drawing.Graphics]::FromImage($picture)
  $paint.Clear([System.Drawing.Color]::FromArgb(31, 78, 121))
  $paint.Dispose()
  $picture.Save((Join-Path $mediaFolder "shot.png"), [System.Drawing.Imaging.ImageFormat]::Png)
  $picture.Dispose()
  (Get-Item (Join-Path $mediaFolder "shot.png")).LastWriteTime = (Get-Date).AddMinutes(-5)
  Set-Content -Path (Join-Path $mediaFolder "notes.txt") -Value "not media"
  [System.IO.File]::WriteAllBytes((Join-Path $mediaFolder "clip.mp4"), [byte[]](0, 0, 0, 24))
  $env:ARGO_TEST_MEDIA_FOLDER = $mediaFolder
  # The media preview: Tab to the picture's tile and Enter opens it over the page; Left shows the video, Right the
  # picture again; Tab, Tab (‹, then ⋯; › is off at the end), Enter, Enter: Copy Image from its menu.
  $checks += Test-Argo "library-preview" "https://example.com/" "{F6}||view media{ENTER}||||{TAB}{TAB}{TAB}{TAB}{ENTER}||{LEFT}||{RIGHT}||{TAB}{TAB}{ENTER}||{ENTER}" $null $null "loaded 200 https://example.com/" "check: library: copied shot.png" '{"searchSuggestions": false}' $null 40
  $previewLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-library-preview\argo.log"
  Select-String -Path $previewLog -Pattern "library: " -SimpleMatch | Select-Object -First 10 | ForEach-Object { Write-Host $_.Line }
  if (-not (Select-String -Path $previewLog -Pattern "check: library: preview shot.png, a bigger copy" -SimpleMatch -Quiet)) {
    $checks += "library-preview: picking the picture didn't open its preview with Windows' bigger copy"
  } elseif (-not (Select-String -Path $previewLog -Pattern "check: library: preview clip.mp4" -SimpleMatch -Quiet)) {
    $checks += "library-preview: Left didn't step to the video"
  } elseif (-not (Select-String -Path $previewLog -Pattern "check: library: copied shot.png as a file and a picture" -SimpleMatch -Quiet)) {
    $checks += "library-preview: Copy Image didn't put the picture on the clipboard as a file and a picture"
  }
  $checks += Test-Argo "library" "https://example.com/" "{F6}||view media{ENTER}||||{TAB}{TAB}{TAB}{ENTER}" $null $null "loaded 200 https://example.com/" "check: library: hid clip.mp4" '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_TEST_MEDIA_FOLDER
  $libraryData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-library"
  $libraryLog = Join-Path $libraryData "argo.log"
  Select-String -Path $libraryLog -Pattern "library" | Select-Object -First 10 | ForEach-Object { Write-Host $_.Line }
  if (-not (Select-String -Path $libraryLog -Pattern "check: library opened at media, " -SimpleMatch -Quiet)) {
    $checks += "library: View Media didn't open the library at Media"
  } elseif (-not (Select-String -Path $libraryLog -Pattern " 2 media, 1 small copies" -SimpleMatch -Quiet)) {
    $checks += "library: Media didn't list the picture and the video, with the picture's small copy"
  }
  $librarySettings = Join-Path $libraryData "settings.json"
  if (-not ((Test-Path $librarySettings) -and ((Get-Content -Raw $librarySettings) -match "mediaHidden[^\]]*clip\.mp4"))) {
    $checks += "library: Hide from Library didn't keep clip.mp4 in settings.json"
  }
  # Secure DNS and spell check on the settings page, which live in the engine: Down on Secure DNS (Automatic) picks
  # Off, Space on Check spelling while typing turns it off.
  # Secure DNS is the thirty-second control: a row added above it counts here, and above Ask About This Page for "max".
  $toSecureDNS = "{TAB}" * 32
  $checks += Test-Argo "sidebar-right" "https://example.com/" "{F6}||settings{ENTER}||$("{TAB}" * 23)||{ }" $null $null "loaded 200 https://example.com/" "check: sidebar on the right, after the page" '{"searchSuggestions": false}' $null 25
  # Block lists' Advanced…: the page's first control, Argo's own list, has the keys, and Space turns it off.
  $checks += Test-Argo "block-lists" "https://example.com/" "{F6}||settings{ENTER}||$("{TAB}" * 5)||{ }||until:check: block lists open||||{ }" $null $null "loaded 200 https://example.com/" "check: block lists: off saved" '{"searchSuggestions": false}' $null 30
  $checks += Test-Argo "secure-dns" "https://example.com/" "{F6}||settings{ENTER}||$toSecureDNS||{DOWN}" $null $null "loaded 200 https://example.com/" "check: secure dns set: off" '{"searchSuggestions": false}' $null 25
  $checks += Test-Argo "spell-check" "https://example.com/" "{F6}||settings{ENTER}||$toSecureDNS{TAB}||{ }" $null $null "loaded 200 https://example.com/" "check: spell check set: off" '{"searchSuggestions": false}' $null 25
  # Page Lens from the bar: its first picture drawn in the middle of the page, Right moves it, Escape closes it.
  $checks += Test-Argo "page-lens" "https://example.com/" "{F6}||page lens{ENTER}||{RIGHT}||{ESC}" $null $null "loaded 200 https://example.com/" "check: page lens: closed" '{"searchSuggestions": false}' $null 20
  $lensLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-page-lens\argo.log"
  foreach ($line in @("check: page lens: ready center", "check: page lens: moved to")) {
    if (-not (Select-String -Path $lensLog -Pattern $line -SimpleMatch -Quiet)) { $checks += "page-lens: no '$line'" }
  }
  # Toggle Developer Mode for this Site from the bar: example.com's tabs show its host, settings.json keeps it, and
  # Ctrl+Shift+D turns it off again.
  $checks += Test-Argo "developer" "https://example.com/" "{F6}||developer mode{ENTER}||chord:11+10+44" $null $null "loaded 200 https://example.com/" "check: developer mode off" '{"searchSuggestions": false}' $null 15
  $developerLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-developer\argo.log"
  if (-not (Select-String -Path $developerLog -Pattern "check: developer mode on: example.com" -SimpleMatch -Quiet)) {
    $checks += "developer: the bar didn't put example.com in Developer Mode"
  }
  # Boosts: example.com's boost in boosts.json (the Mac's file) gives the page its stylesheet and its script, which
  # renames the page; New Boost from the bar opens it beside the window, and Tab to Invert lightness and Space turns it
  # on, which boosts.json keeps.
  $boostData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-boost"
  Remove-Item $boostData -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force $boostData | Out-Null
  [System.IO.File]::WriteAllText((Join-Path $boostData "boosts.json"), '[{"id": "6B1D8F4E-2C8A-4E57-9E1B-5A7C3D2F9B10", "host": "example.com", "name": "Calm", "enabled": true, "hue": 0.6, "strength": 0.3, "invert": false, "contrast": 50, "brightness": 50, "saturation": 50, "textScale": 1, "textCase": "none", "zapped": [], "css": "h1 { letter-spacing: 2px; }", "js": "document.title = \"Boosted \" + document.title"}]')
  $checks += Test-Argo "boost" "https://example.com/" "{F6}||new boost{ENTER}||||{TAB}{TAB}{TAB}{TAB}{TAB}{TAB}{TAB}{TAB}|| " "boost" $null "loaded 200 https://example.com/" "check: boost: invert=1 saved" '{"searchSuggestions": false}' $null 25
  $boostLog = Join-Path $boostData "argo.log"
  Select-String -Path $boostLog -Pattern "boost" -SimpleMatch | Select-Object -First 8 | ForEach-Object { Write-Host $_.Line }
  if (-not (Select-String -Path $boostLog -Pattern "check: boost on example.com: [1-9][0-9]* bytes of style, [1-9][0-9]* of script" -Quiet)) {
    $checks += "boost: example.com didn't get its boost's stylesheet and script"
  } elseif (-not (Select-String -Path $boostLog -Pattern "check: boost editor opened for example.com" -SimpleMatch -Quiet)) {
    $checks += "boost: New Boost didn't open the site's boost"
  } elseif (-not ((Get-Content -Raw (Join-Path $boostData "boosts.json")) -match '"invert"\s*:\s*true')) {
    $checks += "boost: boosts.json didn't keep Invert lightness"
  }
  # Open Task Manager from the bar: the engine's processes, the browser first, example.com's page among them.
  $checks += Test-Argo "tasks" "https://example.com/" "{F6}||task manager{ENTER}" $null $null "loaded 200 https://example.com/" "check: task manager measures: " '{"searchSuggestions": false}' $null 20
  $tasksLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-tasks\argo.log"
  $tasksLine = Select-String -Path $tasksLog -Pattern "check: task manager: " -SimpleMatch | Select-Object -First 1
  if ($tasksLine) { Write-Host $tasksLine.Line }
  if (-not $tasksLine -or $tasksLine.Line -notmatch ": Browser Browser" -or $tasksLine.Line -notmatch "Example Domain") {
    $checks += "tasks: the task manager didn't list the browser first and example.com's page"
  }
  # New Stronghold Window from the bar, example.org typed in it: it loads shielded in Midnight, and nothing is kept.
  $checks += Test-Argo "stronghold" "https://example.com/" "{F6}||new stronghold window{ENTER}||example.org{ENTER}" $null $null "loaded 200 https://example.com/" "check: incognito page 200 https://example.org/, kept nowhere" '{"searchSuggestions": false}' $null 20
  $strongholdData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-stronghold"
  foreach ($kept in @("history.json", "sidebar.json", "windows.json", "archive.json", "site-visits.json")) {
    $keptFile = Join-Path $strongholdData $kept
    if ((Test-Path $keptFile) -and (Select-String -Path $keptFile -Pattern "example.org" -SimpleMatch -Quiet)) {
      $checks += "stronghold: $kept keeps example.org"
    }
  }
  $strongholdLog = Join-Path $strongholdData "argo.log"
  if (-not (Select-String -Path $strongholdLog -Pattern "check: stronghold window opened, look #1C2541" -SimpleMatch -Quiet)) {
    $checks += "stronghold: no Stronghold window in Midnight"
  }
  if (-not (Select-String -Path $strongholdLog -Pattern "check: shield stronghold https://example.org: jit block" -SimpleMatch -Quiet)) {
    $checks += "stronghold: example.org wasn't shielded"
  }
  Select-String -Path $strongholdLog -Pattern "stronghold|shield" | Select-Object -First 10 | ForEach-Object { Write-Host $_.Line }
  # New Blank Window from the bar: its own sidebar ("This Window", in its tint), example.org typed in it, then the
  # bar's "Switch to Personal" (the row under the search for the text) moves its tab to that space and closes it.
  $checks += Test-Argo "blank-window" "https://example.com/" "{F6}||new blank window{ENTER}||example.org{ENTER}||||shot:blank-window-open||{F6}||switch to personal||{DOWN}{ENTER}" $null $null "loaded 200 https://example.com/" "check: blank window moved 1 tabs to Personal" '{"searchSuggestions": false}' $null 25
  $checks += Test-Log "blank-window" "check: sidebar (in its colors|colors wrong)" "in its colors"
  $blankData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-blank-window"
  if (-not (Select-String -Path (Join-Path $blankData "argo.log") -Pattern "check: blank window opened, This Window, look #" -SimpleMatch -Quiet)) {
    $checks += "blank-window: it didn't open as This Window in its own tint"
  }
  if (-not ((Test-Path (Join-Path $blankData "sidebar.json")) -and (Select-String -Path (Join-Path $blankData "sidebar.json") -Pattern "example.org" -SimpleMatch -Quiet))) {
    $checks += "blank-window: example.org didn't move to Personal"
  }
  # Stop Loading (Ctrl+.): a page on this PC goes on to an address on this PC that takes the
  # connection and never answers, so it's still loading when Ctrl+. is pressed.
  $hang = New-Object System.Net.Sockets.TcpListener ([System.Net.IPAddress]::Loopback), 0
  $hang.Start()
  $stalled = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-stalled.html"
  [System.IO.File]::WriteAllText($stalled, '<!doctype html><title>Stalled</title><script>onload=()=>setTimeout(()=>{location="http://127.0.0.1:' + $hang.LocalEndpoint.Port + '/never"},500)</script>')
  $checks += Test-Argo "stopped" ([System.Uri]$stalled).AbsoluteUri "{F6}||chord:11+BE" $null $null "loaded * file:*" "check: stop loading: stopped " '{"searchSuggestions": false}' $null 20
  $hang.Stop()
  # Next Recent Tab (Ctrl+Tab): example.com, then example.org in a new tab; Ctrl+Tab goes back to example.com.
  $checks += Test-Argo "recent" "https://example.com/" "chord:11+54||example.org{ENTER}||{F6}||chord:11+09" $null $null "loaded 200 https://example.com/" "check: next recent tab, https://example.com/" '{"searchSuggestions": false}' $null 25
  # The tab switcher (the Mac's Ctrl+Tab held): three tabs, Ctrl held while Tab is pressed twice shows the panel's
  # three cards and moves to the third, the tab shown longest ago, which letting go of Ctrl shows.
  $checks += Test-Argo "switcher" "https://example.com/" "chord:11+54||example.org{ENTER}||chord:11+54||example.net{ENTER}||{F6}||hold:11+09+09" $null $null "loaded 200 https://example.com/" "check: next recent tab, https://example.com/" '{"searchSuggestions": false}' $null 35
  $switcherLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-switcher\argo.log"
  if (-not (Select-String -Path $switcherLog -Pattern "check: tab switcher shown: 3 cards, on 2" -SimpleMatch -Quiet)) {
    $checks += "switcher: the panel didn't show three cards"
  }
  if (-not (Select-String -Path $switcherLog -Pattern "check: tab switcher picked 3/3" -SimpleMatch -Quiet)) {
    $checks += "switcher: letting go of Ctrl didn't pick the third card"
  }
  # Left moves back to the tab on screen, and letting go keeps it (Ctrl+Escape is Windows' Start, so not that here).
  $checks += Test-Argo "switcher-arrow" "https://example.com/" "chord:11+54||example.org{ENTER}||{F6}||hold:11+09+25" $null $null "loaded 200 https://example.com/" "check: tab switcher picked 1/2" '{"searchSuggestions": false}' $null 30
  # Close Tab (Ctrl+W, as the sidebar's x does): example.org's tab goes, and example.com is shown again.
  $checks += Test-Argo "tab-closed" "https://example.com/" "chord:11+54||example.org{ENTER}||{F6}||chord:11+57" $null $null "loaded 200 https://example.com/" "check: closed tab, 1 left, showing https://example.com/" '{"searchSuggestions": false}' $null 25
  # Close Tab on the only tab leaves a new tab, and closing that one leaves it: Argo stays open.
  $checks += Test-Argo "last-tab" "https://example.com/" "{F6}||chord:11+57||chord:11+57" $null $null "loaded 200 https://example.com/" "check: the only new tab stays" '{"searchSuggestions": false}' $null 25
  $checks += Test-StaysOpen "last-tab"
  if (-not (Select-String -Path (Join-Path $out "last-tab.log") -Pattern "check: the last page closed: a new tab, 1 listed" -SimpleMatch -Quiet)) {
    $checks += "last-tab: no new tab took its place"
  }
  # Lookout: a page from a small server on this PC whose link fills it; the pointer rests on it and
  # nothing is pressed. The server must be asked for the linked page ahead (Sec-Purpose: prefetch),
  # and Argo must log the speculation.
  $lookoutLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-lookout-requests.txt"
  $lookoutPort = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-lookout-port.txt"
  Remove-Item $lookoutLog, $lookoutPort -Force -ErrorAction SilentlyContinue
  $server = Start-Job -ArgumentList $lookoutLog, $lookoutPort -ScriptBlock {
    param($log, $portFile)
    $listener = New-Object System.Net.Sockets.TcpListener ([System.Net.IPAddress]::Loopback), 0
    $listener.Start()
    [System.IO.File]::WriteAllText($portFile, "$($listener.LocalEndpoint.Port)")
    # Check for Updates' feeds and a stand-in installer (only its SHA-256 matters; the check never runs it).
    $port = $listener.LocalEndpoint.Port
    $setupBytes = [System.Text.Encoding]::ASCII.GetBytes("a stand-in for ArgoSetup.exe")
    $setupSha = (-join ([System.Security.Cryptography.SHA256]::Create().ComputeHash($setupBytes) | ForEach-Object { $_.ToString("x2") }))
    $setupAddress = "http://127.0.0.1:$port/ArgoSetup-test.exe"
    $feeds = @{
      # A site and the account service it signs in with, in one: someone is signed in there.
      "/sign-in-prompt" = "<!doctype html><title>Sign in</title><script>if (!('IdentityCredential' in window)) document.title = 'Own sign-in card'; else { navigator.login.setStatus('logged-in'); setTimeout(() => navigator.credentials.get({identity: {providers: [{configURL: 'http://localhost:$port/fedcm.json', clientId: 'argo', nonce: '1'}]}}).catch(e => document.title = 'Refused: ' + e), 500); }</script><p>Sign in</p>"
      "/.well-known/web-identity" = "{`"provider_urls`": [`"http://localhost:$port/fedcm.json`"]}"
      "/fedcm.json" = '{"accounts_endpoint": "/fedcm-accounts", "id_assertion_endpoint": "/fedcm-token", "login_url": "/marsh"}'
      "/fedcm-accounts" = '{"accounts": [{"id": "1", "name": "Ada Oar", "given_name": "Ada", "email": "ada@example.com"}]}'
      "/mail-feed" = '<?xml version="1.0"?><feed><fullcount>3</fullcount>' + ((1..3 | ForEach-Object { '<entry><title>Oars {0}</title><link rel="alternate" href="https://mail.google.com/mail/u/0?message_id={0}"/><author><name>Ada</name></author></entry>' -f $_ }) -join "") + "</feed>"
      "/outlook" = '<!doctype html><title>Outlook</title><script>setTimeout(()=>fetch("/owa/0/service.svc?action=Start",{headers:{"x-owa-canary":"c"}}),500)</script>'
      "/owa/0/service.svc?action=FindItem&app=Mail" = '{"Body":{"ResponseMessages":{"Items":[{"RootFolder":{"Items":[{"ItemId":{"Id":"one"},"Subject":"Oars","From":{"Mailbox":{"Name":"Ada"}}},{"ItemId":{"Id":"two"},"Subject":"Sails","From":{"Mailbox":{"Name":"Bo"}}},{"ItemId":{"Id":"three"},"Subject":"Ropes","From":{"Mailbox":{"Name":"Cy"}}}]}}]}}}'
      "/owa/0/service.svc?action=GetCalendarView&app=Mail" = '{"Body":{"Items":[]}}'
      "/update-newer.json" = "{`"version`": `"99.0.0`", `"setup`": `"$setupAddress`", `"sha256`": `"$setupSha`"}"
      "/update-bad.json" = "{`"version`": `"99.0.0`", `"setup`": `"$setupAddress`", `"sha256`": `"$('0' * 64)`"}"
      "/update-current.json" = "{`"version`": `"0.0.1`", `"setup`": `"$setupAddress`", `"sha256`": `"$setupSha`"}"
    }
    $until = (Get-Date).AddMinutes(60)
    $open = New-Object System.Collections.Generic.List[System.Net.Sockets.TcpClient]
    while ((Get-Date) -lt $until) {
      # The engine opens spare connections that say nothing: answer whichever has asked, so none holds up the rest.
      while ($listener.Pending()) { $open.Add($listener.AcceptTcpClient()) }
      $client = $open | Where-Object { $_.Available -gt 0 } | Select-Object -First 1
      if (-not $client) { Start-Sleep -Milliseconds 50; continue }
      [void]$open.Remove($client)
      $client.ReceiveTimeout = 5000
      try {
        $stream = $client.GetStream()
        $reader = New-Object System.IO.StreamReader $stream
        $request = $reader.ReadLine()
        $purpose = ""; $authorization = ""; $cookie = ""; $sent = 0; $status = "200 OK"
        while ($true) { $line = $reader.ReadLine(); if (-not $line) { break }; if ($line -like "Sec-Purpose:*") { $purpose = $line }; if ($line -like "Authorization:*") { $authorization = $line }; if ($line -like "Cookie:*") { $cookie = $line }; if ($line -match "^Content-Length: *(\d+)") { $sent = [int]$Matches[1] } }
        # What was sent is read, or closing the connection would lose the answer.
        if ($sent) { [void]$reader.ReadBlock((New-Object char[] $sent), 0, $sent) }
        Add-Content -Path $log -Value "$request | $purpose"
        $merge = { param($n) "{`"iid`": $n, `"title`": `"Change $n`", `"web_url`": `"http://127.0.0.1:$port/team/app/-/merge_requests/$n`", `"state`": `"opened`", `"author`": {`"username`": `"ana`"}, `"created_at`": `"2026-12-0${n}T10:00:00Z`"}" }
        $body = if ($request -like "GET /gitlab *") { $status = "200 OK`r`nSet-Cookie: gitlab=in; Path=/; SameSite=Strict"; '<!doctype html><title>Signed in</title><p>Signed in</p>' } elseif ($request -like "GET /api/v4/*" -and $cookie -notlike "*gitlab=in*") { $status = "401 Unauthorized"; '{}' } elseif ($request -like "GET /api/v4/user *") { '{"id": 7}' } elseif ($request -like "GET /api/v4/merge_requests*reviewer_id=7*") { "[$(& $merge 2)]" } elseif ($request -like "GET /api/v4/merge_requests*") { "[$(& $merge 1)]" } elseif ($request -like "GET /embed *") { '<!doctype html><title>Embed</title><p>A page with a video</p><iframe src="https://www.youtube.com/embed/aqz-KE-bpKQ" width="560" height="315"></iframe>' } elseif ($request -like "GET /camera *") { '<!doctype html><title>Camera</title><button style="position:fixed;inset:0;display:block;font-size:40px;width:100%;height:100%" onclick="navigator.mediaDevices.getUserMedia({audio:true,video:true}).then(s=>{document.title=`Camera on ${s.getTracks().length}`},e=>{document.title=`Camera ${e.name}`})">Call</button>' } elseif ($request -like "GET /location *") { '<!doctype html><title>Location</title><button style="position:fixed;inset:0;display:block;font-size:40px;width:100%;height:100%" onclick="navigator.geolocation.getCurrentPosition(()=>{document.title=`Location given`},e=>{document.title=`Location refused ${e.code}`})">Find</button>' } elseif ($request -like "GET /screen *") { '<!doctype html><title>Screen</title><button style="position:fixed;inset:0;display:block;font-size:40px;width:100%;height:100%" onclick="document.documentElement.requestFullscreen()">Fill</button><script>document.onfullscreenchange=()=>{document.title=document.fullscreenElement?`Screen full`:`Screen left`}</script>' } elseif ($request -like "GET /hang *") { '<!doctype html><title>Hang</title><button style="position:fixed;inset:0;display:block;font-size:40px;width:100%;height:100%" onclick="for(;;){}">Hang</button>' } elseif ($request -like "GET /song *") { '<!doctype html><title>Song</title><button id="b" style="position:fixed;inset:0;display:block;font-size:40px;width:100%;height:100%">Play</button><script>const r=8000,d=new DataView(new ArrayBuffer(44+r)),t=(o,s)=>[...s].forEach((c,i)=>d.setUint8(o+i,c.charCodeAt(0)));t(0,"RIFF");d.setUint32(4,36+r,true);t(8,"WAVEfmt ");d.setUint32(16,16,true);d.setUint16(20,1,true);d.setUint16(22,1,true);d.setUint32(24,r,true);d.setUint32(28,r,true);d.setUint16(32,1,true);d.setUint16(34,8,true);t(36,"data");d.setUint32(40,r,true);for(let i=0;i<r;i++)d.setUint8(44+i,128+90*Math.sin(i*2*Math.PI*440/r));const a=new Audio(URL.createObjectURL(new Blob([d.buffer],{type:"audio/wav"})));a.loop=true;b.onclick=()=>a.play().then(()=>{document.title="Song playing"},e=>{document.title="Song "+e.name})</script>' } elseif ($request -like "GET /film *") { '<!doctype html><title>Film</title><video id="v" playsinline style="position:fixed;inset:0;width:100%;height:100%"></video><script>const c=document.createElement("canvas"),x=c.getContext("2d"),v=document.getElementById("v");c.width=320;c.height=240;let n=0;setInterval(()=>{x.fillStyle="hsl("+(n++*7%360)+",60%,50%)";x.fillRect(0,0,320,240)},50);v.srcObject=c.captureStream(20);v.onclick=()=>{v.play().then(()=>{document.title="Film playing"},e=>{document.title="Film "+e.name})}</script>' } elseif ($request -like "GET /to-ad *") { '<!doctype html><title>To the ad</title><script>setTimeout(()=>{location="/video-ad"},1500)</script>' } elseif ($request -like "GET /video-ad *") { '<!doctype html><title>Video ad</title><style>body{margin:0}#p{position:fixed;inset:0;background:#123}#p video{width:100%;height:100%}#c{display:none;position:absolute;inset:0}.ad-showing.card #c{display:block}#c a{position:absolute;left:45%;top:60%}#c button{position:absolute;right:20px;bottom:90px;width:128px;height:54px}</style><div id="p" class="html5-video-player ad-showing"><video id="v" muted autoplay playsinline></video><div id="c" class="ytp-ad-module"><a href="/donate">Donate now</a><button class="ytp-skip-ad-button">Skip</button></div></div><script>const r=8000,n=r*20,d=new DataView(new ArrayBuffer(44+n)),t=(o,s)=>[...s].forEach((c,i)=>d.setUint8(o+i,c.charCodeAt(0)));t(0,"RIFF");d.setUint32(4,36+n,true);t(8,"WAVEfmt ");d.setUint32(16,16,true);d.setUint16(20,1,true);d.setUint16(22,1,true);d.setUint32(24,r,true);d.setUint32(28,r,true);d.setUint16(32,1,true);d.setUint16(34,8,true);t(36,"data");d.setUint32(40,n,true);for(let i=0;i<n;i++)d.setUint8(44+i,128);v.src=URL.createObjectURL(new Blob([d.buffer],{type:"audio/wav"}));v.onended=()=>setTimeout(()=>p.classList.add("card"),700);document.querySelector("button").onclick=e=>{if(e.isTrusted)location="/ad-skipped"}</script>' } elseif ($request -like "GET /ad *") { '<!doctype html><title>Ad</title><div class="ad" style="position:fixed;left:0;top:0;width:400px;height:70%;background:#eee">Ad</div>' } elseif ($request -like "GET /app-link *") { '<!doctype html><title>App link</title><a href="argo-check:hello" style="position:fixed;inset:0;display:block;font-size:40px;width:100%;height:100%">Open the app</a>' } elseif ($request -like "GET /members *") { if ($authorization -eq "Authorization: Basic YXJnbzpib2F0") { '<!doctype html><title>Members in</title><p>Signed in</p>' } else { $status = "401 Unauthorized`r`nWWW-Authenticate: Basic realm=`"Members`""; '<!doctype html><title>Members out</title><p>Not signed in</p>' } } elseif ($request -like "GET /typed *") { '<!doctype html><title>Typed</title><textarea id="d"></textarea><script>document.getElementById("d").value="A line not sent yet"</script>' } elseif ($request -like "GET /icon *") { '<!doctype html><title>Icon</title><link rel="icon" href="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACAAAAAgCAIAAAD8GO2jAAAAKklEQVR42mOQ96ukKWIYtWDUglELRi0YtWDUglELRi0YtWDUglELhooFAGrnmC7RuLL6AAAAAElFTkSuQmCC"><p>A page with an icon</p>' } elseif ($request -like "GET /marsh *") { '<!doctype html><title>Silver Marsh</title><main><h1>Silver Marsh</h1><p>Silver Marsh is recovering after a decade of drainage.</p><p>The team restored the flow of water and planted native rushes along the old channels.</p><p>Bird counts doubled across Silver Marsh during the first spring.</p></main>' } elseif ($request -like "GET /preview *") { '<!doctype html><title>Preview</title><a href="https://example.com/" style="position:fixed;inset:0;display:block;font-size:40px">Example</a>' } elseif ($request -like "GET /results*") { "<!doctype html><title>Results</title><div id=`"main`"><a href=`"http://127.0.0.1:$port/result-1`"><h3>One</h3></a><a href=`"http://127.0.0.1:$port/result-2`"><h3>Two</h3></a><a href=`"http://127.0.0.1:$port/result-3`"><h3>Three</h3></a></div>" } elseif ($request -like "GET /popup *") { '<!doctype html><title>Pop-up</title><p>A page that opens a pop-up</p><script>window.open("/popped")</script>' } elseif ($request -like "GET /calendar *") { '<!doctype html><title>Calendar</title><script>const at=(m)=>new Date(Date.now()+m*60000).toISOString().replace(/\.\d+Z$/,"Z");window.gapi={client:{request:()=>Promise.resolve({result:{items:[{summary:"Standup",start:{dateTime:at(-1)},end:{dateTime:at(30)},hangoutLink:"http://127.0.0.1:' + $port + '/meet"}]}})}};</script>' } elseif ($request -like "GET /draft-select *") { '<!doctype html><title>Draft</title><textarea id="d" cols="60" rows="4">In order to start, utilize the tool.</textarea><script>const d=document.getElementById("d");d.focus();d.setSelectionRange(0,d.value.length)</script>' } elseif ($request -like "GET /draft *") { '<!doctype html><title>Draft</title><textarea id="d" cols="60" rows="4">This is an test. We should of checked our draft.</textarea><script>const d=document.getElementById("d");d.focus();d.setSelectionRange(d.value.length,d.value.length)</script>' } elseif ($request -like "GET /agent *") { '<!doctype html><title>Agent</title><textarea aria-label="Notes" style="width:600px;height:90px;font-size:18px" oninput="document.getElementById(`said`).textContent=this.value"></textarea><p id="said"></p>' } elseif ($request -like "GET /speak *") { '<!doctype html><title>Speak</title><textarea autofocus aria-label="Notes" style="width:600px;height:90px;font-size:18px"></textarea>' } elseif ($request -like "GET /speak-secret *") { '<!doctype html><title>Secret</title><input type="password" autofocus aria-label="Password">' } elseif ($request -like "GET /signin *") { '<!doctype html><title>Sign in</title><form><input type="password" name="p"></form>' } elseif ($request -like "GET / *") { '<!doctype html><title>Lookout</title><a href="/next" style="position:fixed;inset:0;display:block;font-size:40px">Next page</a>' } else { '<!doctype html><title>Next</title><p>Next page</p>' }
        $path = ($request -split ' ')[1]
        if ($feeds.ContainsKey($path)) { $body = $feeds[$path] }
        if ($path -eq "/update-missing.json") { $status = "404 Not Found" }
        $type = if ($path -like "*fedcm*" -or $path -like "/.well-known/*") { "application/json" } else { "text/html; charset=utf-8" }
        $bytes = if ($path -eq "/ArgoSetup-test.exe") { $setupBytes } else { [System.Text.Encoding]::UTF8.GetBytes($body) }
        $head = [System.Text.Encoding]::ASCII.GetBytes("HTTP/1.1 $status`r`nContent-Type: $type`r`nContent-Length: $($bytes.Length)`r`nConnection: close`r`n`r`n")
        $stream.Write($head, 0, $head.Length)
        $stream.Write($bytes, 0, $bytes.Length)
        $stream.Flush()
      } catch {} finally { $client.Close() }
    }
    $listener.Stop()
  }
  $waited = 0
  while (-not (Test-Path $lookoutPort) -and $waited -lt 30) { Start-Sleep 1; $waited++ }
  $lookoutPage = "http://127.0.0.1:$((Get-Content $lookoutPort -Raw).Trim())/"
  # Lookout off in settings.json first: the same rest loads nothing ahead.
  $checks += Test-Argo "lookout-off" $lookoutPage "mouse:-200||mouse:-80" $null $null "loaded 200 $lookoutPage" $null '{"searchSuggestions": false, "lookout": false}' $null 15
  if ((Test-Path $lookoutLog) -and (Select-String -Path $lookoutLog -Pattern "Sec-Purpose: prefetch" -SimpleMatch -Quiet)) {
    $checks += "lookout-off: a page was loaded ahead with Lookout off"
  }
  Remove-Item $lookoutLog -Force -ErrorAction SilentlyContinue
  $checks += Test-Argo "lookout" $lookoutPage "mouse:-200||mouse:-80||mouse:-60" $null $null "loaded 200 $lookoutPage" "check: lookout: prerender_until_script $($lookoutPage)next" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "lookout-press" $lookoutPage "mouse:-200||mouse:-80||click:" $null $null "loaded 200 $lookoutPage" "check: lookout: press prerender $($lookoutPage)next" '{"searchSuggestions": false}' $null 15
  # The lookalike sign-in guard: paypal.com in history.json; paypal.lvh.me (this PC, by its public name) borrows its
  # name. Tab puts the cursor in the page's password field, the sheet comes, and Return takes its way to paypal.com.
  $guardPage = "http://paypal.lvh.me:$((Get-Content $lookoutPort -Raw).Trim())/signin"
  $paypal = '[{"url":"https://www.paypal.com/","title":"PayPal","lastVisit":"2026-12-01T09:00:00Z","visitCount":3,"typedCount":1}]'
  $checks += Test-Argo "sign-in-guard" $guardPage "chord:09||chord:0D" $null $paypal "loaded 200 $guardPage" "check: sign-in guard: went to the real site" '{"searchSuggestions": false, "httpsOnly": false}' $null 20
  # The password reuse check: a password typed on a familiar site (this PC's own address counts as one) is kept as
  # a hash; the same one typed on a site never visited brings the sheet naming where it's used.
  $port = (Get-Content $lookoutPort -Raw).Trim()
  $familiar = "http://127.0.0.1:$port/signin"
  $checks += Test-Argo "password-reuse" $familiar "chord:09||correct horse 42||chord:09||{F6}||http://reuse.lvh.me:$port/signin{ENTER}||chord:09||correct horse 42||chord:09||chord:0D" $null $null "loaded 200 $familiar" "check: sign-in guard: You use this password on 127.0.0.1 / OK" '{"searchSuggestions": false, "httpsOnly": false}' $null 40
  $reuseLog = Join-Path $out "password-reuse.log"
  if (Test-Path $reuseLog) {
    if (-not (Select-String -Path $reuseLog -SimpleMatch "check: sign-in guard: kept a check for 127.0.0.1" -Quiet)) {
      $checks += "password-reuse: the familiar site's password wasn't kept"
    }
    if (Select-String -Path $reuseLog -SimpleMatch "correct horse" -Quiet) { $checks += "password-reuse: the password reached the log" }
  }
  # Instant Links (Settings ▸ Max): Shift+Enter on "top 2 marsh birds" in the bar. The check's stand-in for the model
  # plans the phrase as typed (two results), and a results page from the server stands in for Google's.
  $env:ARGO_TIDY_FAKE_MODEL = "1"
  $env:ARGO_INSTANT_LINKS_SEARCH = "http://127.0.0.1:$port/results?q={searchTerms}"
  $checks += Test-Argo "instant-links" "http://127.0.0.1:$port/marsh" "{F6}||top 2 marsh birds||chord:10+0D" $null $null "loaded 200 http://127.0.0.1:$port/marsh" "check: instant links: opened 2 tabs as tab" '{"searchSuggestions": false, "httpsOnly": false, "instantLinks": true}' $null 25
  $checks += Test-StaysOpen "instant-links"
  Remove-Item Env:ARGO_INSTANT_LINKS_SEARCH
  Remove-Item Env:ARGO_TIDY_FAKE_MODEL
  # 5-Second Previews (Settings ▸ Max): the pointer rests on a link to example.com with Shift held (the check holds it
  # with ARGO_TEST_PREVIEW_SHIFT); the card opens, example.com is read without cookies, and the check's stand-in for
  # the model answers.
  $env:ARGO_TIDY_FAKE_MODEL = "1"
  $env:ARGO_TEST_PREVIEW_SHIFT = "1"
  $checks += Test-Argo "preview" "http://127.0.0.1:$port/preview" "mouse:-200||mouse:-80||mouse:-60" $null $null "loaded 200 http://127.0.0.1:$port/preview" "check: preview: answered (" '{"searchSuggestions": false, "httpsOnly": false, "fiveSecondPreviews": true}' $null 25
  Remove-Item Env:ARGO_TEST_PREVIEW_SHIFT
  Remove-Item Env:ARGO_TIDY_FAKE_MODEL
  # Set as Default Browser from a copy that isn't installed: Windows doesn't list it, so Argo says to install it.
  $checks += Test-Argo "default-browser" "https://example.com/" "{F6}||default browser{ENTER}" $null $null "loaded 200 https://example.com/" "check: default browser: install, not registered" '{"searchSuggestions": false}' $null 15
  # JavaScript Console (Ctrl+Alt+J) and Inspect Elements (Ctrl+Alt+C) from the page: DevTools open and their frontend
  # runs ArgoCore's script for the command.
  $checks += Test-Argo "devtools-console" "https://example.com/" "{F6}||{ESC}||chord:11+12+4A" $null $null "loaded 200 https://example.com/" "check: argo-devtools: ran console" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "devtools-inspect" "https://example.com/" "{F6}||{ESC}||chord:11+12+43" $null $null "loaded 200 https://example.com/" "check: argo-devtools: ran inspect" '{"searchSuggestions": false}' $null 20
  # Load the page first: the page's YouTube embed waits (its request cancelled), then, the page settled with it on
  # screen, its box lets it go and the release key comes off.
  $embedPage = "http://127.0.0.1:$port/embed"
  $checks += Test-Argo "page-first" $embedPage $null $null $null "loaded 200 $embedPage" "check: embed let go: YouTube" '{"searchSuggestions": false, "httpsOnly": false}' $null 15
  $embedLog = Join-Path $out "page-first.log"
  if ((Test-Path $embedLog) -and -not (Select-String -Path $embedLog -SimpleMatch "check: embed waits: YouTube" -Quiet)) {
    $checks += "page-first: the embed didn't wait"
  }
  # What a page asks its browser for (src/shell/page_asks). A press asks for the camera and microphone (the engine makes
  # them up); Tab goes from Block to Allow, and a second press isn't asked about again. A location is blocked by the
  # button with the keys. A press on a link to another app asks to open it (the check stops short of starting it).
  $local = '{"searchSuggestions": false, "httpsOnly": false, "lookout": false}'
  $env:ARGO_TEST_FAKE_CAMERA = "1"
  $cameraPage = "http://127.0.0.1:$port/camera"
  $checks += Test-Argo "camera" $cameraPage "mouse:-80||click:||chord:09||chord:20||mouse:-60||click:||shot:camera-mark" $null $null "loaded 200 $cameraPage" "check: title Camera on 2" $local $null 25
  Remove-Item Env:ARGO_TEST_FAKE_CAMERA
  $cameraLog = Join-Path $out "camera.log"
  if (Test-Path $cameraLog) {
    foreach ($said in "check: asks: http://127.0.0.1:$port wants to use your camera and microphone / Allow / Block", "was allowed before (3)", "check: recording mark on") {
      if (-not (Select-String -Path $cameraLog -SimpleMatch $said -Quiet)) { $checks += "camera: the log has no '$said'" }
    }
  }
  $locationPage = "http://127.0.0.1:$port/location"
  $checks += Test-Argo "location" $locationPage "mouse:-80||click:||chord:20" $null $null "loaded 200 $locationPage" "check: title Location refused 1" $local $null 20
  $screenPage = "http://127.0.0.1:$port/screen"
  $checks += Test-Argo "full-screen" $screenPage "mouse:-80||click:||chord:1B||chord:7A||chord:7A" $null $null "loaded 200 $screenPage" "check: title Screen left" $local $null 25
  $screenLog = Join-Path $out "full-screen.log"
  if (Test-Path $screenLog) {
    foreach ($said in "is full screen. Press Esc to leave, window full", "check: full screen: left, window not full", "check: full screen: window full", "check: full screen: window not full") {
      if (-not (Select-String -Path $screenLog -SimpleMatch $said -Quiet)) { $checks += "full-screen: the log has no '$said'" }
    }
  }
  $scheme = "HKCU:\Software\Classes\argo-check"
  New-Item -Path "$scheme\shell\open\command" -Force | Out-Null
  Set-ItemProperty -Path $scheme -Name "(default)" -Value "URL:Argo check"
  Set-ItemProperty -Path $scheme -Name "URL Protocol" -Value ""
  Set-ItemProperty -Path "$scheme\shell\open\command" -Name "(default)" -Value "`"$env:WINDIR\System32\notepad.exe`" `"%1`""
  $appPage = "http://127.0.0.1:$port/app-link"
  $checks += Test-Argo "app-link" $appPage "mouse:-80||click:||chord:09||chord:20" $null $null "loaded 200 $appPage" "check: app link: handed over argo-check:hello" $local $null 20
  Remove-Item -Path $scheme -Recurse -Force
  $checks += Test-Argo "app-link-none" $appPage "mouse:-80||click:" $null $null "loaded 200 $appPage" "check: app link: no app for argo-check" $local $null 15
  # A server's own sign-in (HTTP Basic): the address is typed, then the user name and the password in the question.
  $checks += Test-Argo "server-sign-in" "http://127.0.0.1:$port/marsh" "{F6}||127.0.0.1:$port/members{ENTER}||argo||chord:09||boat||{ENTER}" $null $null "loaded 200 http://127.0.0.1:$port/marsh" "check: title Members in" $local $null 25
  $membersLog = Join-Path $out "server-sign-in.log"
  if ((Test-Path $membersLog) -and (Select-String -Path $membersLog -SimpleMatch "boat" -Quiet)) { $checks += "server-sign-in: the password reached the log" }
  # A link clicked with Ctrl held opens in a tab behind the page; a right click on it lists what can be done with it,
  # and Down and Return take the first, Open Link in New Tab. A page's icon goes to its tab and is kept.
  $checks += Test-Argo "ctrl-click" $lookoutPage "mouse:-80||ctrlclick:" $null $null "loaded 200 $lookoutPage" "check: link opened behind: $($lookoutPage)next" $local $null 15
  # Settings > "Open background tabs below the current tab": a new tab last in Today, then a link of the page before it.
  $checks += Test-Argo "links-below" $lookoutPage "chord:11+54||chord:11+21||mouse:-200||mouse:-80||ctrlclick:" $null $null "loaded 200 $lookoutPage" "check: placed 1 below its page's tab" '{"searchSuggestions": false, "httpsOnly": false, "lookout": false, "backgroundTabsBelowCurrent": true}' $null 25
  # Back in a tab a link opened returns to the page's tab; with the sidebar hidden, words say a tab opened behind.
  $checks += Test-Argo "link-back" $lookoutPage "mouse:-200||mouse:-80||ctrlclick:||chord:11+22||chord:12+25" $null $null "loaded 200 $lookoutPage" "check: back to the tab it came from" $local $null 25
  $checks += Test-Argo "link-toast" $lookoutPage "chord:11+53||mouse:-200||mouse:-80||ctrlclick:" $null $null "loaded 200 $lookoutPage" "check: toast: new tab created" $local $null 20
  # Ctrl+Alt on a link opens it beside the page.
  $checks += Test-Argo "link-split" $lookoutPage "mouse:-200||mouse:-80||ctrlaltclick:" $null $null "loaded 200 $lookoutPage" "check: split view: 2 panes" $local $null 20
  $checks += Test-Argo "page-menu" $lookoutPage "mouse:-80||rclick:||chord:28||chord:0D" $null $null "loaded 200 $lookoutPage" "check: page menu: picked linkTab" $local $null 20
  $menuLog = Join-Path $out "page-menu.log"
  if ((Test-Path $menuLog) -and -not (Select-String -Path $menuLog -SimpleMatch "check: page menu: linkTab, linkSplit, linkLittle, linkIncognito, linkSave, linkCopy, inspect" -Quiet)) {
    $checks += "page-menu: the link's items aren't all there"
  }
  # A link clicked with Shift held opens over the page: Esc closes it, Ctrl+O makes it a tab. In a pinned tab a plain
  # click on another site's link does the same; the pointer moves first, since the engine names the link under it only
  # after a move (the check before leaves it at the same place).
  $checks += Test-Argo "peek" $lookoutPage "mouse:-80||shiftclick:||chord:1B" $null $null "loaded 200 $lookoutPage" "check: peek closed: $($lookoutPage)next" $local $null 20
  $checks += Test-Argo "peek-expand" $lookoutPage "mouse:-80||shiftclick:||chord:11+4F" $null $null "loaded 200 $lookoutPage" "check: peek is a tab now: $($lookoutPage)next" $local $null 20
  # Ctrl held on Open as Tab with Settings, Links' switch on: the page goes in the tab it was opened from.
  $checks += Test-Argo "peek-in-tab" $lookoutPage "mouse:-80||shiftclick:||until:check: peek expand is at||peekexpand:||ctrlclick:" $null $null "loaded 200 $lookoutPage" "check: peek went in its tab: $($lookoutPage)next" '{"searchSuggestions": false, "httpsOnly": false, "lookout": false, "peekExpandInSourceTab": true}' $null 25
  # Its toolbar hidden until the pointer is at the card's top.
  $checks += Test-Argo "peek-hidden-bar" $lookoutPage "mouse:-80||shiftclick:||until:check: peek expand is at||peekexpand:||move:0,-13" $null $null "loaded 200 $lookoutPage" "check: peek toolbar shown" '{"searchSuggestions": false, "httpsOnly": false, "lookout": false, "autoHidePeekToolbar": true}' $null 25
  $checks += Test-Argo "peek-pinned" "http://127.0.0.1:$port/preview" "{F6}||pin tab{ENTER}||mouse:-200||mouse:-80||click:" $null $null "loaded 200 http://127.0.0.1:$port/preview" "check: peek opens: https://example.com/" $local $null 25
  # A page that never answers again, and one whose process ends: Argo asks, and Reload (Tab, Space) loads it again.
  $hangPage = "http://127.0.0.1:$port/hang"
  $checks += Test-Argo "page-hung" $hangPage "mouse:-80||click:||||||||||||||||||||||||chord:09||chord:20" $null $null "loaded 200 $hangPage" "check: page trouble: loaded again" $local $null 45 60
  $hungLog = Join-Path $out "page-hung.log"
  if ((Test-Path $hungLog) -and -not (Select-String -Path $hungLog -SimpleMatch "t responding / Reload / Wait" -Quiet)) {
    $checks += "page-hung: Argo didn't ask"
  }
  $checks += Test-Argo "page-stopped" $lookoutPage "endpages:||||chord:09||chord:20" $null $null "loaded 200 $lookoutPage" "check: page trouble: loaded again" $local $null 25
  $stoppedLog = Join-Path $out "page-stopped.log"
  if ((Test-Path $stoppedLog) -and -not (Select-String -Path $stoppedLog -SimpleMatch "127.0.0.1 stopped working / Reload / Not Now" -Quiet)) {
    $checks += "page-stopped: Argo didn't ask"
  }
  # Back's menu, by a right click and by a press held on it, and Back clicked with Ctrl.
  $checks += Test-Argo "history-menu" $lookoutPage "mouse:-80||click:||back:||rclick:||chord:28||chord:0D" $null $null "loaded 200 $lookoutPage" "check: history menu goes to $lookoutPage" $local $null 25
  $checks += Test-Argo "history-hold" $lookoutPage "mouse:-80||click:||back:||press:||chord:28||chord:0D" $null $null "loaded 200 $lookoutPage" "check: history menu goes to $lookoutPage" $local $null 25
  $checks += Test-Argo "history-tab" $lookoutPage "mouse:-80||click:||back:||ctrlclick:" $null $null "loaded 200 $lookoutPage" "check: history page in a new tab: $lookoutPage" $local $null 25
  # Back and the menu button, pressed: once the pointer has gone nothing says they are still chosen.
  $checks += Test-Argo "back-let-go" $lookoutPage "mouse:-80||click:||back:||click:||mouse:200||shot:back-let-go" $null $null "loaded 200 $lookoutPage" "check: back button is painted" $local $null 25
  $checks += Test-Log "back-let-go" "check: back button (is|isn't) painted" "is painted"
  $checks += Test-Argo "menu-let-go" $lookoutPage "menubutton:||click:||{ESC}||mouse:200||shot:menu-let-go" $null $null "loaded 200 $lookoutPage*" "check: menu button is painted" $local $null 20
  $checks += Test-Log "menu-let-go" "check: menu button (is|isn't) painted" "is painted"
  # Before the checks with a second tab, whose page could finish loading first.
  # Its Appearance is between the pad and the presets.
  $checks += Test-Argo "theme" "https://example.com/" "{F6}||edit theme{ENTER}||||$("{TAB}" * 8)||{ }" $null $null "loaded 200 https://example.com/" "check: theme: preset=0x5 saved" '{"searchSuggestions": false}' $null 25
  $checks += Test-Argo "theme-dark" "https://example.com/" "{F6}||edit theme{ENTER}||||{TAB}{TAB}||{RIGHT}||{RIGHT}" $null $null "loaded 200 https://example.com/" "check: sidebar colours set again, dark" '{"searchSuggestions": false}' $null 25
  # A space on Automatic while Windows shows apps dark.
  $env:ARGO_TEST_DARK = "1"
  $checks += Test-Argo "windows-dark" "https://example.com/" $null $null $null "loaded 200 https://example.com/" "check: window created" '{"searchSuggestions": false}' $null 10
  Remove-Item Env:ARGO_TEST_DARK
  $darkLog = Join-Path $out "windows-dark.log"
  if ((Test-Path $darkLog) -and -not (Select-String -Path $darkLog -Pattern "check: space look '.*, dark" -Quiet)) {
    $checks += "windows-dark: the space stayed light"
  }
  # Settings sync: one Argo writes its sidebar to a folder, a second takes it and adds a tab, and the first, started
  # again, shows that tab beside its own, whose page stays.
  $syncFolder = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-sync"
  Remove-Item $syncFolder -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force $syncFolder | Out-Null
  $syncSidebar = Join-Path $syncFolder "Argo\sidebar.json"
  $env:ARGO_TEST_SYNC = $syncFolder
  $env:ARGO_TEST_SYNC_DEVICE = "One"
  $checks += Test-Argo "sync-one" "https://example.com/" $null $null $null "loaded 200 https://example.com/" "check: sync: wrote the bundle" $local $null 20
  if (-not (Test-Path $syncSidebar) -or (Get-Content -Raw $syncSidebar) -notlike "*example.com*") { $checks += "sync-one: the folder's sidebar lacks the tab" }
  $env:ARGO_TEST_SYNC_DEVICE = "Two"
  $env:ARGO_TEST_SYNC_USE = "remote"
  $checks += Test-Argo "sync-two" $lookoutPage $null $null $null "loaded 200 *" "check: sync: applying a sidebar from the folder" $local $null 15
  Remove-Item Env:ARGO_TEST_SYNC, Env:ARGO_TEST_SYNC_USE
  $twoSidebar = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-sync-two\sidebar.json"
  if (-not (Test-Path $twoSidebar) -or (Get-Content -Raw $twoSidebar) -notlike "*example.com*") { $checks += "sync-two: the sidebar isn't the first one's" }
  $checks += Test-Argo "sync-add" "$($lookoutPage)next" $null "sync-two" $null "loaded 200 *" "check: sync: wrote the bundle" $null $null 20
  $env:ARGO_TEST_SYNC_DEVICE = "One"
  $checks += Test-Argo "sync-back" $null $null "sync-one" $null "loaded 200 https://example.com/" "listed, 0 gone" $null $null 15
  Remove-Item Env:ARGO_TEST_SYNC_DEVICE
  $oneSidebar = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-sync-one\sidebar.json"
  if (-not (Test-Path $oneSidebar) -or (Get-Content -Raw $oneSidebar) -notmatch '127\.0\.0\.1:\d+\\?/next') { $checks += "sync-back: the second one's tab didn't arrive" }
  $checks += Test-Argo "zap" "$($lookoutPage)ad" "{F6}||new boost{ENTER}||||$("{TAB}" * 13)||{ }||mouse:-200||mouse:-80||click:||zapthis:||click:" $null $null "loaded 200 $lookoutPage*" 'check: boost: zapped=["div.ad"] saved' $local $null 35
  # A video playing with sound pops out as its tab is left, and comes home when it's back.
  # Now playing: a page's sound goes on in a tab behind. Its card pauses and plays it, and a press on its name goes there.
  $checks += Test-Argo "now-playing" "$($lookoutPage)song" "mouse:-200||mouse:-80||click:||chord:11+54||$($lookoutPage)next{ENTER}||until:check: now playing card: playing||at:now playing button||shot:now-playing-card||click:||until:check: now playing card: paused||move:0,-120||shot:now-playing-paused||at:now playing button||click:||move:-90||click:" $null $null "loaded 200 $lookoutPage*" "check: now playing: 0 cards" $local $null 58
  $checks += Test-Log "now-playing" "check: now playing card" "card: playing Song playing"
  $playLog = Join-Path $out "now-playing.log"
  if ((Test-Path $playLog) -and -not (Select-String -Path $playLog -SimpleMatch "check: now playing card: paused Song playing" -Quiet)) {
    $checks += "now-playing: its card didn't pause it"
  }
  # A video ad that ends on a card, in a page that follows another on its site, so the script comes at its very start. Its
  # Skip button takes only a real press and then opens /ad-skipped; "Donate now" would open /donate.
  $env:ARGO_TEST_VIDEO_ADS = "1"
  $checks += Test-Argo "video-ad" "$($lookoutPage)to-ad" $null $null $null "loaded 200 $lookoutPage*" "check: video ad: skip pressed" $local $null 20
  Remove-Item Env:ARGO_TEST_VIDEO_ADS
  if (-not (Select-String -Path $lookoutLog -SimpleMatch "GET /ad-skipped " -Quiet)) { $checks += "video-ad: its Skip button didn't take the press" }
  if (Select-String -Path $lookoutLog -SimpleMatch "GET /donate " -Quiet) { $checks += "video-ad: the ad itself was pressed" }
  # Capture part of the page: dragged around, then the element under a click, then called off with Esc.
  $checks += Test-Argo "capture-area" "$($lookoutPage)ad" "mouse:-200||chord:11+10+32||until:check: capture area: picking||move:20||drag:160,90" $null $null "loaded 200 $lookoutPage*" "check: capture area 160x90, copied" $local $null 20
  $checks += Test-Argo "capture-area-off" "$($lookoutPage)ad" "mouse:-200||chord:11+10+32||until:check: capture area: picking||move:20||shot:capture-area||{ESC}" $null $null "loaded 200 $lookoutPage*" "check: capture area: called off" $local $null 20
  $env:ARGO_TEST_TABS = "$($lookoutPage)next"
  $checks += Test-Argo "auto-pip" "$($lookoutPage)film" "mouse:-200||mouse:-80||click:||chord:11+21||||chord:11+22" $null $null "loaded 200 $lookoutPage*" "check: automatic picture in picture: home" $local $null 25
  Remove-Item Env:ARGO_TEST_TABS
  # A tab three seconds out of sight closes its page and Ctrl+Page Up, to it, loads it again; one holding text stays.
  # Either tab may be the first to finish loading.
  $env:ARGO_TEST_TAB_SLEEP = "3"
  $env:ARGO_TEST_TABS = "$($lookoutPage)next"
  $checks += Test-Argo "tab-sleep" $lookoutPage "||||||chord:11+21" $null $null "loaded 200 $lookoutPage*" "check: tab wakes: $($lookoutPage)next" $local $null 30
  # The sidebar with the mouse: the first of three Today tabs dragged below the last, then the first one's menu, whose
  # last row archives the two below it.
  $env:ARGO_TEST_TABS = "$($lookoutPage)next|$($lookoutPage)typed"
  Remove-Item Env:ARGO_TEST_TAB_SLEEP
  $checks += Test-Argo "row-drag" $lookoutPage "row:1||dragto:3,10" $null $null "loaded 200 $lookoutPage*" "check: dragged a tab to today, row 3" $local $null 20
  # A row under the pointer lights up as one shape, its x with it: once each button had a box of its own.
  $checks += Test-Argo "row-hover" $lookoutPage "row:2||shot:row-hover||move:60||shot:row-hover-end" $null $null "loaded 200 $lookoutPage*" "check: pointer on a row, lit whole" $local $null 20
  $hoverLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-row-hover\argo.log"
  if ((Test-Path $hoverLog) -and (Select-String -Path $hoverLog -SimpleMatch "check: pointer on a row, lit in parts" -Quiet)) {
    $checks += "row-hover: a row lights up in parts"
  }
  $checks += Test-Argo "row-menu" $lookoutPage "row:1||rclick:||chord:26||chord:0D" $null $null "loaded 200 $lookoutPage*" "check: archived 2 tabs" $local $null 20
  # Several tabs at once. The first and third picked with Shift take the one between: Copy Links leaves them picked, and
  # Ctrl+W archives all three.
  $checks += Test-Argo "picked-close" $lookoutPage "row:1||click:||row:3||shiftclick:||rclick:||chord:28||chord:0D||chord:11+57" $null $null "loaded 200 $lookoutPage*" "check: archived 3 tabs" $local $null 30
  $pickedLog = Join-Path $out "picked-close.log"
  if (-not (Select-String -Path $pickedLog -Pattern "check: copied 3 links" -SimpleMatch -Quiet)) { $checks += "picked-close: the links weren't copied" }
  # Two picked with Ctrl: a drag takes both below the third, and their menu makes a folder of them.
  $checks += Test-Argo "picked-folder" $lookoutPage "row:1||click:||row:2||ctrlclick:||dragto:3,10||rclick:||chord:26||chord:26||chord:0D" $null $null "loaded 200 $lookoutPage*" "check: new folder with 2 tabs" $local $null 35
  if (-not (Select-String -Path (Join-Path $out "picked-folder.log") -Pattern "check: dragged 2 picked tabs" -SimpleMatch -Quiet)) { $checks += "picked-folder: the drag didn't take both" }
  # Open in Split View, their menu's third row that isn't a line.
  $checks += Test-Argo "picked-split" $lookoutPage "row:1||click:||row:3||ctrlclick:||rclick:||chord:28||chord:28||chord:28||chord:0D" $null $null "loaded 200 $lookoutPage*" "check: split view: 2 picked tabs side by side" $local $null 30
  $env:ARGO_TEST_TAB_SLEEP = "3"
  $env:ARGO_TEST_TABS = "$($lookoutPage)typed"
  $checks += Test-Argo "tab-sleep-typed" $lookoutPage $null $null $null "loaded 200 $lookoutPage*" "check: tab sleep keeps $($lookoutPage)typed awake: typed" $local $null 15
  Remove-Item Env:ARGO_TEST_TABS
  Remove-Item Env:ARGO_TEST_TAB_SLEEP
  $checks += Test-Argo "site-icon" "http://127.0.0.1:$port/icon" $null $null $null "loaded 200 http://127.0.0.1:$port/icon" "check: site icon 127.0.0.1.png" $local $null 10
  # New Live Folder…, GitLab at this PC's server: Tab to its address, typed with the colons as keys. The folder fills
  # with the session cookie of the page before.
  $liveKeys = "{F6}||new live folder{ENTER}||||{TAB}{TAB}{TAB}||http||chord:10+BA||//127.0.0.1||chord:10+BA||$port{ENTER}"
  $checks += Test-Argo "live-folder" "http://127.0.0.1:$port/gitlab" $liveKeys $null $null "loaded 200 http://127.0.0.1:$port/gitlab" "check: live folder Merge Requests read: 2 tabs" $local $null 40
  $checks += Test-StaysOpen "live-folder"
  $liveSaved = Get-Content -Raw -Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-live-folder\sidebar.json") -ErrorAction SilentlyContinue
  if ($liveSaved -notmatch 'merge_requests' -or $liveSaved -notmatch 'argo\.gitlab') { $checks += "live-folder: sidebar.json doesn't hold the folder" }
  if (-not (Test-Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-site-icon\Favicons\127.0.0.1.png"))) {
    $checks += "site-icon: the icon wasn't kept"
  }
  # Ask About This Page: off until settings.json turns it on; then a question finds its passage, Summarize This Page
  # (Tab, Tab, Enter in the Ask window) the page's key passages, and a passage (Tab, Enter) finds itself on the page.
  $marshPage = "http://127.0.0.1:$port/marsh"
  # Join Meeting: the check's calendar page stands in for Google Calendar's embed with a signed-in client that has a
  # call on now; the bar's Join Meeting reads it in a hidden page and opens the call. Without a calendar it says so.
  $env:ARGO_TEST_CALENDAR = "http://127.0.0.1:$port/calendar"
  $checks += Test-Argo "join-meeting" $marshPage "{F6}||join meeting{ENTER}" $null $null "loaded 200 $marshPage" "check: join meeting: Standup http://127.0.0.1:$port/meet" '{"searchSuggestions": false, "httpsOnly": false}' $null 25
  $checks += Test-StaysOpen "join-meeting"
  $env:ARGO_TEST_CALENDAR = ""
  $checks += Test-Argo "join-meeting-none" $marshPage "{F6}||join meeting{ENTER}" $null $null "loaded 200 $marshPage" "check: join meeting: no calendar" '{"searchSuggestions": false, "httpsOnly": false}' $null 15
  # Argo Proof: Alt+Shift+P in /draft's text area checks its paragraph with the Harper engine in Argo's hidden page
  # (argo-proof://offline) and the page shows the suggestions; a site turned on is checked without a key, and from
  # the bar; Alt+Shift+R on /draft-select's selected words opens Fix just this.
  $draftPage = "http://127.0.0.1:$port/draft"
  $checks += Test-Argo "proof" $draftPage "chord:12+10+50" $null $null "loaded 200 $draftPage" "check: proof: 2 suggestions, first an " '{"searchSuggestions": false, "httpsOnly": false}' $null 30
  # The engine's page goes when nothing has asked for a while, and only it.
  $env:ARGO_TEST_PROOF_RELEASE = "3"
  $checks += Test-Argo "proof-release" $draftPage "chord:12+10+50" $null $null "loaded 200 $draftPage" "check: proof: engine page released" '{"searchSuggestions": false, "httpsOnly": false}' $null 35
  Remove-Item Env:ARGO_TEST_PROOF_RELEASE
  $checks += Test-StaysOpen "proof-release"
  $proofLog = Join-Path $out "proof.log"
  if ((Test-Path $proofLog) -and -not (Select-String -Path $proofLog -SimpleMatch "check: proof: engine page ready" -Quiet)) {
    $checks += "proof: the engine page never loaded"
  }
  if ((Test-Path $proofLog) -and (Select-String -Path $proofLog -SimpleMatch "should of" -Quiet)) { $checks += "proof: the draft reached the log" }
  $checks += Test-Argo "proof-auto" $draftPage $null $null $null "loaded 200 $draftPage" "check: proof: 2 suggestions, first an " '{"searchSuggestions": false, "httpsOnly": false, "proofSites": ["127.0.0.1"]}' $null 30
  $checks += Test-Argo "proof-site" $draftPage "{F6}||check writing on this site{ENTER}" $null $null "loaded 200 $draftPage" "check: proof: 2 suggestions, first an " '{"searchSuggestions": false, "httpsOnly": false}' $null 30
  if (-not (Select-String -Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-proof-site\settings.json") -SimpleMatch '"127.0.0.1"' -Quiet)) {
    $checks += "proof-site: settings.json doesn't keep the site"
  }
  $checks += Test-Argo "proof-off" $draftPage "chord:12+10+50" $null $null "loaded 200 $draftPage" "check: proof: off in Settings" '{"searchSuggestions": false, "httpsOnly": false, "argoProofOff": true, "proofSites": ["127.0.0.1"]}' $null 15
  $offLog = Join-Path $out "proof-off.log"
  if ((Test-Path $offLog) -and (Select-String -Path $offLog -SimpleMatch "check: proof: engine page opening" -Quiet)) {
    $checks += "proof-off: the engine ran with Argo Proof off"
  }
  $checks += Test-Argo "proof-rewrite" "$draftPage-select" "chord:12+10+52" $null $null "loaded 200 $draftPage-select" "Review the selected text on the page." '{"searchSuggestions": false, "httpsOnly": false}' $null 20
  # The writing desk (Argo's own page): Tab, Enter presses Try an example, whose draft the same engine checks.
  $checks += Test-Argo "proof-desk" $draftPage "{F6}||open writing desk{ENTER}||chord:09||chord:0D" $null $null "loaded 200 $draftPage" "check: proof: 2 suggestions, first an " '{"searchSuggestions": false, "httpsOnly": false}' $null 30
  $deskLog = Join-Path $out "proof-desk.log"
  if ((Test-Path $deskLog) -and -not (Select-String -Path $deskLog -SimpleMatch "check: proof: writing desk open" -Quiet)) {
    $checks += "proof-desk: the desk didn't open"
  }
  # An instruction typed in Argo's own window: only its style reaches the page, whose Fix just this opens on it; Escape
  # lets the selection go; without a selection the bar says why.
  $checks += Test-Argo "proof-instruct" "$draftPage-select" "{F6}||rewrite with an instruction{ENTER}||use plain language{ENTER}" $null $null "loaded 200 $draftPage-select" '"opened":true' '{"searchSuggestions": false, "httpsOnly": false}' $null 25
  $instructLog = Join-Path $out "proof-instruct.log"
  if ((Test-Path $instructLog) -and (Select-String -Path $instructLog -SimpleMatch "plain language" -Quiet)) {
    $checks += "proof-instruct: the instruction reached the log"
  }
  $checks += Test-Argo "proof-instruct-none" $draftPage "{F6}||rewrite with an instruction{ENTER}" $null $null "loaded 200 $draftPage" "Select editable English text within one paragraph first" '{"searchSuggestions": false, "httpsOnly": false}' $null 15
  # Argo Speak: argo-speak.exe downloads the English model once for these checks (and checks its SHA-256), and Windows'
  # own voice says a sentence into a recording, as CI has no microphone (ARGO_TEST_SPEAK_WAV, the check's alone).
  # Ctrl+Shift+Space twice in the page's text field, or the right Ctrl key held, types what Whisper heard; Escape
  # cancels; a password field and a profile without the model get nothing.
  $speakExe = Join-Path $copy "argo-speak.exe"
  $speakModel = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-speak-model\ggml-tiny.en.bin"
  if (-not (Test-Path $speakModel)) { & $speakExe --install $speakModel | Select-Object -Last 1 | ForEach-Object { Write-Host "speak model: $_" } }
  $speakWave = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-speak.wav"
  powershell.exe -NoProfile -Command "Add-Type -AssemblyName System.Speech; `$s = New-Object System.Speech.Synthesis.SpeechSynthesizer; `$f = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo 16000, ([System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen), ([System.Speech.AudioFormat.AudioChannel]::Mono); `$s.SetOutputToWaveFile('$speakWave', `$f); `$s.Speak('The quick brown fox jumps over the lazy dog.'); `$s.Dispose()"
  function Use-SpeakModel($name) {
    $data = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-$name"
    Remove-Item $data -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force (Join-Path $data "SpeakModels") | Out-Null
    Copy-Item $speakModel (Join-Path $data "SpeakModels")
  }
  $speakPage = "http://127.0.0.1:$port/speak"
  $speakSettings = '{"searchSuggestions": false, "httpsOnly": false}'
  $env:ARGO_TEST_SPEAK_WAV = $speakWave
  # Argo gives Whisper ninety seconds. A busy runner needed more than twenty for what takes one, so the words are waited for.
  $heard = "until:check: speak: inserted"
  foreach ($speak in @(
      @("speak", $speakPage, "chord:11+10+20||chord:11+10+20||$heard", "check: speak: inserted"),
      @("speak-hold", $speakPage, "hold:A3+87+87+87||$heard", "check: speak: inserted"),
      @("speak-address", $speakPage, "{F6}||chord:11+10+20||chord:11+10+20||$heard", "check: speak: inserted"),
      @("speak-cancel", $speakPage, "chord:11+10+20||{ESC}", "check: speak: cancelled"),
      @("speak-secret", "http://127.0.0.1:$port/speak-secret", "chord:11+10+20", "check: speak: no field to type into"))) {
    Use-SpeakModel $speak[0]
    $checks += Test-Argo $speak[0] $speak[1] $speak[2] $speak[0] $null "loaded 200 $($speak[1])" $speak[3] $speakSettings $null $(if ($speak[3] -like "*inserted") { 59 } else { 35 })
  }
  foreach ($name in @("speak", "speak-hold", "speak-address")) {
    $speakLog = Join-Path $out "$name.log"
    if (-not ((Test-Path $speakLog) -and (Select-String -Path $speakLog -Pattern "check: speak: field reads .*quick brown fox" -Quiet))) {
      $checks += "$name`: the field doesn't hold the spoken sentence"
    }
  }
  if ((Test-Path (Join-Path $out "speak-cancel.log")) -and (Select-String -Path (Join-Path $out "speak-cancel.log") -Pattern "check: speak: inserted" -SimpleMatch -Quiet)) {
    $checks += "speak-cancel: words went in after Escape"
  }
  $checks += Test-Argo "speak-no-model" $speakPage "chord:11+10+20" $null $null "loaded 200 $speakPage" "check: speak: no model" $speakSettings $null 20
  # Agents in Argo: off until its page's switch is on; then an agent on this PC, over argo-mcp.exe.
  $checks += Test-Argo "agents-on" "https://example.com/" "{F6}||mcp{ENTER}||mouse:0||chord:20" $null $null "loaded 200 https://example.com/" "check: agents: listening on argo-mcp-" '{"searchSuggestions": false}' $null 25
  $agentData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-agents"
  Remove-Item $agentData -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force $agentData | Out-Null
  [System.IO.File]::WriteAllText((Join-Path $agentData "agents.json"), '{"enabled": true}')
  $shellExe = (Get-Process -Id $PID).Path
  foreach ($agent in @(@("agents", "mouse:0||mouse:0||mouse:0||{TAB}||{ENTER}", "check: agents: allowed", @()),
                       @("agents-take-over", "mouse:0||mouse:0||mouse:0||{TAB}||{ENTER}||until:check: agents: pill: check-agent is clicking||chord:11+BE||chord:11+BE||chord:11+BE", "check: agents: taken over", @("-TakeOver")))) {
    $agentOut = Join-Path $out "$($agent[0])-client.txt"
    Remove-Item $agentOut, (Join-Path $agentData "argo.log") -Force -ErrorAction SilentlyContinue
    $client = Start-Process $shellExe -PassThru -WindowStyle Hidden -ArgumentList (@("-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
      "`"$(Join-Path $PSScriptRoot "check-agent-client.ps1")`"", "-Bridge", "`"$(Join-Path $copy "argo-mcp.exe")`"", "-Log", "`"$(Join-Path $agentData "argo.log")`"",
      "-Page", "http://127.0.0.1:$port/agent", "-Out", "`"$agentOut`"") + $agent[3])
    $checks += Test-Argo $agent[0] "https://example.com/" $agent[1] "agents" $null "loaded 200 https://example.com/" $agent[2] $local $null 55 90
    if (-not $client.WaitForExit(20000)) { $client.Kill() }
    $said = if (Test-Path $agentOut) { @(Get-Content $agentOut) } else { @() }
    $said | ForEach-Object { Write-Host "$($agent[0]) client: $_" }
    $wrong = @($said | Where-Object { $_ -like "FAILED*" })
    if ($wrong) { $checks += "$($agent[0]): $($wrong -join '; ')" } elseif ($said -notcontains "done") { $checks += "$($agent[0]): the agent didn't finish" }
  }
  # A spoken instruction: Tab, Space on Speak, Space on Stop, then Enter on the words Whisper heard.
  $instructWave = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-instruction.wav"
  powershell.exe -NoProfile -Command "Add-Type -AssemblyName System.Speech; `$s = New-Object System.Speech.Synthesis.SpeechSynthesizer; `$f = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo 16000, ([System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen), ([System.Speech.AudioFormat.AudioChannel]::Mono); `$s.SetOutputToWaveFile('$instructWave', `$f); `$s.Speak('Make this shorter.'); `$s.Dispose()"
  $env:ARGO_TEST_SPEAK_WAV = $instructWave
  Use-SpeakModel "proof-instruct-speak"
  $checks += Test-Argo "proof-instruct-speak" "$draftPage-select" "{F6}||rewrite with an instruction{ENTER}||chord:09||chord:20||chord:20||until:check: proof: instruction heard||chord:0D" "proof-instruct-speak" $null "loaded 200 $draftPage-select" "check: proof: instruction gives shorter" $speakSettings $null 55
  Remove-Item Env:ARGO_TEST_SPEAK_WAV -ErrorAction SilentlyContinue
  # A page that asks the browser itself for a "Sign in with" prompt, as Reddit does with Google's: the engine has nowhere
  # to show one in Argo and took all of it down (0.4.4). The page must find no such prompt and show its own.
  $promptPage = "http://localhost:$port/sign-in-prompt"
  $checks += Test-Argo "sign-in-prompt" $promptPage $null $null $null "loaded 200 $promptPage" "check: title Own sign-in card" '{"searchSuggestions": false, "httpsOnly": false}' $null 10
  # The pop-up blocker: /popup's script opens /popped without a click, which is held back until Open Blocked Pop-ups;
  # Allow Pop-ups on This Site lets it through when the page loads again.
  $popupPage = "http://127.0.0.1:$port/popup"
  $checks += Test-Argo "popups" $popupPage "{F6}||open blocked pop-ups{ENTER}" $null $null "loaded 200 $popupPage" "check: pop-ups: opened 1" '{"searchSuggestions": false, "httpsOnly": false}' $null 15
  $popupsLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-popups\argo.log"
  if (-not (Select-String -Path $popupsLog -Pattern "check: pop-up blocked http://127.0.0.1:$port/popped" -SimpleMatch -Quiet)) {
    $checks += "popups: the pop-up without a click wasn't held back"
  }
  $checks += Test-Argo "popups-allow" $popupPage "{F6}||allow pop-ups{ENTER}||{F6}||refresh the page{ENTER}" $null $null "loaded 200 $popupPage" "check: pop-up let through http://127.0.0.1:$port/popped" '{"searchSuggestions": false, "httpsOnly": false}' $null 20
  # Settings ▸ Max: turning Ask About This Page on (the eighteenth control) sets up Windows' on-device model for Argo:
  # argo-model.exe gets its package identity (the runner is an administrator, so Windows asks nothing) and asks
  # Windows for the model, which a runner can't run.
  $checks += Test-Argo "max" "https://example.com/" "{F6}||settings{ENTER}||$("{TAB}" * 26)||{ }" $null $null "loaded 200 https://example.com/" "check: model: setup done, identity yes" '{"searchSuggestions": false}' $null 55 240
  & (Join-Path $copy "argo-identity.exe") --remove | Write-Host
  $checks += Test-Argo "ask-off" $marshPage "{F6}||ask about this page{ENTER}" $null $null "loaded 200 $marshPage" "check: ask: off in Settings" '{"searchSuggestions": false, "httpsOnly": false}' $null 15
  $checks += Test-Argo "ask" $marshPage "{F6}||ask about this page{ENTER}||bird counts{ENTER}||{TAB}{TAB}{ENTER}||{TAB}{ENTER}" $null $null "loaded 200 $marshPage" "check: ask: find Silver Marsh is recovering" '{"searchSuggestions": false, "httpsOnly": false, "askOnPage": true}' $null 30
  # The page pinched inward, which the engine makes up (ARGO_TEST_PINCH): its summary opens.
  $env:ARGO_TEST_PINCH = "0.5"
  $checks += Test-Argo "pinched" $marshPage "mouse:-80||until:check: ask opened||shot:pinched" $null $null "loaded 200 $marshPage" "check: pinched: summary" '{"searchSuggestions": false, "httpsOnly": false, "askOnPage": true}' $null 30
  Remove-Item Env:ARGO_TEST_PINCH
  $askLog = Join-Path $out "ask.log"
  if ((Test-Path $askLog) -and -not (Select-String -Path $askLog -SimpleMatch "check: ask question: ok, 1 passages: Bird counts doubled across Silver Mars" -Quiet)) {
    $checks += "ask: the question didn't find its passage"
  }
  if ((Test-Path $askLog) -and -not (Select-String -Path $askLog -SimpleMatch "check: ask summary: ok, 3 passages" -Quiet)) {
    $checks += "ask: Summarize This Page didn't give three passages"
  }
  # Check for Updates, from the bar, against this PC's feeds (ARGO_UPDATE_FEED and ARGO_UPDATE_VERSION are the
  # website check's alone). A newer release's installer downloads and is kept when its SHA-256 matches, and Restart to
  # Update would run it (the check never does); a wrong hash throws it away; the same version is up to date; a build
  # from source (dev) doesn't update.
  $env:ARGO_UPDATE_VERSION = "0.1.0"
  $env:ARGO_UPDATE_FEED = "http://127.0.0.1:$port/update-newer.json"
  $checks += Test-Argo "update-ready" "https://example.com/" "{F6}||check for updates{ENTER}||until:notice: Argo 99.0.0 is ready||shot:update-notice||{F6}||restart to update{ENTER}" $null $null "loaded 200 https://example.com/" "check: update: restart installs" '{"searchSuggestions": false}' $null 25
  # The sidebar says it whole, over as many lines as that takes.
  $checks += Test-Log "update-ready" "check: notice (shows|is cut off)" "shows all of itself"
  $readyLog = Join-Path $out "update-ready.log"
  if ((Test-Path $readyLog) -and -not (Select-String -Path $readyLog -SimpleMatch "check: update: ready 99.0.0" -Quiet)) {
    $checks += "update-ready: the installer wasn't kept"
  }
  if (-not (Test-Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-update-ready\Updates\ArgoSetup-99.0.0.exe"))) {
    $checks += "update-ready: no ArgoSetup-99.0.0.exe in the data folder"
  }
  # Argo quit without it installing: the next check finds the installer still there, and downloads nothing.
  $checks += Test-Argo "update-again" "https://example.com/" "{F6}||check for updates{ENTER}" "update-ready" $null "loaded 200 https://example.com/" "check: update: kept before 99.0.0" $null $null 20
  # Argo's menu on Alt+F, up past Quit and About to Check for updates: the About window checks and says one is ready, and
  # its button then restarts Argo.
  $checks += Test-Argo "menu-updates" "https://example.com/" "chord:12+46||chord:26||chord:26||chord:26||chord:0D||until:is ready. It installs when you quit||shot:about-ready||chord:20" $null $null "loaded 200 https://example.com/" "check: update: restart installs" '{"searchSuggestions": false}' $null 25
  $menuLog = Join-Path $out "menu-updates.log"
  if ((Test-Path $menuLog) -and -not (Select-String -Path $menuLog -SimpleMatch "Argo 99.0.0 is ready. It installs when you quit: Restart to update" -Quiet)) {
    $checks += "menu-updates: the About window didn't say the update is ready"
  }
  if ((Test-Path $menuLog) -and -not (Select-String -Path $menuLog -SimpleMatch "check: about shows all of itself" -Quiet)) {
    $checks += "menu-updates: the About window's last row is cut off"
  }
  $checks += Test-Log "menu-updates" "check: about (is in its|has wrong) colors" "is in its colors"
  $env:ARGO_UPDATE_FEED = "http://127.0.0.1:$port/update-bad.json"
  $checks += Test-Argo "update-mismatch" "https://example.com/" "{F6}||check for updates{ENTER}" $null $null "loaded 200 https://example.com/" "check: update: mismatch 99.0.0" '{"searchSuggestions": false}' $null 20
  if (Test-Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-update-mismatch\Updates\ArgoSetup-99.0.0.exe")) {
    $checks += "update-mismatch: the installer with the wrong hash was kept"
  }
  $env:ARGO_UPDATE_FEED = "http://127.0.0.1:$port/update-current.json"
  $checks += Test-Argo "update-current" "https://example.com/" "{F6}||check for updates{ENTER}" $null $null "loaded 200 https://example.com/" "check: update: current 0.0.1" '{"searchSuggestions": false}' $null 20
  # A release published before its files are up answers 404.
  $env:ARGO_UPDATE_FEED = "http://127.0.0.1:$port/update-missing.json"
  $checks += Test-Argo "update-missing" "https://example.com/" "{F6}||check for updates{ENTER}" $null $null "loaded 200 https://example.com/" "check: update: says The newest version isn" '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_UPDATE_VERSION -ErrorAction SilentlyContinue
  $checks += Test-Argo "update-source" "https://example.com/" "{F6}||check for updates{ENTER}" $null $null "loaded 200 https://example.com/" "check: update: source" '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_UPDATE_FEED -ErrorAction SilentlyContinue
  # The pointer resting on a pinned tab at Gmail or Google Calendar, on the data peek-pinned left: this PC's server answers
  # for Google, and a click opens the mail in the middle, or joins the call that is on.
  $env:ARGO_TEST_OUTLOOK = "http://127.0.0.1:$port/outlook"
  $env:ARGO_TEST_MAIL_FEED = "http://127.0.0.1:$port/mail-feed"
  $env:ARGO_TEST_CALENDAR = "http://127.0.0.1:$port/calendar"
  foreach ($card in @(@("mail-card", "https://mail.google.com/mail/u/0/", "3", "move:200,-12", "https://mail.google.com/mail/u/0?message_id=2"),
                      @("outlook-card", "https://outlook.live.com/mail/0/", "3", "move:200,-12", "https://outlook.live.com/owa/?ItemID=two&exvsurl=1&viewmodel=ReadMessageItem"),
                      @("calendar-card", "https://calendar.google.com/calendar/u/0/r", "1", "move:200,-12", "http://127.0.0.1:$port/meet"),
                      # The same on a tab in Today, from the one the check of Peek left. That loads at launch, where Gmail
                      # would go to its sign-in, so it is a file of Gmail's that stays.
                      @("mail-card-today", "https://mail.google.com/robots.txt", "3", "move:200,-12", "https://mail.google.com/mail/u/0?message_id=2", "peek"))) {
    $cardData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-$($card[0])"
    Remove-Item $cardData -Recurse -Force -ErrorAction SilentlyContinue
    Copy-Item (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-$(if ($card.Count -gt 5) { $card[5] } else { "peek-pinned" })") $cardData -Recurse
    $cardSidebar = Join-Path $cardData "sidebar.json"
    [System.IO.File]::WriteAllText($cardSidebar, ([System.IO.File]::ReadAllText($cardSidebar) -replace "http:(\\?/){2}127\.0\.0\.1:$port\\?/(preview)?(?=`")", $card[1]))
    $checks += Test-Argo $card[0] "https://example.org/" "row:2||row:1||until:check: recent pages: $($card[2]) pages||$($card[3])||click:" $card[0] $null "loaded *" "check: recent page picked $($card[4])" $local $null 25
  }
  # Its row counted down to that call, without the pointer.
  $countdownLog = Join-Path $out "calendar-card.log"
  if (-not ((Test-Path $countdownLog) -and (Select-String -Path $countdownLog -SimpleMatch "check: next meeting: Now" -Quiet))) {
    $checks += "calendar-card: the calendar's row didn't count down to the meeting"
  }
  Remove-Item Env:ARGO_TEST_MAIL_FEED
  Remove-Item Env:ARGO_TEST_OUTLOOK
  Remove-Item Env:ARGO_TEST_CALENDAR
  Stop-Job $server -ErrorAction SilentlyContinue
  if (Test-Path $lookoutLog) { Get-Content $lookoutLog | ForEach-Object { Write-Host "lookout server: $_" } }
  if (-not ((Test-Path $lookoutLog) -and (Select-String -Path $lookoutLog -Pattern "GET /next .*Sec-Purpose: prefetch" -Quiet))) {
    $checks += "lookout: the linked page wasn't loaded ahead"
  }
  Remove-Job $server -Force -ErrorAction SilentlyContinue
  $checks += Test-Argo "lookout-typed" $null "example.org||{ENTER}" $null $null "loaded 200 https://example.org/" "check: lookout ahead: taken https://example.org/" '{"searchSuggestions": false}'
  $checks += Test-Argo "markdown" "https://example.com/" "chord:11+12+10+43" $null $null "loaded 200 https://example.com/" "check: copied [Example Domain](https://example.com/)" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "shield" "https://example.com/" $null $null $null "loaded 200 https://example.com/" "check: shield shielded example.com: jit block"
  $checks += Test-Argo "shield-familiar" "https://example.com/" $null $null $seen "loaded 200 https://example.com/" "check: shield open familiar example.com: jit allow"
  # The shielded page's process runs without the JIT, so without WebAssembly, and gets no WebGPU.
  $shieldLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-shield\argo.log"
  if (-not (Select-String -Path $shieldLog -Pattern "check: page powers https://example.com: webassembly no, webgpu no" -SimpleMatch -Quiet)) {
    $checks += "shield: the shielded page still has WebAssembly or WebGPU"
  }
  $familiarLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-shield-familiar\argo.log"
  if (-not (Select-String -Path $familiarLog -Pattern "check: page powers https://example.com: webassembly yes" -SimpleMatch -Quiet)) {
    $checks += "shield-familiar: the familiar page has no WebAssembly"
  }
  $checks += Test-Argo "shield-off" "https://example.com/" "{F6}||extra protection{ENTER}" $null $null "loaded 200 https://example.com/" "check: site shield off for example.com" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "duplicated" "https://example.com/" "{F6}||duplicate tab{ENTER}" $null $null "loaded 200 https://example.com/" "check: duplicated the today tab https://example.com/ as a today tab, in the background" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "revealed" "https://example.com/" "chord:11+53||{F6}||reveal tab{ENTER}" $null $null "loaded 200 https://example.com/" "check: revealed the shown tab, 0 folders opened, sidebar shown" '{"searchSuggestions": false}' $null 20
  $quotePage = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-quote.html"
  [System.IO.File]::WriteAllText($quotePage, '<!doctype html><title>Quote</title><p id="p">Calm private browsing</p><script>getSelection().selectAllChildren(document.getElementById("p"))</script>')
  $checks += Test-Argo "quote" ([System.Uri]$quotePage).AbsoluteUri "{F6}||copy url as quote{ENTER}" $null $null "loaded * file:*" "#:~:text=Calm%20private%20browsing" '{"searchSuggestions": false}' $null 20
  $page = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-blocked.html"
  [System.IO.File]::WriteAllText($page, '<!doctype html><title>Blocked</title><script src="https://doubleclick.net/argo-check.js"></script><p>Argo blocked a script here.</p>')
  $checks += Test-Argo "secure" "http://example.com/" $null $null $null "loaded 200 https://example.com/" "https only on (engine: on)"
  $banner = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-banners.html"
  [System.IO.File]::WriteAllText($banner, '<!doctype html><title>Banner</title><div id="onetrust-banner-sdk">We use cookies</div><script>document.title="banner "+getComputedStyle(document.getElementById("onetrust-banner-sdk")).display</script>')
  $checks += Test-Argo "banners" ([System.Uri]$banner).AbsoluteUri $null $null $null "loaded * file:*" "check: title banner none" '{"blockCookieBanners": true}'
  $checks += Test-Argo "spaces" $null "new spa{ENTER}||Work{ENTER}||example.com{ENTER}" $null $null "loaded 200 https://example.com/" "check: space renamed to Work"
  Reset-Windows "spaces"
  $checks += Test-Argo "switched" $null "work{DOWN}{ENTER}" "spaces" $null "loaded 200 https://example.com/" "check: bar opens space"
  # With "Only this space's tabs" off the bar finds Work's tab from the first space, and goes there.
  Reset-Windows "spaces"
  $checks += Test-Argo "bar-spaces" "https://example.org/" "{F6}||example.c||{ENTER}" "spaces" $null "loaded *" "check: bar went to a tab in space " '{"searchSuggestions": false, "commandBarCurrentSpaceOnly": false, "commandBarScopeMigrated": true}' $null 20
  Reset-Windows "spaces"
  $checks += Test-Argo "shared" $null "example.org{ENTER}||{F6}||add to fav{ENTER}||{F6}||share fav{ENTER}||{F6}||work{DOWN}{ENTER}" "spaces" $null "loaded * https://example.org/" "check: restored the favorite tab https://example.org/" '{"searchSuggestions": false}' $null 30
  $listed = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-listed.html"
  [System.IO.File]::WriteAllText($listed, '<!doctype html><title>Listed</title><p>Argo blocks this once EasyList is in.</p><script>setInterval(function () { fetch("https://example.com/pagead/conversion.js", { mode: "no-cors", cache: "no-store" }).catch(function () {}); }, 500);</script>')
  $checks += Test-Argo "listed" ([System.Uri]$listed).AbsoluteUri $null $null $null "loaded * file:*" "check: blocked xmlhttprequest by filter" '{"customBlocklists": ["https://easylist.to/easylist/easylist.txt"]}'
  $checks += Test-Argo "suggested" $null "argo ship||{DOWN}{ENTER}" $null $null "loaded *" "check: bar opens row 1, search"
  # A search's address says the site and the words, from its start, not the end or the escapes of a long address.
  $checks += Test-Log "suggested" "check: address field says" "says 'google\.com .* argo ship.*', cursor at 0$"
  # Tab in the bar: a site's name searches it, "%" the open tabs (Backspace takes it back), and the empty field the
  # browser's actions.
  $checks += Test-Argo "site-search" $null "youtu||{TAB}||sea shanties{ENTER}" $null $null "loaded *" "check: bar opens search https://www.youtube.com/results?search_query=sea%20shanties" '{"searchSuggestions": false}'
  # Shift+5 key by key: SendKeys' % sometimes reached the field as 5, without its Shift.
  $checks += Test-Argo "scope-tabs" $null "chord:10+35||{TAB}||{BACKSPACE}||chord:11+4C||example.com{ENTER}" $null $null "loaded 200 https://example.com/" "check: bar left its scope: '%'" '{"searchSuggestions": false}'
  $checks += Test-Argo "scope-actions" $null "{TAB}||copy browser||{ENTER}||chord:11+4C||example.com{ENTER}" $null $null "loaded 200 https://example.com/" "check: bar 'copy browser': 1 rows, completion '', in Actions" '{"searchSuggestions": false}'
  $closed = '[{"archivedAt":"2026-12-01T09:00:00Z","reason":"manual","wasPinned":false,"item":{"id":"D0000000-0000-0000-0000-0000000000C1","children":[],"isUnread":false,"createdAt":"2026-12-01T08:00:00Z","data":{"tab":{"_0":{"url":"https://example.com/","savedURL":"https://example.com/","savedTitle":"Example Domain"}}}}}]'
  # Ctrl+Shift+T key by key: SendKeys' ^+t sometimes reached the window without its Ctrl.
  $checks += Test-Argo "reopened" $null "chord:11+10+54" $null $null "loaded 200 https://example.com/" "check: restored closed tab https://example.com/" $null $closed
  $checks += Test-Argo "archived" "https://example.com/" "{F6}||view archive{ENTER}" $null $null "loaded 200 https://example.com/" "check: archive page lists 1 tabs" '{"searchSuggestions": false}' $closed 20
  $checks += Test-Argo "hidden" "https://example.com/" $null $null $null "loaded 200 https://example.com/" "check: title hidden none" '{"customBlocklists": ["https://easylist.to/easylist/easylist.txt"]}'
  # F6 rather than Ctrl+L: the runner's typed Ctrl can come up before the L reaches the page.
  # Pin/Unpin Tab from the bar, then a launch that keeps the pinned tab without loading it.
  $checks += Test-Argo "pinned" $null "example.com{ENTER}||{F6}||pin tab{ENTER}" $null $null "loaded 200 https://example.com/" "check: tab moved to pinned" $null $null 20
  # Tidy Tab Titles (Settings ▸ Max): a tab pinned gets a shorter name. The runner has no model, so the check's own
  # stand-in answers as the Mac's test copies do (ARGO_TIDY_FAKE_MODEL): the title up to its first separator.
  $tidyPage = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-tidy.html"
  [System.IO.File]::WriteAllText($tidyPage, '<!doctype html><title>Marsh Birds - Wetland Weekly</title><p>Birds.</p>')
  $env:ARGO_TIDY_FAKE_MODEL = "1"
  $checks += Test-Argo "tidy-title" ([System.Uri]$tidyPage).AbsoluteUri "{F6}||pin tab{ENTER}" $null $null "loaded * file:*" "check: tidy title: named 'Marsh Birds'" '{"searchSuggestions": false, "tidyTabTitles": true}' $null 20
  Remove-Item Env:ARGO_TIDY_FAKE_MODEL
  # Tidy Tabs (Settings ▸ Max): six Today tabs, three on birds and three on trains, and Tidy Tabs from the bar. The
  # check's stand-in for the model names each tab's group by its title's first word.
  $tidyTabs = @()
  foreach ($title in @("Birds - Owls", "Birds - Herons", "Birds - Gulls", "Trains - Steam", "Trains - Diesel", "Trains - Electric")) {
    $tidyTab = Join-Path ([System.IO.Path]::GetTempPath()) ("argo-check-tidy-" + ($title -replace '[^A-Za-z]', '') + ".html")
    [System.IO.File]::WriteAllText($tidyTab, "<!doctype html><title>$title</title><p>$title.</p>")
    $tidyTabs += ([System.Uri]$tidyTab).AbsoluteUri
  }
  $env:ARGO_TIDY_FAKE_MODEL = "1"
  $env:ARGO_TEST_TABS = ($tidyTabs[0..4] -join "|")
  $checks += Test-Argo "tidy-tabs" $tidyTabs[5] "{F6}||tidy tabs{ENTER}" $null $null "loaded * file:*" "check: tidy tabs: 2 new groups, 0 tabs joined" '{"searchSuggestions": false, "tidyTabs": true}' $null 20
  Remove-Item Env:ARGO_TEST_TABS
  Remove-Item Env:ARGO_TIDY_FAKE_MODEL
  $tidySidebar = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-tidy-tabs\sidebar.json"
  if (-not ((Test-Path $tidySidebar) -and ((Get-Content -Raw $tidySidebar) -match '"tabGroup"\s*:\s*true'))) {
    $checks += "tidy-tabs: sidebar.json has no tab group"
  }
  $checks += Test-Argo "tidy-groups" $null $null "tidy-tabs" $null "loaded * file:*" "check: restored a tab in the group Trains"
  $checks += Test-Argo "kept" "https://example.org/" $null "pinned" $null "loaded * https://example.org/" "check: restored the pinned tab https://example.com/, not loaded"
  # Go to Tab 1 (Ctrl+1, pressed key by key) after F6, so the keys reach the window, not a page.
  $checks += Test-Argo "numbered" "https://example.org/" "{F6}||chord:11+31" "pinned" $null "loaded * https://example.org/" "check: go to tab 1, https://example.com/" $null $null 20
  # Next Space (Ctrl+Alt+Right) from the first space to Work.
  Reset-Windows "spaces"
  $checks += Test-Argo "stepped" $null "{F6}||chord:11+12+27" "spaces" $null "loaded *" "check: next space, Work" '{"searchSuggestions": false}' $null 20
  # Two fingers over the sidebar go there too, stop at the last space, and come back.
  Reset-Windows "spaces"
  $checks += Test-Argo "swiped" $null "row:1||swipe:360||until:check: next space, Work||swipe:360||shot:swiped-work||swipe:-360" "spaces" $null "loaded *" "check: previous space, " '{"searchSuggestions": false}' $null 25
  $checks += Test-Log "swiped" "check: swiped to the" "previous space"
  # Next Recent Tab in All Spaces (Ctrl+`): example.org in the first space, Next Space to Work, then
  # Ctrl+` goes back to example.org in the first space.
  Reset-Windows "spaces"
  $checks += Test-Argo "recent-spaces" "https://example.org/" "{F6}||chord:11+12+27||{F6}||chord:11+C0" "spaces" $null "loaded *" "check: next recent tab in all spaces, https://example.org/ in space " '{"searchSuggestions": false}' $null 25
  # Move Tab to Space (Ctrl+Alt+1-9): the shown tab moves to that space and the window follows it there. One of the
  # two moves is to the space already shown, which stays put.
  $checks += Test-Argo "move-to-space" "https://example.org/" "{F6}||{ESC}||chord:11+12+32||chord:11+12+31" "spaces" $null "loaded *" "check: moved tab shown in " '{"searchSuggestions": false}' $null 25
  # Manage Spaces: the first space's down arrow (Tab from its name, the up arrow being off) puts Work first. Last
  # of the checks on these spaces, since the order stays.
  Reset-Windows "spaces"
  $checks += Test-Argo "manage-spaces" "https://example.org/" "{F6}||manage spaces{ENTER}||chord:09||chord:20||chord:1B" "spaces" $null "loaded *" "check: manage spaces: moved to 2" '{"searchSuggestions": false}' $null 25
  $manageLog = Join-Path $out "manage-spaces.log"
  if ((Test-Path $manageLog) -and -not (Select-String -Path $manageLog -SimpleMatch "check: manage spaces: Work, " -Quiet)) {
    $checks += "manage-spaces: Work didn't come first"
  }
  # Reset Pinned Tab: example.com pinned, example.org typed in it, then Reset Pinned Tab from the bar.
  $checks += Test-Argo "reset" $null "example.com{ENTER}||{F6}||pin tab{ENTER}||{F6}||example.org{ENTER}||{F6}||reset pinned{ENTER}" $null $null "loaded 200 https://example.com/" "check: reset pinned tab to https://example.com/" '{"searchSuggestions": false}' $null 30
  # Reset all tabs in this Space: the same, with Reset all tabs in this Space from the bar.
  $checks += Test-Argo "reset-all" $null "example.com{ENTER}||{F6}||pin tab{ENTER}||{F6}||example.org{ENTER}||{F6}||reset all{ENTER}" $null $null "loaded 200 https://example.com/" "check: reset all tabs in this space: 1" '{"searchSuggestions": false}' $null 30
  # Switch to Dark Mode from the bar: the page now prefers dark.
  $checks += Test-Argo "appearance" "https://example.com/" "{F6}||dark mode{ENTER}" $null $null "loaded 200 https://example.com/" "check: website appearance dark, page prefers dark" '{"searchSuggestions": false}' $null 20
  # Switch to Next Split View in a split of two, from the new pane: the first pane.
  $checks += Test-Argo "split-pane" "https://example.com/" "{F6}||add split{ENTER}||example.org{ENTER}||{F6}||next split{ENTER}" $null $null "loaded 200 https://example.com/" "check: split pane 1 of 2" '{"searchSuggestions": false}' $null 25
  # Capture Full Page and Capture in Portrait Mode from the bar: example.com goes on the clipboard as a picture,
  # the portrait one laid out 390 wide at 3x.
  $checks += Test-Argo "capture" "https://example.com/" "{F6}||capture full{ENTER}" $null $null "loaded 200 https://example.com/" "check: capture full page " '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "capture-portrait" "https://example.com/" "{F6}||capture in portrait{ENTER}" $null $null "loaded 200 https://example.com/" "check: capture portrait 1170x2532, copied" '{"searchSuggestions": false}' $null 20
  if (-not (Select-String -Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-capture\argo.log") -Pattern "check: capture full page [0-9]{3,}x[0-9]{3,}, copied" -Quiet)) {
    $checks += "capture: the full page wasn't copied"
  }
  # Go Back from the bar after example.org typed over example.com.
  $checks += Test-Argo "back" "https://example.com/" "{F6}||example.org{ENTER}||{F6}||go back{ENTER}" $null $null "loaded 200 https://example.com/" "check: go back" '{"searchSuggestions": false}' $null 25
  # Copy Split as Markdown in a split of example.com and example.org: both pages, as a list of links.
  $checks += Test-Argo "split-copy" "https://example.com/" "{F6}||add split{ENTER}||example.org{ENTER}||{F6}||copy split{ENTER}" $null $null "loaded 200 https://example.com/" "check: copy split: Copied 2 split links: - [Example Domain](<https://example.com/>)" '{"searchSuggestions": false}' $null 25
  # Expand Current Split from the bar in the new pane: example.com keeps the minimum, 220, and sidebar.json
  # has the Mac's width factors.
  $checks += Test-Argo "split-expand" "https://example.com/" "{F6}||add split{ENTER}||example.org{ENTER}||{F6}||expand split view{ENTER}" $null $null "loaded 200 https://example.com/" "check: split view: pane 2 expanded" '{"searchSuggestions": false}' $null 25
  $expandData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-split-expand"
  if (-not (Select-String -Path (Join-Path $expandData "argo.log") -Pattern "check: split view: pane lengths 220, [0-9]{3,} of " -Quiet)) {
    $checks += "split-expand: the first pane didn't keep the minimum"
  }
  # Pretty-printed, so the factors' list starts on the next line: the whole file, not line by line.
  if (-not ((Get-Content -Raw (Join-Path $expandData "sidebar.json")) -match '"widthFactors"\s*:\s*[\[{]\s*"')) {
    $checks += "split-expand: sidebar.json has no width factors"
  }
  # Stay On Top, Reveal Browser Data and Copy Browser Info from the bar (the data folder isn't opened in a check).
  $checks += Test-Argo "on-top" "https://example.com/" "{F6}||stay on top{ENTER}" $null $null "loaded 200 https://example.com/" "check: stay on top on" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "reveal-data" "https://example.com/" "{F6}||reveal browser data{ENTER}" $null $null "loaded 200 https://example.com/" "check: reveal data argo-check-data-reveal-data" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "info" "https://example.com/" "{F6}||copy browser info{ENTER}" $null $null "loaded 200 https://example.com/" "check: copy info: copied Argo dev " '{"searchSuggestions": false}' $null 20
  # Show App in File Explorer in the bar: argo.exe is what it selects (the check opens no Explorer window).
  $checks += Test-Argo "show-app" "https://example.com/" "{F6}||show app{ENTER}" $null $null "loaded 200 https://example.com/" "check: show app argo.exe" '{"searchSuggestions": false}' $null 20
  # Settings ▸ Shortcuts from the bar: New Folder… gets Ctrl+Shift+1 (none before) and
  # works in the same run's data; with websites first, once the page has left the keys.
  $checks += Test-Argo "shortcuts" "https://example.com/" "{F6}||change keyboard{ENTER}||||new folder{TAB}{ENTER}||chord:11+10+31||||{ESC}" $null $null "loaded 200 https://example.com/" "check: shortcuts: set saved" '{"searchSuggestions": false}' $null 25
  $checks += Test-Argo "shortcuts-key" "https://example.com/" "chord:11+10+31" "shortcuts" $null "loaded 200 https://example.com/" "check: command newFolder" '{"searchSuggestions": false}' $null 20
  $shortcutsFile = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-shortcuts\shortcuts.json"
  Set-Content -Path $shortcutsFile -Value '{"newFolder": {"keys": ["Ctrl+Shift+1"], "websites": true}}' -Encoding ascii
  $checks += Test-Argo "shortcuts-websites" "https://example.com/" "mouse:0||click:||chord:11+10+31" "shortcuts" $null "loaded 200 https://example.com/" "check: page key for newFolder, left by the page" '{"searchSuggestions": false}' $null 20
  # Argo's menu from its button: the picture shows it open, and About from it (up past Quit).
  $checks += Test-Argo "menu" "https://example.com/" "menubutton:||click:||shot:menu-open" $null $null "loaded 200 https://example.com/" "check: argo menu, " '{"searchSuggestions": false}' $null 15
  $checks += Test-Log "menu" "check: argo menu (has|lacks) the keys" "has the keys"
  # Down to Zoom, whose Right zooms in and leaves the menu open for the next step.
  $checks += Test-Argo "menu-zoom" "https://example.com/" "menubutton:||click:||chord:28||chord:28||chord:28||chord:28||chord:28||chord:27||chord:27||shot:menu-zoom-open" $null $null "loaded 200 https://example.com/" "check: zoom set to 120%" '{"searchSuggestions": false}' $null 45
  # Bookmarks, the row after it: Return opens it and Return again adds the page to the favorites; the next launch lists it there.
  $checks += Test-Argo "menu-bookmarks" "https://example.com/" "chord:12+46||chord:28||chord:28||chord:28||chord:28||chord:28||chord:28||chord:0D||chord:0D" $null $null "loaded 200 https://example.com/" "check: command favoriteTab" '{"searchSuggestions": false}' $null 45
  $checks += Test-Argo "menu-saved" "https://example.com/" "chord:12+46||chord:28||chord:28||chord:28||chord:28||chord:28||chord:28||chord:0D||shot:menu-saved-open||chord:28||chord:28||chord:0D" "menu-bookmarks" $null "loaded 200 https://example.com/" "check: argo menu shows a saved tab" '{"searchSuggestions": false}' $null 55
  # Its card is as high as Bookmarks while that is open, not as high as the menu.
  $checks += Test-Log "menu-saved" "check: argo menu card" "card (\d+) of \1 high"
  # Pulled as small as it goes, the window keeps room for the sidebar and the page.
  $checks += Test-Argo "window-least" "https://example.com/" "size:200,200||shot:window-least" $null $null "loaded 200 https://example.com/" "check: window is 6" '{"searchSuggestions": false}' $null 15
  $checks += Test-Log "window-least" "check: window is" "is 6[45]\d by 4[2-6]\d"
  # A list longer than the window: the last tab comes into sight when it is shown, and the list's scroll bar pulls it back up.
  $longFolder = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-long"
  New-Item -ItemType Directory -Force $longFolder | Out-Null
  $env:ARGO_TEST_TABS = (@(foreach ($n in 1..26) {
    $longFile = Join-Path $longFolder "long$n.html"
    Set-Content -Path $longFile -Value "<!doctype html><title>Long list $n</title><p>Page $n" -Encoding ascii
    ([System.Uri]$longFile).AbsoluteUri
  }) -join "|")
  $script:tabBarSeen = $false
  $checks += Test-Argo "tabs-long" "https://example.com/" "size:900,600||chord:11+39||shot:tabs-long||tabbar:||pull:-600||shot:tabs-long-up||row:4||wheel:-3" $null $null "loaded *" "check: tabs scrolled to 0" '{"searchSuggestions": false}' $null 40
  Remove-Item Env:ARGO_TEST_TABS
  $checks += Test-Log "tabs-long" "check: shown tab (in|out of) sight" "in sight, scrolled [1-9]"
  if (-not $script:tabBarSeen) { $checks += "tabs-long: the tabs' scroll bar isn't in the picture, or not alone" }
  # And the wheel still moves it.
  $checks += Test-Log "tabs-long" "check: tabs scrolled to" "to [1-9]"
  # The command bar's list stays under its field when the window is pulled narrower.
  $checks += Test-Argo "bar-narrow" "https://example.com/" "size:1000,600||{F6}||exam||size:700,500||shot:bar-narrow" $null $null "loaded 200 https://example.com/" "check: command bar's list " '{"searchSuggestions": false, "showToolbar": true, "toolbarDefaultMigrated": true}' $null 25
  $checks += Test-Log "bar-narrow" "check: command bar's list" "list (\d+) wide under a field \1 wide"
  # A sidebar pulled narrow has room for the menu button's sign, not for its word.
  $checks += Test-Argo "menu-thin" "https://example.com/" "edge:||drag:-150||shot:menu-thin" $null $null "loaded 200 https://example.com/" "check: menu button says no name" '{"searchSuggestions": false}' $null 20
  # In a short window the space editor leaves its icons out rather than its Save.
  $checks += Test-Argo "editor-short" "https://example.com/" "size:900,420||{F6}||edit space{ENTER}||shot:editor-short" $null $null "loaded 200 https://example.com/" "check: space editor's Save is " '{"searchSuggestions": false}' $null 25
  $checks += Test-Log "editor-short" "check: space editor's Save is" "is in sight"
  # Over a dark space a Little Window's bar is dark, as its field is.
  $env:ARGO_TEST_DARK = "1"
  $checks += Test-Argo "little-dark" "https://example.com/" "{F6}||new little window{ENTER}||shot:little-dark" $null $null "loaded 200 https://example.com/" "check: little window bar is dark" '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_TEST_DARK
  # The mouse: a press on History in it runs that row, one on the page closes it, and so does a second on its button.
  $checks += Test-Argo "menu-mouse" "https://example.com/" "menubutton:||click:||move:60,240||click:" $null $null "loaded 200 https://example.com/" "check: view history" '{"searchSuggestions": false}' $null 25
  # So does one where the menu covers the sidebar's edge, and a right press in it opens no menu of the sidebar under it.
  $checks += Test-Argo "menu-edge" "https://example.com/" "menubutton:||click:||move:20,240||rclick:||move:-20,-240||edge:240||shot:menu-edge-open||click:" $null $null "loaded 200 https://example.com/" "check: view history" '{"searchSuggestions": false}' $null 35
  $edgeLog = Join-Path $out "menu-edge.log"
  if ((Test-Path $edgeLog) -and (Select-String -Path $edgeLog -SimpleMatch "check: sidebar menu: " -Quiet)) {
    $checks += "menu-edge: a right press in Argo's menu opened the sidebar's under it"
  }
  $checks += Test-Argo "menu-beside" "https://example.com/" "menubutton:||click:||mouse:300||click:" $null $null "loaded 200 https://example.com/" "check: argo menu closed" '{"searchSuggestions": false}' $null 25
  $checks += Test-Argo "menu-again" "https://example.com/" "menubutton:||click:||click:||shot:menu-shut" $null $null "loaded 200 https://example.com/" "check: argo menu closed" '{"searchSuggestions": false}' $null 25
  $againLog = Join-Path $out "menu-again.log"
  if ((Test-Path $againLog) -and @(Select-String -Path $againLog -Pattern "check: argo menu, ").Count -ne 1) {
    $checks += "menu-again: the button's second press opened the menu again"
  }
  # Stay on top, in Window: each found by its first letter.
  # (A time of 60 or more counts as none.)
  $checks += Test-Argo "menu-window" "https://example.com/" "menubutton:||click:||chord:57||chord:0D||shot:menu-window-open||chord:53||chord:0D" $null $null "loaded 200 https://example.com/" "check: stay on top on" '{"searchSuggestions": false}' $null 45
  $checks += Test-Argo "menu-about" "https://example.com/" "menubutton:||click:||chord:26||chord:26||chord:0D||shot:about-open" $null $null "loaded 200 https://example.com/" "check: about: Version dev: This copy of Argo was built from source" '{"searchSuggestions": false}' $null 20
  # About opens on the screen Argo is on, not always the main one: here the left part of the one there is.
  $env:ARGO_TEST_SCREEN = "0 0 500 700"
  $checks += Test-Argo "about-screen" "https://example.com/" "menubutton:||click:||chord:26||chord:26||chord:0D" $null $null "loaded 200 https://example.com/" "check: about is on Argo's screen" '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_TEST_SCREEN
  # Alt+F with the pointer resting where the menu opens: the keys still count from its end, to Check for updates.
  $checks += Test-Argo "menu-rest" "https://example.com/" "menubutton:||move:60,240||chord:12+46||chord:26||chord:26||chord:26||shot:menu-rest-open||chord:0D" $null $null "loaded 200 https://example.com/" "check: command aboutUpdates" '{"searchSuggestions": false}' $null 45
  $checks += Test-Argo "about-close" "https://example.com/" "{F6}||about this browser{ENTER}||{ESC}" $null $null "loaded 200 https://example.com/" "check: about closed" '{"searchSuggestions": false}' $null 20
  # Essential Keyboard Shortcuts in the bar: the Mac's five rows with their keys on Windows; Escape closes it.
  $checks += Test-Argo "essentials" "https://example.com/" "{F6}||keyboard shortcuts{ENTER}" $null $null "loaded 200 https://example.com/" "check: essential shortcuts: Open a New Tab Ctrl+T; Switch to a Recent Tab Ctrl+Tab; Copy Page URL Ctrl+Shift+C; Add Split View Alt+Shift+=; Open Little Window Ctrl+Alt+N;" '{"searchSuggestions": false}' $null 20
  $checks += Test-Log "essentials" "check: essential shortcuts (shows|is cut)" "shows all of itself"
  $checks += Test-Log "essentials" "check: essential shortcuts (is in its|has wrong) colors" "is in its colors"
  $checks += Test-Argo "essentials-close" "https://example.com/" "{F6}||keyboard shortcuts{ENTER}||{ESC}" $null $null "loaded 200 https://example.com/" "check: essential shortcuts closed" '{"searchSuggestions": false}' $null 20
  # Privacy Snapshot in the bar: the shown page's rows, as the Mac's sheet has them; Escape closes it.
  $checks += Test-Argo "privacy" "https://example.com/" "{F6}||privacy snapshot{ENTER}" $null $null "loaded 200 https://example.com/" "check: privacy snapshot example.com: Address scheme HTTPS; Page engine Chromium; Browsing mode Standard; Filter lists " '{"searchSuggestions": false}' $null 20
  $checks += Test-Log "privacy" "check: privacy snapshot (shows|is cut)" "shows all of itself"
  $checks += Test-Log "privacy" "check: privacy snapshot (is in its|has wrong) colors" "is in its colors"
  $checks += Test-Argo "privacy-close" "https://example.com/" "{F6}||privacy snapshot{ENTER}||{ESC}" $null $null "loaded 200 https://example.com/" "check: privacy snapshot closed" '{"searchSuggestions": false}' $null 20
  # Site Controls (the Mac's ⌘E): Ctrl+E opens the sheet for example.com with the Mac's actions and rows; from the bar,
  # Tab from the first switch to Ad Blocking and Enter turns it off for the site, which the sheet shows; Escape closes it.
  $checks += Test-Argo "site-controls" "https://example.com/" "chord:11+45" $null $null "loaded 200 https://example.com/" "check: site controls example.com: share newBoost captureFullPage capturePortrait; developerSite=off filtersSite=on" '{"searchSuggestions": false}' $null 15
  $checks += Test-Log "site-controls" "check: site controls (shows|is cut)" "shows all of itself"
  $checks += Test-Log "site-controls" "check: site controls (is in its|has wrong) colors" "is in its colors"
  $checks += Test-Argo "site-controls-block" "https://example.com/" "{F6}||site controls{ENTER}||{TAB}||{ENTER}||{ESC}" $null $null "loaded 200 https://example.com/" "check: ad blocking off for example.com" '{"searchSuggestions": false}' $null 25
  $siteLog = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-site-controls-block\argo.log"
  if (-not (Select-String -Path $siteLog -Pattern "developerSite=off filtersSite=off" -SimpleMatch -Quiet)) {
    $checks += "site-controls-block: the sheet didn't show Ad Blocking off"
  }
  if (-not (Select-String -Path $siteLog -Pattern "check: site controls closed" -SimpleMatch -Quiet)) {
    $checks += "site-controls-block: Escape didn't close the sheet"
  }
  $siteSettings = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-site-controls-block\settings.json"
  if (-not ((Test-Path $siteSettings) -and ((Get-Content $siteSettings -Raw) -match '"pausedFilterHosts"\s*:\s*\[\s*"example\.com"'))) {
    $checks += "site-controls-block: settings.json doesn't keep example.com's Ad Blocking off"
  }
  # The engine that was built in: scripts\fetch-cef.ps1 notes it as "158.0.7+g8900448+chromium-158.0.8127.108".
  $engine = "Chromium [0-9.]+ .*CEF [0-9.]+"
  $cefMarker = Join-Path (Split-Path -Parent $PSScriptRoot) "third_party\cef\ARGO_CEF_VERSION"
  if ((Test-Path $cefMarker) -and ((Get-Content $cefMarker -Raw).Trim() -match '^([0-9.]+)\+.*chromium-([0-9.]+)$')) {
    $engine = "Chromium $([regex]::Escape($Matches[2])) .*CEF $([regex]::Escape($Matches[1]))"
  }
  if (-not (Select-String -Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-info\argo.log") -Pattern "check: copy info: copied Argo dev .*$engine / Windows (10|11) \(10\.0\.[0-9]+\)" -Quiet)) {
    $checks += "info: the copied info doesn't name the engine and Windows"
  }
  # Use Selection to Find and Jump to Selection from the bar, with example.com's text selected (Ctrl+A in the page).
  $checks += Test-Argo "find-selection" "https://example.com/" "chord:11+41||{F6}||use selection{ENTER}" $null $null "loaded 200 https://example.com/" "check: find bar shown" '{"searchSuggestions": false}' $null 25
  # The bar opens only for a selection: the page's text, whatever example.com says today.
  if (-not (Select-String -Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-find-selection\argo.log") -Pattern "check: use selection to find: [A-Z]" -CaseSensitive -Quiet)) {
    $checks += "find-selection: the selection wasn't taken"
  }
  $checks += Test-Argo "jump-selection" "https://example.com/" "chord:11+41||{F6}||jump to selection{ENTER}" $null $null "loaded 200 https://example.com/" "check: jump to selection" '{"searchSuggestions": false}' $null 25
  # New Little Window from the bar, example.org typed in its address, then Ctrl+O (Open in): the page goes to the
  # browser window's space as a tab, and the Little Window closes.
  $checks += Test-Argo "little" "https://example.com/" "{F6}||new little window{ENTER}||example.org{ENTER}||||chord:11+4F" $null $null "loaded 200 https://example.com/" "check: opened from a little window: https://example.org/" '{"searchSuggestions": false}' $null 25
  if (-not (Select-String -Path (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-little\argo.log") -Pattern "check: little window loaded 200 https://example.org/, pill 'example.org'" -SimpleMatch -Quiet)) {
    $checks += "little: the Little Window didn't load example.org"
  }
  # Its toolbar hidden until the pointer is at the top, or Ctrl+L.
  $checks += Test-Argo "little-hidden-bar" "https://example.com/" "{F6}||new little window{ENTER}||example.org{ENTER}||until:check: little window toolbar hidden||chord:11+4C" $null $null "loaded 200 https://example.com/" "check: little window toolbar shown" '{"searchSuggestions": false, "autoHideLittleWindowToolbar": true}' $null 25
  # The toolbar: above the page from its menu in the sidebar, an address typed in
  # it, and hidden from its own menu; then floating, out with the pointer at the page's top and gone once it leaves.
  $checks += Test-Argo "toolbar-show" "https://example.com/" "menubutton:||rclick:||shot:toolbar-menu||chord:26||chord:0D||until:check: toolbar above the page||shot:toolbar-above||{F6}||exam||shot:toolbar-typing||{ESC}" $null $null "loaded 200 https://example.com/" "check: toolbar above the page" '{"searchSuggestions": false}' $null 50
  $checks += Test-Log "toolbar-show" "check: command bar (is|isn't) painted" "is painted"
  $checks += Test-Argo "toolbar-kept" "https://example.com/" "chord:11+53||{F6}||example.org{ENTER}||shot:toolbar-alone" "toolbar-show" $null "loaded 200 https://example.com/" "check: address field says 'example.org" $null $null 30
  # The example.org tab from the check before comes back too, and either page can load first.
  $checks += Test-Argo "toolbar-hide" "https://example.com/" "menubutton:||rclick:||shot:toolbar-own-menu||chord:26||chord:0D" "toolbar-show" $null "loaded 200 https://example.*/" "check: toolbar in the sidebar" $null $null 25
  # Shown and hidden again in one go, from Argo's menu and from the address field's own: the sidebar has its rows at the top
  # again, and no scroll bars around tabs that fit (28 Dec).
  $checks += Test-Argo "toolbar-back" "https://example.com/" "menubutton:||click:||shot:toolbar-app-menu||chord:53||chord:53||chord:0D||until:check: toolbar above the page||address:||rclick:||shot:toolbar-field-menu||chord:26||chord:0D||until:check: toolbar in the sidebar||address:||rclick:||shot:toolbar-sidebar-field-menu||{ESC}" $null $null "loaded 200 https://example.com/" "check: toolbar in the sidebar" '{"searchSuggestions": false}' $null 58
  $floating = '{"searchSuggestions": false, "showToolbar": true, "toolbarDefaultMigrated": true, "autoHideToolbar": true}'
  $checks += Test-Argo "toolbar-floats" "https://example.com/" "mouse:200||shot:toolbar-away||chord:11+4C||until:check: toolbar shown||shot:toolbar-floating||{ESC}||mouse:200||shot:toolbar-gone" $null $null "loaded 200 https://example.com/" "check: toolbar hidden" $floating $null 35
  $checks += Test-Argo "toolbar-pointer" "https://example.com/" "mouse:200||move:0,-360||until:check: toolbar shown||shot:toolbar-pointed||mouse:200" $null $null "loaded 200 https://example.com/" "check: toolbar hidden" $floating $null 30
  $checks += Test-Argo "toolbar-split" "https://example.com/" "chord:12+10+BB||example.org{ENTER}||shot:toolbar-over-split" $null $null "loaded 200 https://example.com/" "check: toolbar above the page" $floating $null 30
  # What floats over a page has its own ground on the screen, so the page's words don't show between its own.
  foreach ($painted in @(@("switcher", "tab switcher"), @("full-screen", "full screen hint"), @("agents", "agent pill"),
                         @("peek", "peek toolbar"), @("peek", "peek veil"), @("peek-hidden-bar", "peek toolbar"),
                         @("little-hidden-bar", "little window toolbar"), @("toolbar-floats", "toolbar"))) {
    $paintLog = Join-Path $out "$($painted[0]).log"
    if ((Test-Path $paintLog) -and -not (Select-String -Path $paintLog -SimpleMatch "check: $($painted[1]) is painted" -Quiet)) {
      $checks += "$($painted[0]): the $($painted[1]) shows the page through it"
    }
  }
  # On the data Arc's import left: a link to a site whose profile was picked opens for the space on it, as if from another app.
  $arcData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-imported-arc"
  $arcProfile = @((Get-Content (Join-Path $arcData "sidebar.json") -Raw | ConvertFrom-Json).profiles)[0]
  [System.IO.File]::WriteAllText((Join-Path $arcData "windows.json"), "{`"siteProfiles`": {`"example.org`": `"$($arcProfile.id)`"}}")
  $checks += Test-Argo "little-profile" "https://example.com/" "launch:https://example.org/" "imported-arc" $null "loaded *" "check: little window opens in profile $($arcProfile.name) for 'Work'" $null $null 25
  # A Little Window opens at the size the last one was left at (windows.json's littleWindowSize, the Mac's form).
  $littleKept = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-little-kept"
  Remove-Item $littleKept -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force $littleKept | Out-Null
  [System.IO.File]::WriteAllText((Join-Path $littleKept "windows.json"), '{"littleWindowSize": "{900, 600}"}')
  # The "Open in" menu (Ctrl+Shift+O): every space, the one "Open in" names ticked; picking one opens the page there.
  $checks += Test-Argo "little-menu" "https://example.com/" "{F6}||new little window{ENTER}||example.org{ENTER}||||chord:11+10+4F" $null $null "loaded 200 https://example.com/" " (ticked)" '{"searchSuggestions": false}' $null 25
  $checks += Test-Argo "little-menu-pick" "https://example.com/" "{F6}||new little window{ENTER}||example.org{ENTER}||||chord:11+10+4F||chord:28||chord:0D" $null $null "loaded 200 https://example.com/" "check: opened from a little window: https://example.org/" '{"searchSuggestions": false}' $null 25
  $checks += Test-Argo "little-size" "https://example.com/" "{F6}||new little window{ENTER}" "little-kept" $null "loaded 200 https://example.com/" "check: little window opened 900x600" '{"searchSuggestions": false}' $null 20
  # A link from another app (Argo launched again with a page) opens in a Little Window, as the Mac's default; a
  # Google Meet link opens in the space in use (the Mac's seeded route).
  $checks += Test-Argo "link" "https://example.com/" "launch:https://example.org/" $null $null "loaded 200 https://example.com/" "check: little window loaded 200 https://example.org/" '{"searchSuggestions": false}' $null 25
  $checks += Test-Argo "link-route" "https://example.com/" "{F6}||air traffic{ENTER}||||$("{TAB}" * 6)||{ }||example.org{TAB}||{DOWN}||launch:https://example.org/" $null $null "loaded 200 https://example.com/" "check: link from another app: https://example.org/, space" '{"searchSuggestions": false}' $null 40
  $routed = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-link-route\argo.log"
  if (-not (Select-String -Path $routed -Pattern "link from another app: https://example.org/, space$" -Quiet)) {
    $checks += "link-route: the link didn't go to the space its route names"
  }
  # The same route takes an address typed in a new window's space: it opens in the first window, which has the
  # route's. That window's kept example.org tab may finish loading before the page asked for.
  $checks += Test-Argo "link-typed" "https://example.com/" "chord:11+4E||example.org{ENTER}" "link-route" $null "loaded 200 https://example.*/" "check: opened from a little window: https://example.org/" $null $null 25
  $checks += Test-Argo "link-meet" "https://example.com/" "launch:https://meet.google.com/" $null $null "loaded 200 https://example.com/" "check: link from another app: https://meet.google.com/, space in use" '{"searchSuggestions": false}' $null 25
  # Collapse / Expand Pinned Tabs on pinned's data, with example.org shown: the pinned example.com row
  # goes, and the next launch (collapse-kept) keeps the section collapsed.
  $checks += Test-Argo "collapse" "https://example.org/" "{F6}||collapse pinned{ENTER}" "pinned" $null "loaded * https://example.org/" "check: pinned tabs collapsed: 0 of 1 listed" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "collapse-kept" "https://example.org/" $null "pinned" $null "loaded * https://example.org/" "check: pinned tabs collapsed in this space"
  # Hide Sidebar from the bar; the next launch keeps it hidden.
  $checks += Test-Argo "sidebar" "https://example.com/" "{F6}||hide side{ENTER}" $null $null "loaded 200 https://example.com/" "check: sidebar hidden" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "sidebar-kept" "https://example.org/" $null "sidebar" $null "loaded *" "check: sidebar hidden at launch"
  # New Folder… named Recipes, then Move Tab to Recipes from the bar; a new launch keeps the folder.
  $checks += Test-Argo "foldered" $null "new folder{ENTER}||Recipes{ENTER}||example.com{ENTER}||{F6}||move tab to recipes{DOWN}{ENTER}" $null $null "loaded 200 https://example.com/" "check: tab moved to pinned in folder Recipes" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "folders" "https://example.org/" $null "foldered" $null "loaded * https://example.org/" "check: restored the folder Recipes, open"
  # Collapse All Folders from the bar closes Recipes; the next launch keeps it closed (windows.json).
  $checks += Test-Argo "collapsed" "https://example.org/" "{F6}||collapse all folders{ENTER}" "foldered" $null "loaded * https://example.org/" "check: folders collapsed: 1" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "folders-closed" "https://example.org/" $null "foldered" $null "loaded * https://example.org/" "check: restored the folder Recipes, closed"
  # The pointer resting on the closed folder previews it: typing searches its tabs, Enter goes to the one picked.
  $checks += Test-Argo "folder-preview" "https://example.org/" "row:2||row:1||exam" "foldered" $null "loaded * https://example.org/" "check: folder preview: 1 tabs" $null $null 25
  $checks += Test-Argo "folder-preview-pick" "https://example.org/" "row:2||row:1||until:check: folder preview has the keys||exam||{ENTER}" "foldered" $null "loaded * https://example.org/" "check: folder preview picked https://example.com/" $null $null 40
  # Change Icon in a folder's menu, its first row: Enter opens it, and the first icon is Star. The engine takes the
  # pointer, still at the menu's corner, for a move when the icons appear and goes back to Change Icon, so one more Enter
  # returns to Star and the last picks it. Then the same with the mouse: Change Icon is just below the press, and Star at
  # the top of what it opens, which is as tall as the screen: its place there depends on how far down the folder is.
  $iconFolder = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-folder-icon-mouse"
  Remove-Item $iconFolder -Recurse -Force -ErrorAction SilentlyContinue
  Copy-Item (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-foldered") $iconFolder -Recurse
  $checks += Test-Argo "folder-icon" "https://example.org/" "row:2||row:1||rclick:||chord:28||chord:0D||chord:0D||chord:0D" "foldered" $null "loaded * https://example.org/" "check: folder icon kept: star" $null $null 30
  $checks += Test-Argo "folder-icon-mouse" "https://example.org/" "row:2||row:1||rclick:||move:50,26||move:226,-206||click:" "folder-icon-mouse" $null "loaded * https://example.org/" "check: folder icon kept: star" $null $null 25
  # The pointer resting on a pinned tab at Linear: the pages history has there, and a click opens the one in the middle.
  $pagesData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-recent-pages"
  Remove-Item $pagesData -Recurse -Force -ErrorAction SilentlyContinue
  Copy-Item (Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-pinned") $pagesData -Recurse
  # An earlier check left this space's pinned tabs collapsed, which windows.json keeps.
  Remove-Item (Join-Path $pagesData "windows.json") -Force -ErrorAction SilentlyContinue
  $pagesSidebar = Join-Path $pagesData "sidebar.json"
  [System.IO.File]::WriteAllText($pagesSidebar, ([System.IO.File]::ReadAllText($pagesSidebar) -replace 'https:(\\?/){2}example\.com\\?/', 'https://linear.app/argo'))
  $visit = (Get-Date).ToUniversalTime().AddHours(-2).ToString("yyyy-MM-ddTHH:mm:ssZ")
  $visits = 1..3 | ForEach-Object { "{`"url`": `"https://linear.app/argo/issue/SAIL-$_`", `"title`": `"SAIL-$_ Mend the sail`", `"lastVisit`": `"$visit`", `"visitCount`": 1}" }
  [System.IO.File]::WriteAllText((Join-Path $pagesData "history.json"), "[" + ($visits -join ", ") + "]")
  $checks += Test-Argo "recent-pages" "https://example.org/" "row:2||row:1||until:check: recent pages: 3 pages||move:200||click:" "recent-pages" $null "loaded *" "check: recent page picked https://linear.app/argo/issue/SAIL-" $null $null 25
  # New documents set to Google Docs: the bar has New Google Doc, which opens a new one.
  $checks += Test-Argo "new-document" "https://example.com/" "{F6}||new google doc{ENTER}" $null $null "loaded 200 https://example.com/" "check: new document: https://doc.new" '{"searchSuggestions": false, "newDocumentApps": {"Default": "googleDoc"}}' $null 20
  # Export Spaces from the bar: a bookmarks file with the folder and its tab.
  $exportFolder = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-exported"
  Remove-Item $exportFolder -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force $exportFolder | Out-Null
  $env:ARGO_TEST_SAVE_FOLDER = $exportFolder
  $checks += Test-Argo "exported" "https://example.org/" "{F6}||export spaces{ENTER}" "foldered" $null "loaded * https://example.org/" "check: exported spaces " '{"searchSuggestions": false}' $null 20
  Remove-Item Env:ARGO_TEST_SAVE_FOLDER
  $exported = Get-ChildItem $exportFolder -Filter "Argo Spaces *.html" | Select-Object -First 1
  if (-not ($exported -and (Get-Content -Raw $exported.FullName) -match '>Recipes</H3>[\s\S]*HREF="https://example\.com/"')) {
    $checks += "exported: no bookmarks file with Recipes and example.com in it"
  }
  # The bar learns what was picked for the text typed (commandbar.json); Shift+Delete takes a suggestion out of history.
  $checks += Test-Argo "learned" $null "example.com{ENTER}||{F6}||example.org{ENTER}||{F6}||example.c||chord:10+2E" $null $null "loaded 200 https://example.com/" "check: suggestion deleted" '{"searchSuggestions": false}' $null 30
  $learnedFile = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-learned\commandbar.json"
  if (-not ((Test-Path $learnedFile) -and (Get-Content -Raw $learnedFile) -match '"example\.org"\s*:')) { $checks += "learned: commandbar.json doesn't have what was picked" }
  # A Little Window left alone for longer than Settings says closes; the check pretends seven hours.
  $env:ARGO_TEST_LITTLE_IDLE = "25200"
  $checks += Test-Argo "little-idle" "https://example.com/" "{F6}||new little window{ENTER}" $null $null "loaded 200 https://example.com/" "check: little window closes, unused" '{"searchSuggestions": false}' $null 25
  Remove-Item Env:ARGO_TEST_LITTLE_IDLE
  # A Today tab dragged onto the folder goes in it.
  $checks += Test-Argo "row-filed" "https://example.org/" "row:2||dragto:1,0" "foldered" $null "loaded * https://example.org/" "check: dragged a tab to pinned, in a folder" $null $null 20
  # Edit Pinned URL… from a pinned tab's menu: the tab was on its page, so it goes to the new one.
  # Down past Pin Tab, now Unpin Tab, Add to Favorites and Move to Folder (Reset Pinned Tab is dimmed there).
  $checks += Test-Argo "pinned-url" $null "example.com{ENTER}||row:1||rclick:||chord:28||chord:28||chord:0D||row:1||rclick:||shot:pinned-menu||chord:28||chord:28||chord:28||chord:28||chord:28||chord:28||chord:28||chord:0D||example.org{ENTER}" $null $null "loaded 200 https://example.com/" "check: pinned page now https://example.org" '{"searchSuggestions": false}' $null 40
  # The time counts from the page's load, about ten seconds before the first key.
  # Pinning needs nothing typed: Pin Tab in a tab's menu, and in the menu of a right click on its page.
  $checks += Test-Argo "menu-pin" "https://example.com/" "row:1||rclick:||shot:tab-menu||chord:28||chord:28||chord:0D" $null $null "loaded 200 https://example.com/" "check: tab moved to pinned" '{"searchSuggestions": false}' $null 35
  # The button held a while: letting it go picks nothing, so the keys still find the menu open.
  $checks += Test-Argo "menu-favorite" "https://example.com/" "row:1||rhold:||chord:28||chord:28||chord:28||chord:0D" $null $null "loaded 200 https://example.com/" "check: tab moved to favorite" '{"searchSuggestions": false}' $null 35
  # Its last rows, from the end: Inspect, More, Add to Favorites, Pin Tab.
  $checks += Test-Argo "page-pin" "https://example.com/" "mouse:300||rclick:||shot:page-menu-open||chord:26||chord:26||chord:26||chord:26||chord:0D" $null $null "loaded 200 https://example.com/" "check: tab moved to pinned" '{"searchSuggestions": false}' $null 25
  # The sidebar's edge dragged 60 to the right; the next launch opens it as wide.
  $checks += Test-Argo "edge-drag" "https://example.com/" "edge:||drag:60" $null $null "loaded 200 https://example.com/" "check: sidebar width 332" $null $null 20
  $checks += Test-Argo "edge-kept" "https://example.com/" $null "edge-drag" $null "loaded 200 https://example.com/" "check: sidebar shown at launch, 332 wide"
  # Edit Space… with an icon typed beside the name: the sidebar shows it, in the space's colours.
  $checks += Test-Argo "styled" $null "edit space{ENTER}||+{TAB}W{ENTER}||example.com{ENTER}" $null $null "loaded 200 https://example.com/" "check: space look 'W' #"
  # The editor's icons: every one is in sight, and the screenshot shows only the last one pressed as chosen.
  $checks += Test-Argo "icons" "https://example.com/" "{F6}||edit space{ENTER}||icon:1||click:||icon:12||click:||icon:24||click:||icon:15" $null $null "loaded 200 https://example.com/" "check: icons 24 of 24 in sight" '{"searchSuggestions": false}' $null 30
  if (-not (Select-String -Path (Join-Path $out "icons.log") -Pattern "check: icon picked: creditcard.fill, the box has '\S+'" -Quiet)) {
    $checks += "icons: the last icon pressed wasn't picked"
  }
  # An icon picked over a typed one and saved; then, in the same space, pressed again: it has none.
  $checks += Test-Argo "icon-saved" "https://example.com/" "{F6}||edit space{ENTER}||+{TAB}W||icon:3||click:||icon:25||click:" $null $null "loaded 200 https://example.com/" "check: space symbol 'flag.fill'" '{"searchSuggestions": false}' $null 30
  $checks += Test-Argo "icon-let-go" "https://example.com/" "{F6}||edit space{ENTER}||icon:3||click:||icon:25||click:" "icon-saved" $null "loaded 200 https://example.com/" "check: space symbol ''" $null $null 30
  # A second icon typed beside the first takes its place.
  $checks += Test-Argo "icon-typed" $null "edit space{ENTER}||+{TAB}W||V{ENTER}||example.com{ENTER}" $null $null "loaded 200 https://example.com/" "check: space look 'V' #"
  # Search This Space With DuckDuckGo from the bar: words typed in the space search there, and still do at the next launch.
  $checks += Test-Argo "engined" $null "search this space with duckduckgo{ENTER}||{F6}||argo ship{ENTER}" $null $null "loaded * https://duckduckgo.com/*" "check: search engine duckduckgo" '{"searchSuggestions": false}'
  $checks += Test-Argo "searched" $null "{F6}||argo ship{ENTER}" "engined" $null "loaded * https://duckduckgo.com/*" "check: search engine duckduckgo"
  # New Profile for This Space… from the bar, named Work: the space's pages load again in their own profile.
  $checks += Test-Argo "profiled" $null "new profile{ENTER}||Work{ENTER}||example.com{ENTER}" $null $null "loaded 200 https://example.com/" "check: space profile Profile " '{"searchSuggestions": false}'
  # The archive clock: the typed run's example.com tab, made and last shown long ago, goes to the archive at launch.
  $typedData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-typed"
  $agedData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-aged"
  Remove-Item $agedData -Recurse -Force -ErrorAction SilentlyContinue
  Copy-Item $typedData $agedData -Recurse
  $agedSidebar = Join-Path $agedData "sidebar.json"
  $aged = [System.IO.File]::ReadAllText($agedSidebar) -replace '"(createdAt|timeLastActiveAt)"\s*:\s*"[^"]*"', '"$1" : "2026-01-01T00:00:00Z"'
  [System.IO.File]::WriteAllText($agedSidebar, $aged)
  $checks += Test-Argo "archived" "https://example.org/" $null "aged" $null "loaded * https://example.org/" "check: notice: Auto archived 1 tab"
  # A symbol and a picture the Mac gave the space: the sidebar shows the symbol's glyph, and the picture.
  foreach ($icon in @(@("symbol", '"symbol" : "star.fill", "emoji"', "check: space symbol star.fill, shown"),
                      @("picture", '"iconImage" : "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==", "emoji"', "check: space picture shown"))) {
    $iconData = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-$($icon[0])"
    Remove-Item $iconData -Recurse -Force -ErrorAction SilentlyContinue
    Copy-Item $typedData $iconData -Recurse
    $iconSidebar = Join-Path $iconData "sidebar.json"
    [System.IO.File]::WriteAllText($iconSidebar, ([System.IO.File]::ReadAllText($iconSidebar) -replace '"emoji"', $icon[1]))
    $checks += Test-Argo ($icon[0] + "-shown") $null $null $icon[0] $null "loaded 200 https://example.com/" $icon[2]
  }
  # F3 opens the find bar (F rather than Ctrl+F: see "pinned"), and typing finds the heading's word.
  $checks += Test-Argo "found" "https://example.com/" "{F3}||domain" $null $null "loaded 200 https://example.com/" "check: find found domain: " $null $null 20
  # Zoom In from the bar (F6, as in "pinned"); Chromium keeps the level for the site.
  $checks += Test-Argo "zoomed" "https://example.com/" "{F6}||zoom in{ENTER}" $null $null "loaded 200 https://example.com/" "check: zoom set to 110%" '{"searchSuggestions": false}' $null 20
  $checks += Test-Argo "zoom-kept" "https://example.com/" $null "zoomed" $null "loaded 200 https://example.com/" "check: load end 200 https://example.com/ at 110%"
  $download = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-download.html"
  [System.IO.File]::WriteAllText($download, '<!doctype html><title>Download</title><a id="d" href="data:text/plain,Argo" download="argo-check.txt">Download</a><script>document.getElementById("d").click()</script>')
  $checks += Test-Argo "downloaded" ([System.Uri]$download).AbsoluteUri $null $null $null "loaded * file:*" "check: download finished, kept: argo-check"
  # A folder of the profile's own (Settings > Download location), kept with a "/" in front.
  $saved = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-saved"
  Remove-Item $saved -Recurse -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force $saved | Out-Null
  $savedSetting = "/" + (Resolve-Path $saved).Path.Replace("\", "/")
  $checks += Test-Argo "download-folder" ([System.Uri]$download).AbsoluteUri $null $null $null "loaded * file:*" "check: download finished, kept: argo-check" "{`"downloadLocations`": {`"Default`": {`"folder`": `"$savedSetting`", `"askWhereToSave`": false}}}"
  if (-not (Test-Path (Join-Path $saved "argo-check.txt"))) { $checks += "download-folder: the file isn't in the chosen folder" }
  # Tidy Downloads (Settings ▸ Max): the finished file gets a readable name, here from the check's stand-in for the
  # model (ARGO_TIDY_FAKE_MODEL, as on the Mac): "report_2026_884.txt" becomes "Report.txt".
  $tidyDownload = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-tidy-download.html"
  [System.IO.File]::WriteAllText($tidyDownload, '<!doctype html><title>Quarterly report</title><a id="d" href="data:text/plain,Argo" download="report_2026_884.txt">Download</a><script>document.getElementById("d").click()</script>')
  $env:ARGO_TIDY_FAKE_MODEL = "1"
  $checks += Test-Argo "tidy-download" ([System.Uri]$tidyDownload).AbsoluteUri $null $null $null "loaded * file:*" "check: tidy download: renamed to Report" '{"tidyDownloads": true}'
  Remove-Item Env:ARGO_TIDY_FAKE_MODEL
  $checks += Test-Argo "blocked" ([System.Uri]$page).AbsoluteUri $null $null $null "loaded * file:*" "check: blocked script by domain"
  # What it stopped is kept as Argo closes, for Settings' line.
  $kept = Join-Path ([System.IO.Path]::GetTempPath()) "argo-check-data-blocked\blocking-savings.json"
  if (-not (Test-Path $kept)) { $checks += "blocked: what was blocked wasn't kept" }
}
$failures = @($checks) + @($crashes) | Where-Object { $_ }
# All of icacls's lines first: a pipeline cut short stops it with an exit code the step would take as a failure
# (Windows' package for argo-model.exe adds its own lines to the folder's access list).
$access = icacls $copy
$access | Select-Object -First 2
if ($failures) { throw ($failures -join "; ") }
Write-Host "Every check loaded example.com"
