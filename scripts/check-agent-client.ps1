# An agent for the website check "agents": it finds the pipe in Argo's log, starts argo-mcp.exe as an agent does and
# works in Argo's tabs over it. A line for each step, "ok ..." or "FAILED ...", goes to -Out.
#
#   scripts/check-agent-client.ps1 -Bridge argo-mcp.exe -Log <data folder>\argo.log -Page http://127.0.0.1:1234/agent -Out out.txt
#   -TakeOver: allowed already, it clicks in its tab until the person takes over with Ctrl+. and the bridge ends.
param([string]$Bridge, [string]$Log, [string]$Page, [string]$Out, [switch]$TakeOver)
$ErrorActionPreference = "Stop"
$script:next = 0

function Say($text) { [System.IO.File]::AppendAllText($Out, "$text`r`n") }
function Step($name, $good, $seen) { Say "$(if ($good) { "ok" } else { "FAILED" }) $name$(if (-not $good) { ": $("$seen" -replace '\s+', ' ')" })" }

function Send($message) { $script:agent.StandardInput.WriteLine(($message | ConvertTo-Json -Depth 12 -Compress)); $script:agent.StandardInput.Flush() }

# The answer to a request, its notifications passed over.
function Ask($method, $params) {
  $id = ++$script:next
  Send @{ jsonrpc = "2.0"; id = $id; method = $method; params = $params }
  while ($true) {
    $read = $script:agent.StandardOutput.ReadLineAsync()
    if (-not $read.Wait(40000)) { throw "no answer to $method" }
    if ($null -eq $read.Result) { throw "the bridge closed: $($script:agent.StandardError.ReadToEnd())" }
    $answer = $read.Result | ConvertFrom-Json
    if ($answer.id -eq $id) { return $answer }
  }
}

function Tool($name, $arguments) { return (Ask "tools/call" @{ name = $name; arguments = $arguments }).result }
function Words($result) { return ($result.content | Where-Object { $_.type -eq "text" } | ForEach-Object { $_.text }) -join "`n" }

try {
  $pipe = $null
  $until = (Get-Date).AddSeconds(60)
  while (-not $pipe -and (Get-Date) -lt $until) {
    Start-Sleep -Milliseconds 500
    if (Test-Path $Log) {
      $found = Select-String -Path $Log -Pattern "check: agents: listening on (argo-mcp-[0-9a-f]{16})" -ErrorAction SilentlyContinue | Select-Object -Last 1
      if ($found) { $pipe = $found.Matches[0].Groups[1].Value }
    }
  }
  if (-not $pipe) { throw "Argo isn't listening" }
  $start = New-Object System.Diagnostics.ProcessStartInfo $Bridge, $pipe
  $start.UseShellExecute = $false
  $start.CreateNoWindow = $true
  $start.RedirectStandardInput = $start.RedirectStandardOutput = $start.RedirectStandardError = $true
  $start.StandardOutputEncoding = [System.Text.Encoding]::UTF8
  $script:agent = [System.Diagnostics.Process]::Start($start)
  $hello = Ask "initialize" @{ protocolVersion = "2025-06-18"; capabilities = @{}; clientInfo = @{ name = "check-agent"; version = "1" } }
  Step "initialize" ($hello.result.serverInfo.name) ($hello | ConvertTo-Json -Depth 6 -Compress)
  Send @{ jsonrpc = "2.0"; method = "notifications/initialized" }
  if ($TakeOver) {
    do { Start-Sleep 1; $opened = Tool "tab_open" @{ url = $Page } } while ($opened.isError -and ++$i -lt 20)
    $tab = (Words $opened | ConvertFrom-Json).tabId
    for ($i = 0; $i -lt 40 -and -not $script:agent.HasExited; $i++) {
      try { $null = Tool "page_click" @{ tabId = $tab; selector = "textarea" } } catch { break }
      Start-Sleep 1
    }
    Step "taken over, the bridge ends" ($script:agent.WaitForExit(5000)) "it still runs"
    Say "done"
    exit
  }
  $tools = (Ask "tools/list" @{}).result.tools | ForEach-Object { $_.name }
  Step "tools" ($tools -contains "tab_open" -and $tools -contains "page_click" -and $tools -notcontains "page_upload") ($tools -join " ")

  # The first call asks the person; the check's keys allow it.
  $first = Tool "tabs_list" @{}
  Step "asks first" ($first.isError -and (Words $first) -match "asking the user") (Words $first)
  $until = (Get-Date).AddSeconds(60)
  do { Start-Sleep 1; $listed = Tool "tabs_list" @{} } while ($listed.isError -and (Get-Date) -lt $until)
  Step "allowed, lists the tabs" (-not $listed.isError -and (Words $listed) -match "example\.com") (Words $listed)

  # A tab of its own, behind the person's.
  $opened = Tool "tab_open" @{ url = $Page }
  Step "opens a tab" (-not $opened.isError) (Words $opened)
  $tab = (Words $opened | ConvertFrom-Json).tabId
  $wait = Tool "page_wait" @{ tabId = $tab; selector = "textarea"; state = "visible" }
  Step "waits for the page" (-not $wait.isError) (Words $wait)
  $snapshot = Words (Tool "page_snapshot" @{ tabId = $tab })
  Step "reads the page" ($snapshot -match "Notes") $snapshot
  $typed = Tool "page_type" @{ tabId = $tab; selector = "textarea"; text = "Fair winds" }
  Step "types" (-not $typed.isError) (Words $typed)
  $text = Words (Tool "page_read" @{ tabId = $tab })
  Step "the page has what it typed" ($text -match "Fair winds") $text
  # Its keys are the page's: Ctrl+W must not close the person's tab, nor this one.
  $null = Tool "page_press" @{ tabId = $tab; key = "w"; modifiers = "Control" }
  Start-Sleep 1
  $listed = Words (Tool "tabs_list" @{})
  Step "its Ctrl+W closes nothing" ($listed -match "example\.com" -and $listed -match [regex]::Escape($tab)) $listed
  $picture = Tool "page_screenshot" @{ tabId = $tab }
  $image = $picture.content | Where-Object { $_.type -eq "image" } | Select-Object -First 1
  Step "takes a picture of a tab behind" ($image -and $image.data.Length -gt 1000) (Words $picture)
  $off = Tool "page_evaluate" @{ tabId = $tab; expression = "1" }
  Step "runs no JavaScript until that is on" ($off.isError) (Words $off)
  # Tidying the sidebar: into a folder it makes, then back to Today.
  $folder = Tool "folder_create" @{ name = "Voyage"; tabIds = @($tab) }
  Step "makes a folder" (-not $folder.isError) (Words $folder)
  $listed = Words (Tool "tabs_list" @{})
  Step "with its tab in it" ($listed -match "Voyage") $listed
  $moved = Tool "tab_move" @{ tabId = $tab; section = "today" }
  Step "moves it back" (-not $moved.isError -and (Words $moved) -match "today") (Words $moved)
  $shown = Tool "tab_show" @{ tabId = $tab }
  Step "shows its tab" (-not $shown.isError) (Words $shown)
  $clicked = Tool "page_click" @{ tabId = $tab; selector = "textarea" }
  Step "clicks in it" (-not $clicked.isError) (Words $clicked)
  $closed = Tool "tab_close" @{ tabId = $tab }
  Step "closes its tab" (-not $closed.isError) (Words $closed)
  Start-Sleep 1
  $listed = Words (Tool "tabs_list" @{})
  Step "the person's tab stays" ($listed -match "example\.com" -and $listed -notmatch [regex]::Escape($tab)) $listed
  # The agent is done: the bridge ends by itself.
  $script:agent.StandardInput.Close()
  Step "the bridge ends" ($script:agent.WaitForExit(10000)) "it still runs"
  Say "done"
} catch {
  Say "FAILED $_"
} finally {
  if ($script:agent -and -not $script:agent.HasExited) { $script:agent.Kill() }
}
