<#
.SYNOPSIS
    SimCity 3000 dev build: LAN auto-updater (copy of TD5RE's td5re_update.ps1, adapted).

.DESCRIPTION
    Downloads manifest.json from the mini-server, compares the SHA-256 of every file already in this folder and
    downloads ONLY what is missing or changed. Safe to run as often as you like. Close the game first: a running
    game locks its DLLs.

    Never overwritten (manifest "seed" entries, downloaded only when missing): the game's own preferences
    (Apps\SC3.cfg, Apps\SC3Net.cfg) and Apps\SC3U.ini. Your saved cities are not in the manifest and are never touched.

    -Prune also deletes files under mods\netmod\ that the server no longer has (road packages that were removed).

    Third-party mods (2026-12-02, agrilan): game files that a known third-party mod patched on this PC are left alone
    (see $KnownMods below: their backup files, or the exact hash their installer writes). Each one is logged to the
    console and to sc3_update.log. A file is kept only when their change sits on exactly the server's current copy, so
    nothing of ours is lost; if the server has a newer copy, ours is downloaded and the player is told to re-run that
    mod's installer. Files outside the table (our mods, the loader, these scripts) are never kept.

    The updater updates itself first: when the server has a newer sc3_update.ps1 it downloads that, then runs it,
    so a new known-mods table applies in the same run (-NoSelfUpdate skips this).

    -DryRun prints what would be downloaded and kept, and writes nothing (no download, log, shortcut or exe patch).

.USAGE
    Double-click update.bat, or:
        powershell -ExecutionPolicy Bypass -File sc3_update.ps1 [-BaseUrl http://192.168.68.112:8088/simcity] [-Prune]
#>
[CmdletBinding()]
param(
    [string[]]$BaseUrl,
    [string]$InstallRoot = $PSScriptRoot,
    [switch]$Prune,
    [switch]$NoSelfUpdate,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
$ProgressPreference    = 'SilentlyContinue'

if (-not $InstallRoot) { $InstallRoot = (Get-Location).Path }
if (-not $BaseUrl -or $BaseUrl.Count -eq 0) {
    # the .local name on a flat LAN; the Pi's static IP when mDNS cannot cross a second router
    $BaseUrl = @('http://mariano-server.local:8088/simcity', 'http://192.168.68.112:8088/simcity')
}
$BaseUrl = @($BaseUrl | ForEach-Object { $_.TrimEnd('/') })

function Url-For([string]$rel) {
    $enc = ($rel -split '/' | ForEach-Object { [uri]::EscapeDataString($_) }) -join '/'
    return "$script:ResolvedBase/$enc"
}

# .NET SHA-256: some Windows PowerShell 5.1 installs lack Get-FileHash (seen on the TD5RE machines)
function Get-Sha256Hex([string]$full) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $fs = [System.IO.File]::OpenRead($full)
        try { $bytes = $sha.ComputeHash($fs) } finally { $fs.Dispose() }
    } finally { $sha.Dispose() }
    -join ($bytes | ForEach-Object { $_.ToString('x2') })
}

# --- known third-party mods: game files they patch, left alone by this updater (agrilan 2026-12-02) ----------------
# One entry per mod: Name, Backup (the suffix their installer gives the untouched copy beside each file it patches) and
# Files (manifest path -> @(SHA-256 their installer writes, SHA-256 of the file it was written on = the LAN copy of
# 2026-12-02b)). A local file that differs from the server's is KEPT only when it is theirs AND sits on exactly the
# server's current copy, so nothing of ours is lost:
#   <file><Backup> exists and that backup's hash = the server's hash, or
#   no backup, the file's hash = their result and the server's hash = the base it was made on.
# If the server's copy changed since they patched (e.g. a new Apps\Sys\SYS.PAK of ours), ours is downloaded, their backup
# is refreshed with it (their installer writes a backup only when none exists, AgriculturalZone.ps1 line 104, so a
# re-run would otherwise keep the old one: their uninstall would restore an old file and the next update would replace
# the file again), and the player is told to re-run their installer. Files outside this table are never kept.
$KnownMods = @(
    @{
        Name   = 'Agricultural Zone v1.0 (Neil_Fairbanks, Simtropolis)'
        Backup = '.agrizone_backup'      # AgriculturalZone.ps1: $Tag; its -Uninstall copies the backups back and deletes them
        Files  = @{
            'Apps/SIMRCI.DLL'                             = @('625b450beacbf52302316e80448d5c8be60ca6002d8ade890b707b2219dfce41', '41378d72f09f89980b19e210787225950e7f6f477928f62d960ce1f811395f53')
            'Apps/SIMUTIL.DLL'                            = @('aeba953a0e808a5ccb1f3ff660316e58070380a5d1bbc134136aa34f800ba26d', 'ab99cc46a8038e3f0b7504e0d2565eb6d3545a6783ce2e22efbbcf45456dfc56')
            'Apps/SIMECO.DLL'                             = @('4bd4c0759c906fe5ce7b695bce2415a988334290d5cb69906aae16b8fb24d6d0', '577ddf14c1c7d523dbb2c10798d8dc34df64007c0032866bb6a8951ff98bc113')
            'Apps/Sys/SYS.PAK'                            = @('dbf66b9d7b373c810111b4f68740987a07f625d5a16e6842105e8b348922814a', 'bb4e31261926b81cb70ac6bb8f5e66b6d53480eb4cfe540e3960e7dd3003a559')
            'Apps/Res/Dirt/PALETTE/PALBASIC.BMP'          = @('ea86e14ef97f85a3bd13f728c2f7f165693285dc619c2bda53e44f734a32903b', '11219760b8dc5f0098206cf0a7eba02dbc8fd8a5ad586deed9f9a591f46e8472')
            'Apps/Res/Text/DUTCH/SC3StringsGUI.IXF'       = @('56cc85995571d0548740187c780d70a86497b152200b0202ac29f3f3ff4cd95a', '3f368c89b09c05d350da6c5a10ea0e2d5ad7c2966459fdce5ab535733f324521')
            'Apps/Res/Text/DUTCH/SC3StringsQuery.IXF'     = @('8d65c9fb47c34abd67b2ae6c99f77721a36bf110bf783f58379bdec5049e140f', '273982c979bee94ed4d069d462cf7cc4aefb05c8b3d4826a33683d699e83bb9b')
            'Apps/Res/Text/English-UK/SC3StringsGUI.IXF'  = @('9321789345e258ba782457ff7a687f677c0c41a0fd4a06f0d40c53c2a2159126', '0b6a5c1c117a5bacd22f28e93951f30a0004bcc0d1d0fbf9af0f339b32f1dc43')
            'Apps/Res/Text/English-UK/SC3StringsQuery.IXF'= @('eb2450c0859d880f81f761274d56f92ac220c8d18edd99c672aa3642fab9d3ba', 'ea34f1c0c3096c5f328b3a05e13fd084402ac9b9ca3aa02f8e7fed7ed6c1b6eb')
            'Apps/Res/Text/ENGLISH/SC3StringsGUI.IXF'     = @('11b41915f68c44ac28340af9c1ef535c65baeb834da5c91fd289fde4c3be26c9', 'b7dd2674c7b58dd50d40c6e3ed6017e44848f88f479e1ab19b7a31595933cbbf')
            'Apps/Res/Text/ENGLISH/SC3StringsQuery.IXF'   = @('522e7301da49b8f3d06cd200b4e0af99be670a1cf4a68a4990fcd35775841748', 'ecaf040ef9b8fa4342a30483631c15558d383d1a3e763b122a9aa4639984b21e')
            'Apps/Res/Text/FRENCH/SC3StringsGUI.IXF'      = @('6223668f3f5cc882c7c9e40e3bf2b9dbf8855122c74072cc21490f1d856dd40f', 'a2f1f72a1f7053060fd286fa40475182fd0ae2d1e3f96a01ab5f7909480104a8')
            'Apps/Res/Text/FRENCH/SC3StringsQuery.IXF'    = @('5c76597daa716aa1ed91e16406fef45808f3b9f16cd1ed4d774e1f7b634a25e7', '13c69483e1837fafba1afb52af54e94b7507e211fcfc42f715a38e58d69c4997')
            'Apps/Res/Text/GERMAN/SC3StringsGUI.IXF'      = @('6f87392f5025b039f2e4d251126bc15d826072390e1886fff60251c532b1dbf3', 'f606bc1c37a1cc5e72f6e944ee2e78b08603f2be82a3cece7d3b543cbef50433')
            'Apps/Res/Text/GERMAN/SC3StringsQuery.IXF'    = @('1f19674f831b1d631520c8756ae7efc1c3f9b5e8061399959382d2e1b2c9fd98', '0977a2158c8f353f05b82d64a6c88656ad682493b54a7476fe2a1a02ef4a9c49')
            'Apps/Res/Text/ITALIAN/SC3StringsGUI.IXF'     = @('3f332f3545f75220a442aaeba641e62c159a633b35aaecf7ee1e4f979e91d61d', 'fa78aed27ae515866e92b487c71afca0d5517b8dfb7c9f3269daaabb7c574a72')
            'Apps/Res/Text/ITALIAN/SC3StringsQuery.IXF'   = @('9a59353cd8ea4c0f73923243aeb68ee6d3f26bbd676541153ce99e0048b5d9ab', '25177dbc370551929901df09e7db278f4ea08619451b35a8c05149bd67ca3c3c')
            'Apps/Res/Text/SWEDISH/SC3StringsGUI.IXF'     = @('d835d04831b21b6ee1568ec220473874d8998c5faf813a3d2f6e7a839e04a93a', '176c10523693334899496c776db59469bedc605030f86fa3ada9ce594981ef9d')
            'Apps/Res/Text/SWEDISH/SC3StringsQuery.IXF'   = @('978062305de100aa539522e9bd5dcbb12680bbffd8d10f4e4f960bab0ba2d0cb', 'd4a9d555a7b73ddd021779d3a8452aa094a8d78d5da0036a3daae1cf4e5dedbb')
        }
    }
)

$script:LogPath = Join-Path $InstallRoot 'sc3_update.log'
function Write-UpdateLog([string]$msg) {
    if ($DryRun) { return }
    try { Add-Content -LiteralPath $script:LogPath -Value ("{0}  {1}" -f (Get-Date -Format 's'), $msg) -Encoding UTF8 } catch { }
}

# Which known mod changed this file, and whether keeping it loses nothing of ours.
# Returns $null (not a known mod's file) or @{ Name; How; Keep }.
function Get-ThirdPartyOwner([string]$relPath, [string]$local, [string]$localHash, [string]$serverHash) {
    foreach ($m in $KnownMods) {
        $key = $null
        foreach ($k in $m.Files.Keys) { if ($k -ieq $relPath) { $key = $k; break } }
        if (-not $key) { continue }
        $patched = $m.Files[$key][0]; $base = $m.Files[$key][1]
        $bak = $local + $m.Backup
        if (Test-Path -LiteralPath $bak) {
            $bakHash = Get-Sha256Hex $bak
            return @{ Name = $m.Name; How = ('backup {0}{1}' -f (Split-Path -Leaf $local), $m.Backup); Keep = ($bakHash -ieq $serverHash); Backup = $bak }
        }
        if (-not $localHash) { $localHash = Get-Sha256Hex $local }
        if ($localHash -ieq $patched) {
            return @{ Name = $m.Name; How = 'their patched file, by hash'; Keep = ($base -ieq $serverHash); Backup = $null }
        }
    }
    return $null
}

Write-Host ""
Write-Host "SimCity 3000 dev build updater" -ForegroundColor Cyan
Write-Host ("  servers: {0}" -f ($BaseUrl -join ', '))
Write-Host "  target : $InstallRoot"

# only a game started from THIS install locks its files (agrilan 2026-12-02: was any SC3U on the PC). A process whose
# path cannot be read counts as this install's.
$rootFull = [System.IO.Path]::GetFullPath($InstallRoot).TrimEnd('\') + '\'
$running = @(Get-Process -Name 'SC3U', 'SC3U_mods' -ErrorAction SilentlyContinue | Where-Object {
    -not $_.Path -or $_.Path.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase) })
if ($running.Count -gt 0) {
    Write-Host "ERROR: SimCity 3000 is running. Close it and run the update again." -ForegroundColor Red
    exit 1
}

# --- 1. manifest -------------------------------------------------------------------------------------------------
$script:ResolvedBase = $null
$manifest = $null
$tmpManifest = Join-Path ([System.IO.Path]::GetTempPath()) ("sc3_manifest_" + [guid]::NewGuid().ToString("N") + ".json")
foreach ($base in $BaseUrl) {
    try {
        Invoke-WebRequest -Uri "$base/manifest.json" -OutFile $tmpManifest -UseBasicParsing -TimeoutSec 30
        $candidate = (Get-Content -LiteralPath $tmpManifest -Raw -Encoding UTF8) | ConvertFrom-Json
        if (@($candidate.files).Count -ge 1 -and $candidate.files[0].path) {
            $script:ResolvedBase = $base
            $manifest = $candidate
            Write-Host ("  server : {0}" -f $base) -ForegroundColor Green
            break
        }
        Write-Host ("  ! {0}/manifest.json is not a valid manifest, trying next ..." -f $base) -ForegroundColor DarkYellow
    } catch {
        Write-Host ("  ! {0} unreachable ({1}), trying next ..." -f $base, $_.Exception.Message) -ForegroundColor DarkYellow
    }
}
if (Test-Path -LiteralPath $tmpManifest) { Remove-Item -LiteralPath $tmpManifest -Force -ErrorAction SilentlyContinue }
if (-not $manifest) {
    Write-Host "ERROR: no server answered with a manifest. Tried:" -ForegroundColor Red
    foreach ($base in $BaseUrl) { Write-Host "       $base/manifest.json" -ForegroundColor Red }
    exit 1
}
$files = @($manifest.files)
Write-Host ("  build  : {0} ({1} files, generated {2})" -f $manifest.label, $files.Count, $manifest.generated)

# --- 1b. self-update: a newer sc3_update.ps1 on the server is fetched and run first (agrilan 2026-12-02), so a change to
# $KnownMods protects third-party files in the same run. Only when this script is the install's own copy.
$selfEntry = $files | Where-Object { $_.path -ieq 'sc3_update.ps1' } | Select-Object -First 1
$selfPath = $PSCommandPath
if (-not $NoSelfUpdate -and -not $DryRun -and $selfEntry -and $selfPath -and
    ([System.IO.Path]::GetFullPath($selfPath) -ieq [System.IO.Path]::GetFullPath((Join-Path $InstallRoot 'sc3_update.ps1'))) -and
    ((Get-Sha256Hex $selfPath) -ine $selfEntry.sha256)) {
    $tmpSelf = "$selfPath.dl_tmp"
    $selfUpdated = $false
    try {
        Invoke-WebRequest -Uri (Url-For $selfEntry.path) -OutFile $tmpSelf -UseBasicParsing -TimeoutSec 120
        if ((Get-Sha256Hex $tmpSelf) -ine $selfEntry.sha256) { throw 'hash mismatch after download' }
        Move-Item -LiteralPath $tmpSelf -Destination $selfPath -Force
        $selfUpdated = $true
    } catch {
        Remove-Item -LiteralPath $tmpSelf -Force -ErrorAction SilentlyContinue
        Write-Host "      ! could not update the updater ($($_.Exception.Message)); going on with this copy" -ForegroundColor DarkYellow
    }
    if ($selfUpdated) {
        Write-Host "  updater: a newer sc3_update.ps1 was downloaded, running it now" -ForegroundColor Green
        Write-UpdateLog "self-update: sc3_update.ps1 replaced by the server's copy, re-running"
        & $selfPath -BaseUrl $script:ResolvedBase -InstallRoot $InstallRoot -Prune:$Prune -NoSelfUpdate
        exit $LASTEXITCODE
    }
}

# --- 2. what to download ------------------------------------------------------------------------------------------
$toGet = New-Object System.Collections.Generic.List[object]
$upToDate = 0
$kept = 0
$redo = New-Object System.Collections.Generic.HashSet[string]
$refreshBak = @{}   # manifest path -> a third-party backup to refresh with the server's copy after the download
foreach ($f in $files) {
    $local = Join-Path $InstallRoot ($f.path -replace '/', '\')
    $need = $true
    $isKept = $false
    if (Test-Path -LiteralPath $local) {
        if ($f.seed) { $need = $false }
        else {
            $localHash = $null
            if ((Get-Item -LiteralPath $local).Length -eq [int64]$f.size) {
                $localHash = Get-Sha256Hex $local
                if ($localHash -ieq $f.sha256) { $need = $false }
            }
            # a game file a known third-party mod patched on top of exactly the server's copy: keep it
            if ($need) {
                $owner = Get-ThirdPartyOwner $f.path $local $localHash $f.sha256
                $tag = $(if ($f.own) { 'ours' } else { 'game file' })
                if ($owner -and $owner.Keep) {
                    $need = $false
                    $isKept = $true
                    $kept++
                    Write-Host ("  = kept {0}: changed by {1} ({2})" -f $f.path, $owner.Name, $owner.How) -ForegroundColor DarkCyan
                    Write-UpdateLog ("kept {0} ({1}): changed by {2} ({3}) on the server's copy {4}" -f $f.path, $tag, $owner.Name, $owner.How, $f.sha256)
                } elseif ($owner) {
                    [void]$redo.Add($owner.Name)
                    if ($owner.Backup) { $refreshBak[$f.path] = $owner.Backup }
                    Write-Host ("  ! {0}: changed by {1}, but the server has a newer copy: updating it (re-run that mod's installer after this update)" -f $f.path, $owner.Name) -ForegroundColor DarkYellow
                    Write-UpdateLog ("replaced {0} ({1}): changed by {2} ({3}) on an older copy; server sha256 {4}; re-run its installer" -f $f.path, $tag, $owner.Name, $owner.How, $f.sha256)
                }
            }
        }
    }
    if ($need) { $toGet.Add($f) } elseif (-not $isKept) { $upToDate++ }
}
$mb = ($toGet | Measure-Object -Property size -Sum).Sum / 1MB
Write-Host ("  up to date: {0}   to download: {1} ({2:N1} MB)   kept (third-party mods): {3}" -f $upToDate, $toGet.Count, $mb, $kept) -ForegroundColor Green
if ($kept -gt 0) {
    Write-Host "  The kept files belong to a third-party mod installed on this PC. Uninstall that mod first if you want the" -ForegroundColor DarkCyan
    Write-Host "  server's copies (its uninstaller restores the originals), then run the update again." -ForegroundColor DarkCyan
}
if ($DryRun) {
    foreach ($f in $toGet) { Write-Host ("  would download {0}{1}" -f $f.path, $(if ($f.own) { '  (ours)' } else { '' })) }
    foreach ($n in $redo) { Write-Host ("Re-run the installer of {0}: this update would replace files it had patched." -f $n) -ForegroundColor DarkYellow }
    Write-Host ("Dry run: nothing written. would download {0}, up to date {1}, kept (third-party mods) {2}." -f $toGet.Count, $upToDate, $kept) -ForegroundColor Cyan
    exit 0
}

# --- 3. download ------------------------------------------------------------------------------------------------
$done = 0; $failed = 0; $i = 0
foreach ($f in $toGet) {
    $i++
    $local = Join-Path $InstallRoot ($f.path -replace '/', '\')
    $dir = Split-Path -Parent $local
    if ($dir -and -not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
    $tmp = "$local.dl_tmp"
    Write-Host ("  [{0}/{1}] {2}" -f $i, $toGet.Count, $f.path)
    try {
        Invoke-WebRequest -Uri (Url-For $f.path) -OutFile $tmp -UseBasicParsing -TimeoutSec 600
        if ((Get-Sha256Hex $tmp) -ine $f.sha256) {
            Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue
            Write-Host "      ! hash mismatch after download, skipped" -ForegroundColor Red
            $failed++
            continue
        }
        Move-Item -LiteralPath $tmp -Destination $local -Force
        $done++
        if ($refreshBak.ContainsKey($f.path)) {
            Copy-Item -LiteralPath $local -Destination $refreshBak[$f.path] -Force
            Write-Host ("      their backup {0} now holds this copy" -f (Split-Path -Leaf $refreshBak[$f.path])) -ForegroundColor DarkYellow
            Write-UpdateLog ("refreshed {0} with the server's {1}" -f $refreshBak[$f.path], $f.path)
        }
    } catch {
        Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue
        Write-Host "      ! download failed: $($_.Exception.Message)" -ForegroundColor Red
        $failed++
    }
}

# --- 4. optional prune: only mods\netmod (package files), never Apps or Cities ----------------------------------
$pruned = 0
if ($Prune) {
    $keep = New-Object System.Collections.Generic.HashSet[string]
    foreach ($f in $files) { [void]$keep.Add((Join-Path $InstallRoot ($f.path -replace '/', '\')).ToLower()) }
    $netmod = Join-Path $InstallRoot 'mods\netmod'
    if (Test-Path -LiteralPath $netmod) {
        Get-ChildItem -LiteralPath $netmod -Recurse -File | ForEach-Object {
            if (-not $keep.Contains($_.FullName.ToLower())) {
                Remove-Item -LiteralPath $_.FullName -Force
                Write-Host ("  - pruned {0}" -f $_.FullName.Substring($InstallRoot.Length + 1)) -ForegroundColor DarkYellow
                $pruned++
            }
        }
    }
}

# --- 5. the launcher: a shortcut to THIS PC's Apps\SC3U.exe (owner 2026-10-26) ------------------------------------
# A .lnk stores absolute paths, so it is made here rather than shipped. Old launch files are removed only when they are
# ours: the root SC3U.exe only if it is byte-identical to Apps\SC3U.exe (it cannot run from the root: no game DLLs
# there), the old .bat only if it is the one-line starter we shipped, and the retired Apps\mods_launch.exe.
$appsExe = Join-Path $InstallRoot 'Apps\SC3U.exe'
$lnkPath = Join-Path $InstallRoot 'SimCity 3000 (mods).lnk'
if (Test-Path -LiteralPath $appsExe) {
    try {
        $shell = New-Object -ComObject WScript.Shell
        $lnk = $shell.CreateShortcut($lnkPath)
        $lnk.TargetPath = $appsExe
        $lnk.WorkingDirectory = Join-Path $InstallRoot 'Apps'
        $ico = Join-Path $InstallRoot 'icon.ico'
        $lnk.IconLocation = $(if (Test-Path -LiteralPath $ico) { "$ico,0" } else { "$appsExe,0" })
        $lnk.Description = 'SimCity 3000 Unlimited with the sc3mods'
        $lnk.Save()
        Write-Host "  + shortcut 'SimCity 3000 (mods)' -> Apps\SC3U.exe" -ForegroundColor Green
    } catch {
        Write-Host "      ! could not create the shortcut: $($_.Exception.Message)" -ForegroundColor Red
    }
    $rootExe = Join-Path $InstallRoot 'SC3U.exe'
    if ((Test-Path -LiteralPath $rootExe) -and
        (Get-FileHash -LiteralPath $rootExe -Algorithm SHA256).Hash -eq (Get-FileHash -LiteralPath $appsExe -Algorithm SHA256).Hash) {
        try { Remove-Item -LiteralPath $rootExe -Force; Write-Host "  - removed the root SC3U.exe (start the game with the shortcut)" -ForegroundColor DarkYellow }
        catch { Write-Host "      ! could not remove the root SC3U.exe: $($_.Exception.Message)" -ForegroundColor Red }
    }
    $oldBat = Join-Path $InstallRoot 'Jugar SimCity (mods).bat'
    if (Test-Path -LiteralPath $oldBat) {
        $txt = (Get-Content -LiteralPath $oldBat -Raw)
        if ($txt -match '^@echo off\s+start "" /D "%~dp0Apps" "%~dp0Apps\\(SC3U|mods_launch)\.exe"\s*$') {
            Remove-Item -LiteralPath $oldBat -Force
            Write-Host "  - removed the old 'Jugar SimCity (mods).bat'" -ForegroundColor DarkYellow
        }
    }
    $oldLaunch = Join-Path $InstallRoot 'Apps\mods_launch.exe'
    if (Test-Path -LiteralPath $oldLaunch) {
        try { Remove-Item -LiteralPath $oldLaunch -Force; Write-Host "  - removed the retired Apps\mods_launch.exe" -ForegroundColor DarkYellow }
        catch { Write-Host "      ! could not remove Apps\mods_launch.exe: $($_.Exception.Message)" -ForegroundColor Red }
    }
    # remove the old version.dll loader (superseded 2026-10-27 by the sc3mods.dll import), only if it is ours: if it is
    # still present the patched exe would load it too (SC3U.exe keeps importing the system VERSION.dll), double-loading.
    $oldVer = Join-Path $InstallRoot 'Apps\version.dll'
    if (Test-Path -LiteralPath $oldVer) {
        $vtxt = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($oldVer))
        if ($vtxt.Contains('sc3modldr ') -or $vtxt.Contains('sc3mods ')) {
            try { Remove-Item -LiteralPath $oldVer -Force; Write-Host "  - removed the old Apps\version.dll loader (superseded by sc3mods.dll)" -ForegroundColor DarkYellow }
            catch { Write-Host "      ! could not remove Apps\version.dll: $($_.Exception.Message)" -ForegroundColor Red }
        }
    }
    # patch this PC's SC3U.exe to import sc3mods.dll (idempotent: a no-op if already patched). The server hosts the
    # stock exe; the mods load only once this local patch is applied.
    $patcher = Join-Path $InstallRoot 'sc3mods_patch.ps1'
    if (Test-Path -LiteralPath $patcher) {
        try {
            & $patcher -Apps (Join-Path $InstallRoot 'Apps')
        } catch {
            Write-Host "      ! sc3mods_patch.ps1 failed: $($_.Exception.Message)" -ForegroundColor Red
            Write-Host "        the game will start without mods until SC3U.exe is patched (run sc3mods_patch.ps1)." -ForegroundColor Red
        }
    } else {
        Write-Host "      ! sc3mods_patch.ps1 is missing; cannot enable the mods on this PC." -ForegroundColor Red
    }
}

Write-Host ""
Write-Host ("Done. updated {0}, up to date {1}, kept (third-party mods) {2}, failed {3}, pruned {4}." -f $done, $upToDate, $kept, $failed, $pruned) -ForegroundColor Cyan
foreach ($n in $redo) { Write-Host ("Re-run the installer of {0}: this update replaced files it had patched." -f $n) -ForegroundColor DarkYellow }
if ($kept -gt 0 -or $redo.Count -gt 0) { Write-UpdateLog ("run done ({0}): updated {1}, up to date {2}, kept {3}, failed {4}" -f $manifest.label, $done, $upToDate, $kept, $failed) }
Write-Host "Start the game with the 'SimCity 3000 (mods)' shortcut in this folder (or Apps\SC3U.exe)."
if ($failed -gt 0) { exit 1 }
exit 0
