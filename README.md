# Argo for Windows

A first, minimal Windows build of Argo: a calm, private browser on the Chromium Embedded
Framework (CEF). This version has a window with a sidebar, tabs, an address bar that opens an
address or searches, and its own profile folder. It is written in C++ on CEF's Views, so the
same code also runs on Linux for development.

It shares no code with the Mac app. The rules for the address bar and for which tab shows after
one closes follow ArgoCore on the Mac (`TypedURL`, `SearchEngine`, `CloseSuccessor`), so both
builds behave the same.

## What it does

- **Tabs** in a sidebar on the left. New tab with the button or Ctrl+T; close with the tab's
  close button or Ctrl+W. Ctrl+Tab goes to the tab you were on before, as the Mac's ⌃Tab, so a
  second press comes back, and Ctrl+Shift+Tab to the one you used longest ago. Hold Ctrl and the tab
  switcher shows the space's five most recent tabs: Tab, the arrows and Ctrl+` move, and letting go switches. Ctrl+` and
  Ctrl+Shift+` do the same over every space's tabs (the Mac's ⌃⌥Tab, Next Recent Tab in All
  Spaces), switching space when the tab is in another; Ctrl+Page Down
  and Ctrl+Page Up (or Ctrl+Alt+Down and Up, the Mac's ⌥⌘↓ and ⌥⌘↑) go to the next and previous
  tab in the sidebar. Closing the shown tab goes back to the tab shown before it, else its
  neighbour. Closing the last tab leaves a new one: Argo stays open.
- **The first launch** opens a welcome over the window, as the Mac's does: opening links with Argo, ads, cookie banners
  and secure connections, bringing bookmarks and open tabs from another browser on this PC, favorites, and the space's
  colour and the sidebar's side. Skip or close it any time; it shows once. Nothing of another browser is read until
  you press Import, beyond which ones are there and the names of their profiles. After an import, the favorites step
  offers the sites visited most in that browser, the first four picked.
- **The sidebar with the mouse**, as on the Mac: right-click a tab, a pinned tab or favorite, a split or its
  panes, a group, a folder or the space for its menu. Drag a tab or folder to another place, into a folder, or between
  Today and the pinned tabs; a line shows where it lands, and Esc calls it off. Drag the sidebar's edge to make it wider or
  narrower, far in to hide it; a double click puts it at 228. The next launch keeps the width (`windows.json`).
- **Everything from a right click**: a tab's menu pins it, adds it to the favorites, moves it to a folder and resets it to
  its pinned page; the space's menu folds its pinned tabs and folders and picks its search engine; a page's menu pins its
  tab too, with Share, captures and Ask About This Page under More. What is for the whole app (blank and Little Windows,
  Stay on top, archived tabs, Join meeting) is in Argo's menu.
- **Several tabs at once**, as on the Mac: Ctrl-click picks tabs in the sidebar beside the open one, and Shift-click all
  the ones between. Right-click one of them to copy their links, mute them, open them side by side, duplicate them, move
  them to another space, put them in a new folder or archive them. Dragging one takes the others along, Ctrl+W closes them
  all, and Esc or a plain click lets them go.
- **Edit Pinned URL** and **Replace Pinned URL with Current**, in a pinned tab's or favorite's menu, change the page it
  opens on.
- **Archive tabs after** and **More than four panes in a split** are in Settings. The first is for the
  profile of the space you're in.
- **Peek**, as on the Mac: Shift-click a link, or click a link to another site in a pinned tab or
  favorite, and its page opens on a card over the tab. Esc, Ctrl+W or a press beside it closes it, Ctrl+O
  or Open as Tab keeps it as a tab without loading it again, and Split puts it beside the page. It waits
  while you're on another tab. Settings, Links has its switches.
- **Sleeping tabs**, the Mac's Settings, Tabs, Memory: a tab out of sight for 4 hours (15 minutes to 8
  hours in Settings) gives its memory back and loads again when you open it, where you were on the
  page and with Back leading where it did. The 10 tabs you used last stay, and so does a tab that
  plays sound, records, is in a call or holds text you typed. Settings can also free tabs while
  Windows is short of memory, and the bar's Keep This Site Active leaves a site's tabs alone. The Mac's engine
  puts a page away in place; here the page closes, so what a site keeps for one visit only is lost.
- **Address bar**: type an address or a search and press Enter. Ctrl+L or Ctrl+K puts the cursor
  there, Esc puts the page's address back. "3.14" is a search; "example.com" and
  "localhost:3000" are addresses.
- **Tab in the address bar**, as on the Mac: type a site's name ("youtube", "wiki", "github") and press
  Tab to search that site, "%" and Tab to search the open tabs, or Tab in the empty field to list the
  browser's actions. Backspace in the empty field takes it back, and Esc returns to the page's address.
  With nothing to search, Tab takes the address the field completed.
- **Go to a tab or a space by number**, as on the Mac: Ctrl+1 to Ctrl+8 show the sidebar's first
  to eighth tab (favorites, then pinned tabs, then Today, a folder's tabs where it sits) and Ctrl+9
  the last one; Alt+1 to Alt+9 show a space, and Ctrl+Alt+Right and Ctrl+Alt+Left the next and
  previous space, round to the first or last, as the menu's Spaces does. Two fingers sideways on a
  touchpad over the sidebar go to the next or previous space too, and so does the wheel with Shift
  held. Ctrl+Alt+1 to Ctrl+Alt+9 move the shown tab to that
  space, and the window follows it. Ctrl+Shift+C copies the page's address, without
  tracking parameters.
- **More than one window**: Ctrl+N (or the bar's New Window) opens another window, and Ctrl+Shift+W
  (Close Window) closes one; Argo ends with its last window. A space shows in one window at a time,
  so its tabs have one home: the new window opens on a space no window shows, or on a new space
  when every one is shown. Switching to a space another window shows brings that window to the
  front, and moving a tab to it opens the tab there. Every window open when Argo closed opens
  again at launch, each on its space, where it was and as big, as on the Mac (Settings has the
  switch). The bar's Quit closes them all and keeps them for next time; a window closed on
  its own doesn't come back, unless it was the last.
- **New Incognito Window**: Ctrl+Shift+N (the Mac's ⇧⌘N) or the bar's New Incognito Window
  opens a window whose pages load in a profile kept in memory only. It keeps nothing: no tabs,
  history, closed tabs or downloads list, and it doesn't open again at launch. It shows a space
  of its own, named Incognito in a dark sidebar as on the Mac, and leaves out what changes spaces,
  pins or folders.
  Closing the last incognito window forgets its cookies and site data.
- **Split View**, as on the Mac: Alt+Shift+= (the Mac's ⌃⇧=) or the bar's Add Split View opens
  a new pane beside the page, with the cursor in the address field for what it shows; a split
  holds four panes (eight with the Mac's "more panes" setting). Its panes sit under a Split
  View row in the sidebar, and clicking in one gives it the keys and the address field. Alt+Shift+-
  or Close this Split Pane closes the one in front; Separate Page from Split View takes it out;
  Flip Split View Orientation stacks them or puts them side by side again. A split is kept in
  `sidebar.json` as the Mac keeps it, so it comes back at launch.
- **Import Bookmarks…** in the bar brings another browser's bookmarks and open tabs over, as the Mac's import
  does: Chrome, Edge, Brave, Opera, Opera GX, Vivaldi, Chromium, Firefox, Arc or Zen, picked in the sidebar. Each of
  its profiles becomes a new space, its bookmarks bar as pinned tabs and folders and its other
  bookmarks in an Other Bookmarks folder, and the tabs that were open in its last session in the
  space's Today; Argo shows the first new space when it's done. Firefox brings its default profile: the bookmarks
  toolbar pinned, and its menu and other bookmarks as folders. Arc brings every space, with its name, icon, colours,
  favorites, pinned tabs, folders and open tabs; a space on its own profile gets one here of the same name,
  signed out. The icons those browsers hold for the sites come too, without asking the sites. Arc's Air Traffic Control and archive join Argo's; its other settings stay behind. Zen brings its spaces the same way, its Essentials as each one's favorites.
- **Settings…**: Ctrl+, (the Mac's ⌘,) or the bar's Settings… opens Argo's settings page in a
  tab: the search engine, search suggestions, blocking ads and trackers, blocking cookie banners,
  always using secure connections, loading pages before you click, sharing favorites across
  spaces, and clearing browsing data.
  A change is saved to `settings.json` at once, where the Mac keeps it, and Argo uses it straight
  away. The page is built into the app, like the history page.
- **Lookout** (loading pages before the click), as on the Mac: when the pointer rests on a link
  to the same site, its page starts loading, only up to its first script, so none of its code
  runs before you click. Argo decides on this PC from what you do and sends nothing anywhere. It
  never runs in incognito windows, on links that sign out, delete or pay, on battery saver, on a
  metered connection or when memory is nearly full. Settings has the switch ("Load pages before
  you click", on), and the bar's Load Pages Early on This Site turns it off for one site.
  Pressing a link starts its page before the click lands (another site's only as a prefetch,
  without its cookies), and on a new tab a whole address typed, or a page you've opened at least
  three times, starts loading in a hidden page that Enter then shows.
- **Copy URL as Markdown**: Ctrl+Alt+Shift+C (the Mac's ⌥⇧⌘C) or the bar's command copies the
  page as a Markdown link, `[title](address)`, with the tab's own name when it has one and the
  address without tracking parameters.
- **Extra protection for new sites**, as on the Mac: a site you haven't been to before opens
  without the JavaScript JIT (and so without WebAssembly) or WebGPU, and can't reach USB, HID or
  serial devices, until you've come back on three separate occasions or pinned it. Pages on this PC
  never get it. The visit count stays on this PC in `site-visits.json` and goes when you clear
  history; the first launch counts what history already has. The bar's Extra Protection on This
  Site turns it off for the shown site, and on again.
- **Duplicate Tab** in the bar puts a copy of the page right after its tab and leaves it in the
  background, as the Mac's Duplicate does: a pinned tab's copy is pinned, a split pane's goes
  below its split, and a favorite's is a Today tab. **Reveal Tab in Sidebar** brings the sidebar
  back if it's hidden, opens the folders the shown tab sits in and scrolls to it.
- **Copy URL as Quote** in the bar copies what you selected on the page in quotes, with a link
  under it that opens the page scrolled to those words, as the Mac's ⌃⇧⌘C does. With nothing
  selected, the sidebar's foot asks you to select some first.
- **Picture in Picture** in the bar pops the page's video out into a floating window, as the
  Mac's View menu does: the one playing, else the largest. **Pause All Media** pauses what plays in
  every page Argo has loaded, in every window and space, and never starts anything again; the
  sidebar's foot says how many tabs it paused.
- **Automatic Picture in Picture**: a video playing with sound pops out when you go to another tab, and
  goes back into its page when you return. Settings, Advanced turns it off, and Site Controls
  (Ctrl+E) does for one site. Going to another space or app leaves the video in its page.
- **Now playing**: music in a tab out of sight has a card at the sidebar's foot: press its name to go to
  the tab, pause and play it there, or × to stop it and put the card away.
- **A red mark** leads a tab that uses the camera or microphone.
- **YouTube's video ads** are skipped while Block ads and trackers is on, the card some end on too, and Settings says there how much
  was kept from loading, counted on this PC.
- **Save Page As**: Ctrl+Shift+S (the Mac's ⇧⌘S) or the bar's Save Page As asks where, with
  the page's title as the name, and saves the whole page in one `.mhtml` file; a `.html` name
  saves its HTML only. The sidebar's foot says when it's saved.
- **Reset Pinned Tab** in the bar takes the shown pinned tab or favorite back to the page it was
  pinned on, with that page's name, as the Mac's does. **Collapse / Expand Pinned Tabs** folds the
  space's pinned tabs away, leaving only the open one's row and the one you were last on, as the
  Mac's View menu does; a ▸ after the space's name shows it's folded, Reveal Tab in Sidebar opens
  it for a pinned tab, and every window and the next launch keep it (`windows.json`).
- **Reset all tabs in this Space** in the bar takes every pinned tab of the space back to its
  page at once (favorites stay), as on the Mac.
- **Installer**: ArgoSetup.exe installs Argo for you alone, with no administrator prompt, into
  %LOCALAPPDATA%\Programs\Argo, adds it to the Start menu and registers it with Windows as a browser.
  **Set as Default Browser** in the bar then opens Windows' Default apps on Argo, where Windows lets
  you choose it; a copy run from a folder says to install it first. Uninstalling keeps your data
  in %LOCALAPPDATA%\Argo. A page file Windows opens with Argo opens as its file:// address.
- **Developer tools**: F12 or Ctrl+Alt+I opens and closes a page's DevTools; Ctrl+Alt+J opens them on
  the JavaScript console (and closes them when it shows), and Ctrl+Alt+C opens them with the element
  picker on, the Mac's ⌥⌘I, ⌥⌘J and ⌥⌘C.
- **App icon**: the Mac's fluid A on a cream plate, on argo.exe, the installer, the Start menu, every
  window's title bar and the taskbar. argo.exe is CEF's bootstrap.exe copied, so the build writes the
  icon into it afterwards (`tools/set_exe_icon.cc`).
- **Argo's menu**: the Menu button at the sidebar's top, or Alt+F, has what the Mac keeps in its menu bar: new tabs and
  windows, zoom with its buttons in the row, bookmarks (the space's favorites and pinned tabs, and adding the page to them), history, downloads, the Library, spaces, printing, tools, Settings and Help, each with its keys as they
  are now. What needs a website is off on Argo's own pages. **About Argo** in it shows the version and the engine and
  where updates stand; **Check for updates** opens the same window and checks, and its button restarts Argo once an
  update is ready.
- **Check for Updates** in the bar reads the newest release's `argo-update.json`, downloads its
  ArgoSetup.exe from the same host with no cookies, and keeps it only when its SHA-256 matches. It
  installs quietly when you quit, or now with **Restart to Update**, which opens Argo again after.
  Opening Argo while its update still installs leaves it to the installer, which opens the new version when it's done.
  An installer that was downloaded but didn't run is used again, not downloaded again, and it runs only while its
  SHA-256 still matches.
  Argo also checks on its own once a day. A build from source (version "dev") never updates.
- **Signed updates**: a build given `-DARGO_UPDATE_KEY=` takes only an update signed with that key. Run
  `pwsh scripts/new-update-key.ps1` once, then put the public key in the repository's Actions variable
  `ARGO_UPDATE_KEY` and the private key in the secret `ARGO_UPDATE_SIGNING_KEY`. Without them, updates are checked
  against the feed's SHA-256 only. Keep a copy of the private key: copies of Argo built with the public one install
  nothing signed by another.
- **Releases**: pushing a tag like `v0.1.0` builds that version, checks that the installed Argo says so, and publishes a GitHub
  release with ArgoSetup.exe and argo-update.json (`.github/workflows/release.yml`). A release published on
  GitHub gets the same files in about half an hour, and the version before stays the latest until then. Check for
  Updates reads `releases/latest/download/argo-update.json`, so it needs releases anyone can
  download: a public repository, or `-DARGO_UPDATE_FEED=` pointing somewhere public.
- **New Blank Window** in the bar opens a window of your own profile whose sidebar is its own
  ("This Window", in a lavender tint), kept nowhere. Its bar's **Switch to** a space moves its tabs
  there and closes it, as the Mac's Move to… does.
- **Clear Browsing Data…** (Ctrl+Shift+Delete, the Mac's ⇧⌘⌫) clears history from the time you
  pick, and every cookie and cached file in each profile. **Clear History…** still clears history
  alone. **Change Profile** opens the space's editor, where its profile is chosen.
- **Language Settings** in the bar shows the languages websites are asked for in the space's
  profile, as codes most wanted first ("fr, en"), with their names. Saving changes them at once.
- **New Stronghold Window** in the bar opens a private window in Midnight with a profile of its
  own, apart from incognito windows'. Every site in it runs shielded (no fast JavaScript engine,
  WebAssembly, WebGPU or device access) and loads over HTTPS, and it keeps nothing when closed.
- **Open Library…** (Ctrl+Shift+L) opens Argo's Library page: Downloads, Media, Archived tabs
  and Spaces, each with a search field. **View Media…** opens it at Media: the pictures and videos
  at the top of Documents, Desktop, Screenshots and Downloads, newest first, with Windows' own
  small copies. Show in folder and Hide from Library are under each one. A click opens the file's
  preview over the page, with a bigger copy: ‹ › or the arrow keys step through the grid, ⋯ has
  Copy Image (or Copy Video), Show in folder and Hide from Library, Open hands it to its app, and
  ✕ or Esc closes it.
- **Page Lens** in the bar puts a magnifier over the page, as the Mac's View ▸ Page Lens: drag it or
  use the arrow keys (Shift for bigger steps), and Escape closes it. It reads nothing on the page
  but its size, and stays away from pages with a password field or a focused field.
- **Secure DNS** and **Check spelling while typing** are on the settings page, as in the Mac's
  Settings. Secure DNS is Automatic (the network's own resolver) until you pick Off or a provider
  such as Cloudflare or Quad9; spell check is set for the shown space's profile.
- **Pop-ups** a page opens without a click are held back, as on the Mac. A button by Reload shows
  while the page has some; its menu opens one or all of them as tabs, or always allows the site.
  The bar's Open Blocked Pop-ups and Allow Pop-ups on This Site do the same.
- **A right click on a page** lists what can be done with the link, picture, video, selection or page
  under the pointer, in Chrome's order: links open in a new tab, a split, a Little Window or an
  incognito one, and Inspect is last. A link clicked with Ctrl or the middle button opens in a tab
  behind the page, with Ctrl+Shift in front, with Shift in a Peek (a Little Window with that switch off) and with Alt it's saved.
- **Site icons** show beside their tabs. They come from the page itself, never an icon service, and
  are kept in `Favicons` until Clear History for all time. Incognito windows keep none.
- **Print** is also Ctrl+P.
- **Back and Forward** list the pages that way, as on the Mac: right-click either button or hold it
  down, and pick one to go straight to it. Ctrl-click opens the nearest one in a new tab.
- **Pages that stop**: when a page crashes, runs out of memory or doesn't answer for fifteen seconds,
  Argo says so and offers to load it again. One that stopped behind another tab loads again when you open it.
- **What a page asks for** comes up in a small window over it, in the Mac's words: the camera and
  microphone, a location, notifications and the engine's other permissions. An answer is kept for
  the site; **Reset Permissions for This Site** in the bar asks again. Sharing the screen shares all
  of it and is asked every time. A question waits for its tab to be shown and goes with its page.
- **A server's own sign-in** (HTTP Basic and the like) asks for its user name and password there too,
  only for the page being opened, never for something inside it.
- **"Sign in with Google"** and the like come up as the site's own card or button. The browser prompt some
  sites ask for instead (FedCM) needs Chrome's own tabs and took Argo down, so sites don't find it.
- **Links to other apps** (`zoommtg:`, `spotify:`) ask "Open Zoom?" first and mail links open the mail
  app, without a blank tab. Without a click a page may ask once. Schemes known to run things on
  Windows (`ms-msdt:`, `search-ms:`) are never handed over.
- **Full screen**: a video fills the screen, and Esc always leaves it. **Enter / Exit Full Screen**
  (F11, the Mac's ⌃⌘F) is the window's own.
- **Toggle Developer Mode for this Site** (Ctrl+Shift+D, the Mac's ⌃D) shows the site's host and
  port beside its tabs' titles, as Arc's developer mode does. localhost, 127.0.0.1 and `*.localhost`
  are in it by themselves until turned off.
- **Ask About This Page** and **Summarize This Page** in the bar open an Ask window beside the
  browser window, as the Mac's page assistant does without Apple Intelligence: the passages from
  the page that answer the question, or its key passages, and a passage pressed is found on the
  page. It is off until Settings ▸ Max turns it on, only reads what the page shows, works on this
  PC and sends nothing anywhere, and never runs in incognito windows. A right-click's More and the
  menu's More tools have them too, and pinching a page inward on a touchpad at its actual size
  summarizes it; a page that uses the pinch itself, as a map does, keeps it.
- **Settings ▸ Max** runs Max features only on Windows' own on-device model (Phi Silica, on a
  Copilot+ PC), never a cloud service or an API key. Turning Ask About This Page on sets it up:
  `argo-identity.exe` gives `argo-model.exe` a package identity of its own, signed with a key this PC makes and
  trusted only here (Windows asks once, as administrator), so Windows lends it the model.
  Settings says what the model can do on this PC. Uninstalling Argo removes the package and key.
  Once the model is ready, Ask About This Page answers with it, using the Mac's prompt: an answer
  with its key words in bold, the page's own sentences it quotes (any quote not on the page is
  dropped) and how much of the page it read. Without the model it shows passages as before.
- **Tidy Tab Titles** (Settings ▸ Max) gives a tab you pin a tidier, shorter name from Windows'
  on-device model, with the Mac's prompt, as Arc Max did. The name is the tab's own, so Rename Tab…
  changes it and an empty name brings the page's title back.
- **Tidy Downloads** (Settings ▸ Max) renames a finished download to something readable, from its
  file name, the tab it came from and the site, with Arc's prompt on Windows' on-device model.
  The notice says the new name for eight seconds; clicking it takes the old name back.
- **5-Second Previews** (Settings ▸ Max): rest the pointer on a link for a second on Google, X or
  Hacker News, or on any link with Shift held, and a card summarizes the page behind it with Windows'
  on-device model and the Mac's prompt, as Arc Max did. The page is fetched without your cookies, and
  never from this PC or your local network; a link within the same site gets a small card instead.
- **Instant Links** (Settings ▸ Max): Shift+Enter on a search in the bar asks Windows' on-device model
  for a plan, with the Mac's prompt and rules, and opens the top results as tabs, a split or a pinned
  folder, as Arc Max did. Results are read from Google's page in a hidden page; with another search
  engine, or in an incognito window, the engine's own results page opens instead.
- **Tidy Tabs** (Settings ▸ Max) puts Today's loose tabs into groups with Windows' on-device model,
  as Arc Max did, once you have six or more: press Tidy under the divider, or Tidy Tabs in the bar.
  New groups go after the loose tabs and a tab whose group Today has joins it. A group's row opens
  and closes it, and `sidebar.json` keeps groups as the Mac's tab groups.
- **New Boost** in the bar restyles the site you're on, as the Mac's Boosts do: a tint, inverted
  lightness, contrast, brightness and saturation, one of 20 fonts, text size and case, and your own
  CSS and JavaScript, in an editor beside the window. Every page on the site shows each change at
  once, and `boosts.json` keeps them as the Mac does. **View Boosts…** lists them in the Library,
  where one opens its editor or is deleted. **Zap** in the editor hides parts of the
  site: what the pointer is on lights up, a click asks whether to hide it alone or everything like it, and the
  editor lists what's hidden with a Restore for each. Sharing a boost isn't on Windows yet.
- **Open Task Manager** in the bar shows each of Argo's processes with its memory and processor
  use, updated every two seconds, and End Process for one that can end.
- **Share…** in the bar opens Windows' Share window with the page's title and link, to send it to
  an app, a nearby PC or a contact.
- **Load the page first** (Settings ▸ Speed, on by default): videos, maps and posts from other sites
  wait as a quiet box, and nothing is asked of their site until you click the box or the page has
  settled with it on screen. Load the Page First on This Site in the bar turns it off for one site.
- **Manage Spaces…** in the bar lists every space with its icon and how many tabs it holds: a name
  opens that space, the arrows move it up or down the sidebar's order, and Edit, Delete and New
  Space do what the space editor does.
- **Website appearance**: Switch to Dark Mode, Switch to Light Mode and Switch to Automatic
  Appearance in the bar (the Mac's View menu), or Settings ▸ Appearance, pick the look pages that
  offer both show; Automatic follows Windows.
- **Switch to Next Split View** and **Switch to Previous Split View** in the bar move the keys to
  the split's next or previous pane, as the Mac's View menu does.
- **Capture Full Page** and **Capture in Portrait Mode** in the bar copy the page as a picture,
  the whole page or as a phone shows it (390 wide, at 3x), as the Mac's File menu does.
- **Capture part of the page**, in the menu under More tools, a right-click's More and on Ctrl+Shift+2:
  drag around a part of the page or click it, and it is copied as a picture. Esc cancels.
- **Go Back** and **Go Forward** are in the bar too, beside Alt+Left and Alt+Right.
- **Copy Split as Markdown** in the bar copies the shown split's pages as a list of links, as the
  Mac's Edit menu does, leaving out any page whose address would share a sign-in or a secret.
- **Expand Current Split** in the bar gives the pane in front the split, the other panes keeping
  220 points, as the Mac's View menu does; Windows has no dividers to drag, so Expand on the pane
  already expanded shares the split equally again. The widths are the Mac's, in sidebar.json.
- **Stay On Top** in the bar keeps the window above other apps' windows until it is chosen again,
  and **Reveal Browser Data** and **Copy Browser Info** are there as in the Mac's Help menu: the
  data folder in File Explorer, and Argo's, the engine's and Windows' versions on the clipboard.
- **Use Selection to Find** in the bar finds the page's selected text, and **Jump to Selection**
  scrolls the selection back into view, as in the Mac's Edit menu.
- **New Little Window** (Ctrl+Alt+N, the Mac's ⌥⌘N) opens a small window of one page with its
  address above it. **Open in** *space* (Ctrl+O) moves the page into that space as a tab, and
  Its chevron, or Ctrl+Shift+O, lists every space to open the page in instead.
  **Close Little Windows** in the bar closes them all. The next one opens at the size the last was left at.
  With more than one profile, its toolbar names the page's: pick another and the page loads again there, and later links
  to that site from other apps open in it. Settings can hide its toolbar, and a Peek's, until the pointer is at the top.
- **Show App in File Explorer** in the bar opens Argo's folder with argo.exe selected.
- **Essential Keyboard Shortcuts** in the bar ("shortcuts") opens a small window at the top right with
  the five shortcuts that matter most and their keys.
- **Change Keyboard Shortcuts…** in the bar, or Settings ▸ Keyboard shortcuts, lists every shortcut as the Mac's
  Settings ▸ Shortcuts does: press an action, then its new keys. Any command of the bar can get keys. Keys another
  action had move over, **Let websites use these keys first** gives a page its turn, and each one, or all, can be
  reset. They're kept on this PC in shortcuts.json.
- **Lookalike sign-in guard**: on a site that isn't one you use but looks like one (letters that look
  alike, a typo, a known name borrowed, as `paypal-login.com`), putting the cursor in a password field
  brings a sheet that points to the real site. It's decided on this PC from your history and pinned tabs.
  A password typed on a site you know is kept as a salted hash (password-checks.json, never the password);
  the same password typed on another site brings a sheet saying where you use it. Clearing all history
  deletes the hashes.
- **Privacy Snapshot** in the bar shows what protects the page shown: its address scheme, engine and
  browsing mode, then filter lists (or paused on this host) and Prefer HTTPS.
- **Join Meeting** in the bar opens the video call on now, else today's next, from a Google Calendar
  pinned tab or favorite, as on the Mac. A hidden page of the calendar reads it with the space's own sign-in.
- **Argo Proof**, the Mac's writing checker, checks a draft on this PC with the Harper grammar engine. Press
  Alt+Shift+P in a text field to check its paragraph, or Alt+Shift+R on selected words for Fix just this; Check
  Writing on This Site in the bar checks a site's drafts by itself. Suggestions, Ignore once and Learn word are the
  Mac's own. The engine runs in a hidden page of Argo's own, never in incognito or Stronghold windows, and nothing
  leaves the PC; learned words stay in proof-words.json. Settings ▸ Argo Proof turns it off. **Open Writing Desk** in
  the bar is a page of Argo's own for a draft that isn't on a website: Check writing (Ctrl+Enter) lists its suggestions,
  and the draft is kept nowhere. **Rewrite with an Instruction** opens a small window for the selected words: type or
  speak "make this warmer", "make this shorter" or "use plain language" and press Preview. The words stay in that window
  (Argo Speak hears them on this PC); the page is only told which of the three edits to show.
- **Argo Speak** types what you say into the text field you're in: hold the right Ctrl key, talk and let go, or
  press Ctrl+Shift+Space to start and again to stop; Esc cancels. argo-speak.exe hears it on this PC with OpenAI's
  Whisper Tiny English model (whisper.cpp), downloaded once from Settings ▸ Speak and checked before each use; the
  recording stays in memory and nothing heard is sent anywhere. Passwords and codes never get words.
- **Site Controls** (Ctrl+E, the Mac's ⌘E) opens a sheet for the page shown: Share, New Boost (or Copy URL),
  Capture Full Page and Capture in Portrait Mode; the site's boosts, each turned on or off with a press; the site's
  own switches for Developer Mode, Ad Blocking, Load pages early, Extra protection and Page first; whether the
  connection is secure; and a More menu with Clear Cache, Clear Cookies, Manage Boosts…, New Boost… and Privacy
  Snapshot. Ad Blocking off leaves the site alone from its next load, and settings.json keeps it.
- **Links from other apps** (Argo started again with a page while it runs) open in a Little Window,
  as on the Mac, or where Settings ▸ Links in the Mac's settings.json routes them; Google Meet calls
  open in the space in use. Starting Argo again without a page brings its window forward.
- **Collapse All Folders** and **Expand All Folders** in the bar close or open every folder of
  the shown space's pinned tabs at once, as on the Mac; Argo remembers which are open.
- **Folder previews**: rest the pointer on a closed folder and a card beside the sidebar lists every tab in it, the
  last used first, with a field to search them. Up, Down and Enter or a click go to one; a right click copies its
  link, opens it in Split View, duplicates or archives it. Settings, Previews turns it off.
- **Recent pages**: rest the pointer on a favorite or pinned tab on Linear, Notion, Figma or Confluence and a card lists
  the pages you visited there, with a button for a new one. A click opens it in that tab. The list comes from your
  history on this PC; Settings, Previews turns it off.
- **New documents**: pick Google Docs, Notion, Word or Confluence in Settings, Command bar and the bar gets a command that
  makes one, such as New Google Doc. Each profile has its own choice.
- **Mail and calendar cards**: rest the pointer on a Gmail or Outlook tab and a card lists your unread mail; on
  Google Calendar, Outlook Calendar or Notion Calendar, what's left of today, where a click on a call that is on or about to
  start joins it. Argo asks the site only then, with the space's own sign-in, and keeps nothing. Settings, Previews turns
  each off.
- **Time to the next meeting**: a Google Calendar favorite or pinned tab counts down the last hour to it ("12m"), and says Now
  while a call runs. For that Argo asks Google every five minutes, as on the Mac; Settings, Previews turns it off.
- **Tabs in every space**: turn off Settings, Command bar, Only this space’s tabs and the bar finds the tabs of your
  other spaces too, and goes to the space to show one. Tabs you switch to often come first.
- **Folder icons**: Change Icon in a folder's menu gives it one of the Mac's 24 icons, shown before its name.
- **Export Spaces…** in the bar, or Settings, Data, Export…, saves every space's favorites, pinned tabs and folders
  as a bookmarks file that Chrome, Edge, Firefox and other browsers can import.
- **The bar learns**: the page you pick for what you typed comes first the next time, and a command you run often comes
  before others the text names. Shift+Delete on a page's row takes it out of history. It all stays on this PC, and
  Clear History… clears it.
- **Links with keys held**: Ctrl+Alt and a click opens a link beside the page in Split View, or in a Little Window with
  Settings, Little Window. The middle button can add a pane to a split. A Little Window unused for six hours closes; one
  or twelve hours can be picked instead.
- **Paste and Go**: Ctrl+Alt+V (the Mac's ⌥⌘V) or the bar's Paste and Go opens the copied link
  in a new tab, or searches the copied text there. In a text field, Argo's own or a page's, it
  pastes instead, so a stray press never leaves what you write.
- **Settings sync**: Settings, Sync, Use a Folder… keeps your spaces, pinned tabs, favorites, tabs, settings and
  shortcuts the same on every computer that shares a folder in OneDrive, Dropbox or a similar service, in the
  Mac's format, so a Mac and a PC can share one. A sidebar already there is taken only after you choose which one
  to keep, and the one replaced stays as `sidebar-before-sync.json`. Changes made on two computers are put
  together. Argo has no server of its own, and logins, cookies and history stay on each computer. Export… and
  Import… save and take the same files once. The Mac's iCloud sync isn't on Windows.
- **Sidebar on the right**: Settings, Appearance has the Mac's switch. The page takes the left side, in
  every open window at once.
- **Hide Sidebar**: Ctrl+S (or the bar's Hide Sidebar) hides the sidebar so the page takes the
  window, and Ctrl+S shows it again; Argo opens the way it was left. While it's hidden, Ctrl+L,
  Ctrl+K, F6 and a new tab bring it back for typing an address, and it hides again once the page
  has the keys; the space editor and the downloads list bring it back while they're open.
- **The toolbar**: Back, Forward, Reload, the address and the menu are in the sidebar, as the Mac has the address to
  begin with. The menu's Show toolbar above the page, a right-click there or on the sidebar, or Settings, Appearance, puts
  them in a toolbar above the page, which stays with
  the sidebar hidden. Right-click the toolbar to hide it again, or to have it float over the page only while the pointer
  is at the top (Automatically Hide Toolbar; Ctrl+L brings it out too). A split keeps it in sight. It
  can get keys in Settings, Keyboard shortcuts: the Mac's are Developer Mode's here.
- **View History**: Ctrl+Y (the Mac's ⌘Y), Ctrl+H or the bar's View History opens a page of the
  pages you visited, newest first and grouped by day, with a field that narrows it as you type.
  It is built into the app from `history.json`, like the start page, and lists the newest 1,000.
- **Clear History…**: Ctrl+Shift+Delete or the bar's Clear History… asks for a time (the last
  hour, 24 hours, 7 days, 4 weeks, or all time) and takes the pages visited in it out of Argo's
  history, and the tabs closed in it out of the archive, as the Mac's Delete browsing data does.
- **Rename Tab…**: the bar's Rename Tab… names the shown tab, and the sidebar shows that name in
  place of the page's title while the tab goes from page to page. Clearing the name brings the
  page's title back. The name is kept in `sidebar.json`, where the Mac keeps it.
- **New Live Folder…** (the bar) adds a pinned folder that fills itself: your pull requests and review
  requests from GitHub, merge requests from GitLab, issues from Jira or pull requests from Azure DevOps. It
  reads them every two minutes while the window is in front, signed in as you are in the space, with the Mac's
  own plugins (`resources/live-folder-plugins`), which can reach only the folder's own site. A tab closed there
  doesn't come back, and one whose request is merged or closed goes two minutes later. The ⋯ on its row has its
  filters, its projects and its sign-in. Installing other plugins isn't here yet, and a request you just opened
  or reviewed shows with the next read.
- **Agents in Argo** (Settings, or Agents… in the bar) lets AI agents on this PC, such as Claude Code and Cursor,
  work in your tabs through `argo-mcp.exe`. It is off until you turn it on, Argo asks before an agent does the first
  time (every time it connects, when a shell or runtime such as `node` or `cmd` started it, since any script could), a pill says what it is doing, and Ctrl+. takes over. They can tidy the sidebar too: move tabs and make folders. Agents never reach incognito or Stronghold windows, or
  Argo's own pages; running JavaScript and reading history are off until you allow them.
- **Air Traffic Control…** (Settings, Links, or the bar) chooses where links from other apps open: the
  most recent space, a space, or a Little Window, by routes you write and a default for the rest. The routes
  are the Mac's, in `settings.json`. An address typed in a new tab goes to the space its route names too.
- **Edit Theme Color…** in the bar gives the space any colour: from a pad of every hue, the Mac's
  presets, and a strength. The sidebar shows it as you choose, and `sidebar.json` keeps the theme the
  Mac's editor would make. A theme's second colour and grain show on the Mac only. Appearance keeps the
  space Light or Dark, with light text over a dark sidebar in its colour; on Automatic, which spaces start
  with, it goes dark while Windows shows apps dark.
- **Change Icon…** and **Use Site Icon**: the bar's Change Icon… gives the shown tab an emoji, a symbol
  or a picture of its own in place of its site's icon, on every page it goes to. It is drawn into a
  picture in the data folder's Favicons and named in `sidebar.json`, both as on the Mac, and it stays when
  the history is cleared. Use Site Icon takes it away.
- **Mute / Unmute Tab**: the bar's Mute / Unmute Tab silences the shown tab's page, and a
  crossed-out speaker shows on its row until it's pressed or the command runs again. The tab
  stays muted when it loads again and after Argo restarts, kept in `sidebar.json` as on the Mac.
- **Clear Cache and Refresh** and **Clear Cookies and Refresh** in the bar, as on the Mac: the
  first empties the engine's cache, the second the shown site's cookies, then the page loads again.
- **View Archive…** in the bar opens a page of the tabs you closed, newest first and grouped
  by day, with a field that narrows it; picking one opens it and takes it out of the archive, as
  the Mac's Library does. **Clear Archive** empties `archive.json`.
- **Back, forward, reload** in the sidebar, and Alt+Left, Alt+Right, Ctrl+R or F5. Reload turns
  into stop while a page loads, and Ctrl+. (the Mac's ⌘.) stops it too.
- **Find in page**: Ctrl+F opens a bar over the page's top right corner, as on the Mac. It finds
  while you type and counts the matches ("2/7"); Enter or F3 goes to the next, Shift+Enter or
  Shift+F3 to the one before (Ctrl+G and Ctrl+Shift+G too), and Esc closes it. Switching tabs
  keeps the bar and finds its text on the page now in front.
- **Zoom**: Ctrl+= (or Ctrl++) and Ctrl+- zoom in and out half a step at a time, as on the
  Mac, and Ctrl+0 goes back to actual size; Ctrl and the mouse wheel work too. The level is kept
  for the site, so its pages open at it again.
- **Downloads** go to your Downloads folder under a name no other file there has ("report
  (1).pdf"), and are listed at the sidebar's foot as on the Mac's downloads tray: the newest
  files, with how long ago they finished, and downloads still running with how far they are.
  A name opens its file, Show shows it in File Explorer, and the cross cancels a
  running download. Ctrl+J (or Ctrl+Shift+J, and the bar's View Downloads…) opens the list.
  Finished downloads are kept in `downloads.json`, as the Mac keeps them.
  Settings, Downloads picks another folder for the space's profile, or asks where to save each file.
- **Block lists** (Settings, Content blocking): Standard or Strict, or Advanced… to pick each of the Mac's
  lists, add one by its address, fetch them all again and write filters of your own.
- **Tabs from links**: Back in a tab a link opened returns to the tab it came from once the page has nothing
  behind it. Settings, Links can open background tabs right below the current one, and with the sidebar hidden
  a short notice says that a tab opened; a click on it shows the tab.
- **Starting and quitting**: Settings can start Argo on a new tab, ask before Argo quits (it always asks while files
  download), and keep Restore Last Closed Tab to the space you're in.
- **Shared favorites**: the bar's "Share Favorites across Spaces with the Same Profile" turns
  on the Mac's setting of that name. Every space on a profile then shows one list of
  favorites; turned off, each space keeps a copy of its own.
- **Pop-ups** open as tabs and keep their link to the page that opened them, so sign-in windows
  still work.
- **New tabs** open on a greeting over Argo's navy-to-Aegean glow. The page is built into the
  app, so a new tab sends nothing over the network.
- **Profile folder**: `%LOCALAPPDATA%\Argo`, with Chromium's profile (cookies, history, storage)
  in `Profile` and the log in `argo.log`. Set `ARGO_DATA_DIR` to use another folder, for example
  for a test copy that must not touch the real profile.
- **Sealed command line** in Release builds: Chromium's switches (a debugging port, another data
  folder) are ignored. The only argument read is a page to open: `argo.exe example.com`.
- **Sandbox**: Windows builds run Chromium's sandbox through CEF's `bootstrap.exe`,
  which is copied in as `argo.exe` and loads `argo.dll`. The sandboxed network service can only
  read a folder that grants Windows' app containers access, so on start Argo grants that on its own
  folder (as `icacls <folder> /grant *S-1-15-2-2:(OI)(CI)(RX)` would). Where it can't, the network
  service runs unsandboxed rather than no page loading. Configure with `-DUSE_SANDBOX=OFF` to get a
  plain `argo.exe` instead.

## Build on Windows

You need Windows 10 or 11 (x64), Visual Studio 2022 or newer with "Desktop development with C++",
and CMake 3.21 or newer.

```powershell
scripts\fetch-cef.ps1                          # once: the newest stable CEF into third_party\cef
cmake -S . -B build -A x64
cmake --build build --config Release
build\Release\argo.exe
```

`fetch-cef.ps1 -Version <cef_version>` pins a version. It checks the download's SHA-1 against
CEF's index. The default "minimal" download has Release files only; pass `-Type standard` for
Debug builds.

## Tests

The decisions in `src/core` need no CEF and no window, and every one has a test:

```sh
cmake -S . -B build-core -DARGO_CORE_ONLY=ON
cmake --build build-core
ctest --test-dir build-core
```

GitHub Actions (`.github/workflows/build.yml`) runs those tests on Linux, and builds the whole
browser on Windows. Then `scripts/check-website.ps1` copies the build to a new folder, as a
download would be, and opens example.com in it twice: typed into the address bar, and as an
argument. It fails unless both load (`ARGO_CHECK_FILE` makes Argo write the result and close). A screenshot and Argo's log are kept as the "website-check" artifact, and the build
as "argo-windows-x64", for 7 days.

## Linux, for development

```sh
scripts/fetch-cef.sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build && build/Release/argo
```

The icons use Windows' own icon font, so on Linux the buttons show plain text instead.

## Layout

| Folder | What it holds |
|---|---|
| `src/core` | Decisions with no window or engine: typed text to address or search, tab labels, the next tab after a close, the profile folder, the start page. Plain C++20. |
| `src/shell` | The CEF app: `main.cc` (start-up, profile, sandbox), `app.cc` (browser process), `browser_window.cc` (window, sidebar, tabs, page events). |
| `tests` | Tests for `src/core`. |
| `scripts` | `fetch-cef.ps1` and `fetch-cef.sh`. |
| `resources/win` | The Windows manifest: Windows 10 and 11, per-monitor DPI. |
| `resources/proof` | Argo Proof: the Mac's Harper engine and page scripts with its writing desk and instruction rules (`scripts/sync-proof-from-argo.sh` brings them over) and Windows' `bridge.js`. |

## Guesses in this version

These were chosen without asking. Each is marked `GUESS` in the code where it applies.

- The app is called Argo and keeps its data in `%LOCALAPPDATA%\Argo`. The name belongs to the
  Mac app's owner.
- The sidebar is a plain surface in the space's colours instead of the Mac's glass.
- Every pop-up a page opens becomes a tab, including small sign-in windows.
- The CEF version is the newest stable one when you fetch it, not a pinned one.

## Not yet

Code signing, importing passwords, previews of favorites, and page info. Translate, Cast and Chrome extensions need Chrome's own browser layer, which
CEF doesn't have. The Mac app's `ArgoCore` and its tests are the specification to port from.
