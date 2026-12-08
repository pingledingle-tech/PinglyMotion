<#
.SYNOPSIS
  Installs pinglyscript (the Pingly LSL/RLV Script Checker) on Windows for you or an AI agent, and optionally the
  AI agent kit (the MCP server pinglyscript_mcp.py, the test file schemas and the AI test standard).

.DESCRIPTION
  Downloads the PinglyMotion Windows zip from GitHub (the newest test build "latest" by default, or a real release),
  checks its SHA-256 against the list GitHub publishes next to it, and copies pinglyscript.exe with the four files it
  needs (Qt6Core.dll and three MinGW DLLs) into one folder. Nothing else of the program is installed, nothing runs
  as administrator, and the only change outside the folder is the user PATH when you ask for it with -AddToPath.

  Two ways to GitHub, as tools/get_pinglyscript.sh: GitHub's API (api.github.com) first, then the plain release
  download, so either is enough. The SHA-256 check is the same for both.

  Run it in PowerShell (Windows PowerShell 5.1 or PowerShell 7):
    powershell -ExecutionPolicy Bypass -File get_pinglyscript.ps1 -AddToPath -Kit

.PARAMETER Dir
  Where to install. Default: %LOCALAPPDATA%\PinglyMotion\pinglyscript

.PARAMETER Release
  Take the newest real release (v0.x.y) instead of the test build "latest".

.PARAMETER Tag
  Take this release, for example v0.4.0.

.PARAMETER FromZip
  Install from a PinglyMotion Windows zip you already downloaded (no download). Give -Sha256 to check it.

.PARAMETER Sha256
  With -FromZip: the SHA-256 the zip must have.

.PARAMETER AddToPath
  Add the folder to your user PATH, so "pinglyscript" works in every new terminal.

.PARAMETER Kit
  Also install the AI agent kit from the same commit (tools/agent in the PinglyMotion repository): pinglyscript_mcp.py,
  codes.json, schemas\*.json, AI_TEST_STANDARD.md and README.md. The MCP server needs Python 3.8 or newer.

.PARAMETER ShowMcpConfig
  Print the settings that connect the MCP server to Claude Desktop, Claude Code and Codex (nothing is written).

.NOTES
  Part of PinglyMotion (https://github.com/pingledingle-tech/PinglyMotion), tools/agent/README.md.
  Licensed under the GNU General Public License version 2 or later.
#>
[CmdletBinding()]
param(
  [string]$Dir = (Join-Path $env:LOCALAPPDATA 'PinglyMotion\pinglyscript'),
  [switch]$Release,
  [string]$Tag = '',
  [string]$FromZip = '',
  [string]$Sha256 = '',
  [switch]$AddToPath,
  [switch]$Kit,
  [switch]$ShowMcpConfig
)

Set-StrictMode -Version 3
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'      # Invoke-WebRequest is many times slower with the progress bar
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

$Repo = 'pingledingle-tech/PinglyMotion'
$Api = "https://api.github.com/repos/$Repo"
$Headers = @{ 'User-Agent' = 'pinglyscript-installer'; 'Accept' = 'application/vnd.github+json' }
$Needed = @('pinglyscript.exe', 'Qt6Core.dll', 'libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll')
$KitFiles = @('pinglyscript_mcp.py', 'codes.json', 'schemas/pinglytest.schema.json', 'schemas/pinglycrawl.schema.json', 'AI_TEST_STANDARD.md', 'README.md')

function Say([string]$text) { Write-Host $text }
function Fail([string]$text) { Write-Host "ERROR: $text" -ForegroundColor Red; exit 1 }

if ($Tag -and $Tag -notmatch '^v\d+\.\d+\.\d+(-beta\.\d+)?$') { Fail '-Tag must look like v0.4.0' }
if ($Tag) { $Release = $true }

$Work = Join-Path ([IO.Path]::GetTempPath()) ('pinglyscript-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $Work | Out-Null

try {
  $ZipPath = Join-Path $Work 'PinglyMotion-windows.zip'
  $Expected = ''
  $Commit = ''        # the commit (or tag) the kit files are taken from

  # ---- the sums file: "<sha256> *<file>" lines; latest-windows.txt also has "commit <sha>"
  function Read-Sums([string]$text, [string]$file) {
    foreach ($line in ($text -split "`r?`n")) {
      if ($line -match '^([0-9a-fA-F]{64}) [ *](\S+)$' -and $Matches[2] -eq $file) { return $Matches[1].ToLower() }
    }
    return ''
  }

  function Get-ViaApi {
    if ($Release) {
      if ($Tag) { $rel = @(Invoke-RestMethod -Uri "$Api/releases/tags/$Tag" -Headers $Headers) }
      else { $rel = @(Invoke-RestMethod -Uri "$Api/releases?per_page=30" -Headers $Headers) | Where-Object { $_.tag_name -match '^v\d+\.\d+\.\d+(-beta\.\d+)?$' } }
    } else {
      $rel = @(Invoke-RestMethod -Uri "$Api/releases/tags/latest" -Headers $Headers)
    }
    foreach ($r in $rel) {
      $zip = $r.assets | Where-Object { $_.name -match '^PinglyMotion-(latest|v[0-9a-z.\-]+)-windows\.zip$' } | Select-Object -First 1
      $sumsName = if ($Release) { 'SHA256SUMS' } else { 'latest-windows.txt' }
      $sums = $r.assets | Where-Object { $_.name -eq $sumsName } | Select-Object -First 1
      if ($zip -and $sums) {
        $raw = @{ 'User-Agent' = 'pinglyscript-installer'; 'Accept' = 'application/octet-stream' }
        $sumsText = [Text.Encoding]::UTF8.GetString((Invoke-WebRequest -Uri "$Api/releases/assets/$($sums.id)" -Headers $raw -UseBasicParsing).Content)
        Say "Downloading $($zip.name) ($([math]::Round($zip.size / 1MB)) MB) from release $($r.tag_name) ..."
        Invoke-WebRequest -Uri "$Api/releases/assets/$($zip.id)" -Headers $raw -OutFile $ZipPath -UseBasicParsing
        $script:Expected = Read-Sums $sumsText $zip.name
        $script:Commit = if ($Release) { $r.tag_name } elseif ($sumsText -match '(?m)^commit ([0-9a-f]{40})') { $Matches[1] } else { '' }
        return $true
      }
    }
    throw 'no Windows zip with a SHA-256 list found in the release'
  }

  function Get-Text([string]$url) {
    $content = (Invoke-WebRequest -Uri $url -UseBasicParsing -Headers @{ 'User-Agent' = 'pinglyscript-installer' }).Content
    if ($content -is [byte[]]) { return [Text.Encoding]::UTF8.GetString($content) }
    return [string]$content
  }

  function Get-Direct {
    if ($Release -and -not $Tag) { throw 'the direct download needs -Tag (GitHub''s release list is only in the API)' }
    $base = "https://github.com/$Repo/releases/download"
    if ($Release) {
      $file = "PinglyMotion-$Tag-windows.zip"
      $sumsText = Get-Text "$base/$Tag/SHA256SUMS"
      $url = "$base/$Tag/$file"
      $script:Commit = $Tag
    } else {
      $file = 'PinglyMotion-latest-windows.zip'
      $sumsText = Get-Text "$base/latest/latest-windows.txt"
      $url = "$base/latest/$file"
      $script:Commit = if ($sumsText -match '(?m)^commit ([0-9a-f]{40})') { $Matches[1] } else { '' }
    }
    Say "Downloading $file ..."
    Invoke-WebRequest -Uri $url -OutFile $ZipPath -UseBasicParsing -Headers @{ 'User-Agent' = 'pinglyscript-installer' }
    $script:Expected = Read-Sums $sumsText $file
  }

  if ($FromZip) {
    if (-not (Test-Path -LiteralPath $FromZip -PathType Leaf)) { Fail "-FromZip: no such file: $FromZip" }
    Copy-Item -LiteralPath $FromZip -Destination $ZipPath
    $Expected = $Sha256.ToLower()
    if (-not $Expected) { Say 'NOTE: no -Sha256 given, so the zip is not checked. Compare it with latest-windows.txt or SHA256SUMS yourself.' }
  } else {
    try { Get-ViaApi | Out-Null }
    catch {
      Say "  api.github.com: $($_.Exception.Message); trying the direct download"
      try { Get-Direct } catch { Fail "the download failed both ways: $($_.Exception.Message)" }
    }
    if (-not $Expected) { Fail 'the SHA-256 list does not name the zip, so it cannot be checked' }
  }

  if ($Expected) {
    $got = (Get-FileHash -LiteralPath $ZipPath -Algorithm SHA256).Hash.ToLower()
    if ($got -ne $Expected) { Fail "SHA-256 does not match (got $got, expected $Expected). Nothing was installed." }
    Say 'SHA-256 matches.'
  }

  # ---- unpack and copy only pinglyscript.exe and what it needs
  $Unpacked = Join-Path $Work 'zip'
  Expand-Archive -LiteralPath $ZipPath -DestinationPath $Unpacked
  $exe = Get-ChildItem -LiteralPath $Unpacked -Recurse -Filter 'pinglyscript.exe' | Select-Object -First 1
  if (-not $exe) { Fail 'the zip holds no pinglyscript.exe (an old build?)' }
  New-Item -ItemType Directory -Force -Path $Dir | Out-Null
  foreach ($name in $Needed) {
    $src = Join-Path $exe.DirectoryName $name
    if (-not (Test-Path -LiteralPath $src)) { Fail "the zip has no $name next to pinglyscript.exe" }
    Copy-Item -LiteralPath $src -Destination $Dir -Force
  }
  foreach ($extra in @('COPYING', 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'licenses')) {
    $src = Join-Path $exe.DirectoryName $extra
    if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src -Destination $Dir -Recurse -Force }
  }
  $Tool = Join-Path $Dir 'pinglyscript.exe'
  Say "Installed: $Tool"
  & $Tool --version
  if ($LASTEXITCODE -ne 0) { Fail 'pinglyscript.exe did not start (see the message above)' }

  # ---- the AI agent kit, from the same commit as the zip
  if ($Kit) {
    if (-not $Commit) { Fail '-Kit: the commit of this build is unknown (use the test build or -Tag)' }
    $kitDir = Join-Path $Dir 'agent'
    New-Item -ItemType Directory -Force -Path (Join-Path $kitDir 'schemas') | Out-Null
    foreach ($f in $KitFiles) {
      $target = Join-Path $kitDir ($f -replace '/', '\')
      $raw = @{ 'User-Agent' = 'pinglyscript-installer'; 'Accept' = 'application/vnd.github.raw' }
      try { Invoke-WebRequest -Uri "$Api/contents/tools/agent/$($f)?ref=$Commit" -Headers $raw -OutFile $target -UseBasicParsing }
      catch {
        try { Invoke-WebRequest -Uri "https://raw.githubusercontent.com/$Repo/$Commit/tools/agent/$f" -OutFile $target -UseBasicParsing -Headers @{ 'User-Agent' = 'pinglyscript-installer' } }
        catch { Fail "-Kit: tools/agent/$f is not in $Commit (builds before the kit existed have none): $($_.Exception.Message)" }
      }
    }
    Say "AI agent kit (from $Commit): $kitDir"
    $py = Get-Command python -ErrorAction SilentlyContinue
    if (-not $py) { $py = Get-Command py -ErrorAction SilentlyContinue }
    if ($py) { & $py.Source (Join-Path $kitDir 'pinglyscript_mcp.py') --self-test --root $kitDir }
    else { Say 'NOTE: Python was not found. The MCP server needs Python 3.8 or newer (https://www.python.org/downloads/windows/).' }
  }

  # ---- the user PATH
  if ($AddToPath) {
    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    $parts = @($userPath -split ';' | Where-Object { $_ })
    if ($parts -notcontains $Dir) {
      [Environment]::SetEnvironmentVariable('Path', (($parts + $Dir) -join ';'), 'User')
      Say "Added to your user PATH: $Dir (open a new terminal to use it)"
    } else {
      Say "Already in your user PATH: $Dir"
    }
  }

  if ($ShowMcpConfig) {
    $server = Join-Path (Join-Path $Dir 'agent') 'pinglyscript_mcp.py'
    $json = @{ mcpServers = @{ pinglyscript = @{ command = 'python'; args = @($server, '--root', 'C:\path\to\scripts') } } } | ConvertTo-Json -Depth 5
    Say ''
    Say 'Claude Desktop: add this to %APPDATA%\Claude\claude_desktop_config.json (change C:\path\to\scripts to your scripts folder):'
    Say $json
    Say ''
    Say 'Claude Code (in the project folder):'
    Say "  claude mcp add pinglyscript -- python `"$server`" --root ."
    Say ''
    Say 'Codex (%USERPROFILE%\.codex\config.toml):'
    Say '  [mcp_servers.pinglyscript]'
    Say '  command = "python"'
    Say ("  args = ['{0}', '--root', 'C:\path\to\scripts']" -f $server)
  }

  Say ''
  Say 'A pass from pinglyscript is a result in the sandbox, not in Second Life. Rules for AI agents: agent\AI_TEST_STANDARD.md'
}
finally {
  Remove-Item -LiteralPath $Work -Recurse -Force -ErrorAction SilentlyContinue
}
