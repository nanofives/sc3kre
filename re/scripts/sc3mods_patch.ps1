<#
.SYNOPSIS
    Install or remove the sc3mods loader by adding a normal PE import to your own SC3U.exe.

.DESCRIPTION
    The sc3kre mods are loaded by Apps\sc3mods.dll. For the Windows loader to map that DLL on a normal game start,
    SC3U.exe must import it. This script adds one import descriptor for sc3mods.dll to Apps\SC3U.exe. It does not
    change any game code and it patches nothing at run time: the only edit is one entry in the exe's import table,
    which is how every program lists the DLLs it needs.

    It is safe to run more than once (idempotent), it keeps an untouched backup, and -Restore puts the stock exe back.

    The game exe is never shipped. You run this on your own install.

.PARAMETER Apps
    The folder with SC3U.exe. Defaults to this script's folder, or an Apps subfolder of it.

.PARAMETER Restore
    Put the stock SC3U.exe back from the backup and stop loading the mods. Also moves the importer's rewards plugin
    (PlugIn\bldimport_rewards) to Apps\sc3mods_off\PlugIn, because the stock game cannot load a city that holds one of
    those rewards. Running the script again without -Restore moves it back.

.PARAMETER DllName
    The loader DLL to import. Default sc3mods.dll.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File sc3mods_patch.ps1
    powershell -ExecutionPolicy Bypass -File sc3mods_patch.ps1 -Restore
#>
[CmdletBinding()]
param(
    [string]$Apps,
    [switch]$Restore,
    [switch]$Check,
    [string]$DllName = 'sc3mods.dll'
)

$ErrorActionPreference = 'Stop'

# Stock SC3U.exe builds this script accepts. Every game DLL is byte-identical across them, so the mods' RVAs hold.
#   2.0.0.3 : the RE anchor (older GOG installer).
#   2.0.949 : current GOG / Steam. Same exe with 8 bytes changed: 'ret 8' over the first bytes of the resolution
#             snap (0x00407684) and validate (0x00407756) functions, so any resolution is accepted. No mod uses them.
$ANCHORS = @{
    '49DD55E183C68DFFE6AC57E85A91EF3B3E79C45A9D137EDFCBB3840026349DC7' = '2.0.0.3'
    '42E30CE0E3188C4B92058D97A3E2EC571AADA0B23DE4A8797330B82BAB862F4E' = '2.0.949'
}
function Is-Stock([string]$hash) { return $ANCHORS.ContainsKey($hash) }

# A copy of a stock build can differ from it outside the program itself: the Steam copy of 2.0.949 (reported
# 2026-11-06, Steam app 2741560 build 12966690) carries an Authenticode signature (Properties shows a "Digital
# Signatures" tab, the file is larger). The signature is appended at the end of the file and listed in the security
# directory, and it changes the file hash but not one byte of code. So a build is also recognised by its NORMALISED
# bytes: signature cut off, security directory and PE checksum zeroed. Both stock builds above are unsigned with a
# zero checksum, so their normalised hash is the hash listed.
function Strip-Signature([byte[]]$b) {
    $lf = [BitConverter]::ToInt32($b, 0x3c); $opt = $lf + 24
    $so = [BitConverter]::ToUInt32($b, $opt + 0x80); $ss = [BitConverter]::ToUInt32($b, $opt + 0x84)
    $len = $b.Length
    if ($so -gt 0 -and $ss -gt 0 -and $so + $ss -ge $b.Length - 8 -and $so -le $b.Length) { $len = [int]$so }   # signature at the end: cut it
    $o = New-Object byte[] $len
    [Array]::Copy($b, 0, $o, 0, $len)
    [Array]::Copy([BitConverter]::GetBytes([uint64]0), 0, $o, $opt + 0x80, 8)   # security directory
    [Array]::Copy([BitConverter]::GetBytes([uint32]0), 0, $o, $opt + 0x40, 4)   # checksum
    return ,$o
}
function Bytes-Sha256([byte[]]$b) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($sha.ComputeHash($b))).Replace('-', '') } finally { $sha.Dispose() }
}
# -> the build name ('2.0.949', '2.0.949 (signed copy)', ...) or $null
function Get-Build([string]$path) {
    $raw = [System.IO.File]::ReadAllBytes($path)
    $h = Bytes-Sha256 $raw
    if ($ANCHORS.ContainsKey($h)) { return $ANCHORS[$h] }
    $n = Bytes-Sha256 (Strip-Signature $raw)
    if ($ANCHORS.ContainsKey($n)) { return "$($ANCHORS[$n]) (signed copy)" }
    return $null
}
# what to print when an exe is not recognised, so a report can be compared with the stock builds
function Show-ExeReport([string]$path) {
    $b = [System.IO.File]::ReadAllBytes($path)
    $lf = [BitConverter]::ToInt32($b, 0x3c); $opt = $lf + 24
    $nsec = [BitConverter]::ToUInt16($b, $lf + 6); $soh = [BitConverter]::ToUInt16($b, $lf + 20); $t = $lf + 24 + $soh
    Write-Host ("  size {0}, timestamp 0x{1:X8}, checksum 0x{2:X8}, security dir at 0x{3:X} size {4}" -f $b.Length,
        [BitConverter]::ToUInt32($b, $lf + 8), [BitConverter]::ToUInt32($b, $opt + 0x40),
        [BitConverter]::ToUInt32($b, $opt + 0x80), [BitConverter]::ToUInt32($b, $opt + 0x84))
    Write-Host ("  normalised SHA-256 {0}" -f (Bytes-Sha256 (Strip-Signature $b)))
    $sha = [System.Security.Cryptography.SHA256]::Create()
    for ($i = 0; $i -lt $nsec; $i++) {
        $o = $t + $i * 40
        $nm = [System.Text.Encoding]::ASCII.GetString($b, $o, 8).TrimEnd([char]0)
        $va = [BitConverter]::ToUInt32($b, $o + 12); $rs = [BitConverter]::ToUInt32($b, $o + 16); $rp = [BitConverter]::ToUInt32($b, $o + 20)
        $hh = if ($rp + $rs -le $b.Length) { ([BitConverter]::ToString($sha.ComputeHash($b, [int]$rp, [int]$rs))).Replace('-', '').Substring(0, 16) } else { 'past end' }
        Write-Host ("  section {0,-8} VA 0x{1:X6} raw 0x{2:X6} size 0x{3:X6} sha {4}" -f $nm, $va, $rp, $rs, $hh)
    }
    $sha.Dispose()
}
$SECNAME = '.sc3mod'          # the section this script adds; also how it recognises an already-patched exe
$EXPORT  = 'sc3mods_version'  # the one function the new import references

function Sha256Hex([string]$path) {
    (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
}

# --- install check (child steamfix 2026-12-02) ----------------------------------------------------------------
# A Steam player reported the mods page showing while the window scaling, HUD scale and big city sizes did nothing,
# after unzipping three releases (sc3mods-2026-11-27b, the old standalone sc3bigcity-2026-10-06, sc3mods-2026-12-01).
# The script used to check SC3U.exe only. Every mod also patches game DLLs at fixed offsets, so a changed game DLL, a
# mod DLL from an old release, an old launcher or another DirectDraw wrapper can each switch part of the mods off
# without a crash. Run after every patch, on an already patched exe, and alone with -Check (which also prints the log
# lines that tell these apart; post its output in a bug report).
# Game DLLs: SHA-256 of 2.0.0.3 = GOG 2.0.949 (byte-identical, original\modules\ANCHORS.txt). A signed copy (Steam)
# is compared by its normalised bytes, like the exe.
$GAMEDLLS = @{
    'AUDIO.DLL' = '5165DD5137807863147DF5F07B9152C9A7E9E3E485CD056A1B62CADE29884714'
    'GIMEX.DLL' = 'B8604F721AF28EC03223E1B0D893F8C858B32921795DA9400FFAB3512569B292'
    'GZGRAPHICD.DLL' = '48201F476121ADEEA2957B8CC9B3063326AEE28B86B026ACAB7179C878AD454D'
    'GZRESOURCED.DLL' = '92E59F0F972FCB9EB6A9BD07DF9EE8A9CF5A8EF2ABCB6A4EEA133FEE691E1C20'
    'GZSERVICED.DLL' = '751DD05520E9CBFEB8B65ADBC706D54BB77ACC1428CCF8B5D7C5014A15BB92E9'
    'GZSOUNDD.DLL' = '06D44D013B91C0CB4C6E762D31038B449D9B1EF87398641413880EB5B612980B'
    'GZTOOLSD.DLL' = 'B611FF2C959EC0D896426514C9221DA5C1A41937ECC9418A6284AE7823521424'
    'GZWIND.DLL' = '40255EBB0F4242DB10AB39537AE785DFD3110D4C57CCCAD6A37E1E6C15087823'
    'GZWWWD.DLL' = 'FA229E7C27CFE4232719505BFEBD407929EBE3DD1C9CD7B072F35594FA21D071'
    'MAXISADDON.DLL' = '1F5C73B4E22FCC9D0C2D72334AB44C39162280440B21B88204C4EFC3A4C82A69'
    'SCENARIO.DLL' = '77A111CB04B817DDD3453A559E841C9E661D92FFF4B282D30DCCEB298B0FB801'
    'SIMADV.DLL' = 'C1183AE8E9A011110CD4C971F40932CC02B40D2019C19A34E6CBD5A4A3DC3004'
    'SIMBABLD.DLL' = 'C2C6EA4F968BF2DB3A5670726757F388DFDC71D9DCB8993F62822CFE82EBEBBA'
    'SIMCITY.DLL' = '5654604896340EA2212EEFFA3097B2FEB30AA16E302564FC5DE2CF350372A8C1'
    'SIMDIRT.DLL' = 'F1708FC1C2AB9700021DE7B88DCFE131B8B6AC67D6C831502F295E0E8BC9B070'
    'SIMDSTR.DLL' = 'EA34242AD1BF284FB3713FFF46179CDBC0AD0F5531C35746E3AC9DB11A6C2D50'
    'SIMECO.DLL' = '577DDF14C1C7D523DBB2C10798D8DC34DF64007C0032866BB6A8951FF98BC113'
    'SIMGEOM.DLL' = '17A76E833412108298E0F88E6AF49C56280837584D74CE0B1B93DA03BDCDFABA'
    'SIMINIT.DLL' = '4472EAAC040F78C15C46FDC1A543A1B7B2322D49F050BE8BA278A6D7A4F67D6C'
    'SIMMISC.DLL' = 'A5EF33030065B430F94CECF8956400262EC655E3BA32E82149745C56EF0D47C4'
    'SIMNTWRK.DLL' = '693F65724A08F1BBC920C4EDE1B6C1D5C78C8B95FCE0164DA10B03FBFE526F61'
    'SIMRCI.DLL' = '41378D72F09F89980B19E210787225950E7F6F477928F62D960CE1F811395F53'
    'SIMSERV.DLL' = '865F66BB4CA2E7B122E0241C256E7F50329485291102C6674839D7677B83A940'
    'SIMSPR.DLL' = 'EEC715009152EEC0CE756F74DB5BB6F9718469562C7B9AC64D25F94509E9291D'
    'SIMTRANSIT.DLL' = 'B478DED4A2F3B5B1C46BCFB6F901A9A3FED1DD70571C9707B418EC919A6D3094'
    'SIMUI.DLL' = '2EFDF265D3CE3EEC85920EAD44E8BB9B7C0D08A1994FD29A3674817C692103FD'
    'SIMUTIL.DLL' = 'AB99CC46A8038E3F0B7504E0D2565EB6D3545A6783CE2E22EFBBCF45456DFC56'
    'SIMVARIABLES.DLL' = '24C6F6B56B8AF2B39A93CAE1F48D829E262556D9469C4A6C23B0C6CF26D4E7AD'
    'STRTSIM.DLL' = 'C02CE38F8AC7D361E02ECCE90CB3CF0D8DF19661125DBBFB8768104C91AC91E2'
    'UV.DLL' = 'E81ADE5B27C8D3947D3343EF9C46DF0C26B3A5CF1CED00E9462653D795C1BEF4'
}
$MODDLLS = 'sc3resize.dll', 'sc3bigcity.dll', 'sc3overscroll.dll', 'sc3simrun.dll', 'sc3perf.dll', 'sc3netmod.dll',
           'sc3undo.dll', 'sc3autosave.dll', 'sc3landfill.dll', 'sc3dataview.dll', 'sc3restore.dll', 'sc3mp.dll'   # sc3mods.c k_default_list
function Check-Install([string]$dir, [bool]$withLogs) {
    $script:ciWarn = 0
    function W([string]$t) { Write-Host "  WARNING: $t" -ForegroundColor Red; $script:ciWarn++ }
    function N([string]$t) { Write-Host "  note: $t" -ForegroundColor DarkYellow }
    Write-Host ""
    Write-Host "Install check ($dir):" -ForegroundColor Cyan
    # 1. the game DLLs the mods patch
    $bad = @()
    foreach ($k in $GAMEDLLS.Keys) {
        $p = Join-Path $dir $k
        if (-not (Test-Path -LiteralPath $p)) { $bad += "$k (missing)"; continue }
        $raw = [System.IO.File]::ReadAllBytes($p)
        if ((Bytes-Sha256 $raw) -eq $GAMEDLLS[$k]) { continue }
        if ((Bytes-Sha256 (Strip-Signature $raw)) -eq $GAMEDLLS[$k]) { continue }
        $bad += "$k ($((Bytes-Sha256 $raw).Substring(0, 16))...)"
    }
    if ($bad.Count) { W ("game DLL(s) differ from the known 2.0.949 / 2.0.0.3 files, mods that patch them turn parts off: " + ($bad -join ', ')) }
    else { Write-Host "  game DLLs: all $($GAMEDLLS.Count) match the known build" }
    # 2. the mod DLLs: present, and not from a release before 2026-10-27 (no loader guard string in them)
    $missing = @(); $old = @()
    foreach ($m in $MODDLLS + 'sc3mods.dll') {
        $p = Join-Path $dir $m
        if (-not (Test-Path -LiteralPath $p)) { $missing += $m; continue }
        $txt = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($p))
        if ($m -ne 'sc3mods.dll' -and -not $txt.Contains('not loaded by sc3mods, inert')) { $old += $m }
    }
    if ($missing.Count) { W ("mod file(s) missing from Apps: " + ($missing -join ', ')) }
    if ($old.Count) { W ("mod DLL(s) from a release older than 2026-10-27 (for example the standalone sc3bigcity or sc3resize of 2026-10-06): " + ($old -join ', ') + ". Unzip the latest sc3mods release again and replace every file.") }
    if (-not $missing.Count -and -not $old.Count) { Write-Host "  mod DLLs: all $($MODDLLS.Count + 1) present, none from before 2026-10-27" }
    # 3. leftovers from older releases
    foreach ($f in 'bigcity_launch.exe', 'resize_launch.exe', 'mods_launch.exe') {
        if (Test-Path -LiteralPath (Join-Path $dir $f)) { W "$f is an old launcher from 2026-10. Delete it and start the game with SC3U.exe or Steam." }
    }
    $known = $MODDLLS + 'sc3mods.dll'
    # other packages (loadlist 2026-12-06): Apps\sc3mods.d\<package>.ini [load] lines name DLLs that sc3mods.dll loads
    # after ours (contract: re/analysis/LOADER_CONTRACT.md). Listed here, and not reported as unknown below.
    $pkgDlls = @()
    $dd = Join-Path $dir 'sc3mods.d'
    if (Test-Path -LiteralPath $dd) {
        foreach ($pf in (Get-ChildItem -LiteralPath $dd -Filter '*.ini' -File | Sort-Object Name)) {
            $names = @(); $inLoad = $false
            foreach ($l in (Get-Content -LiteralPath $pf.FullName)) {
                $t = $l.Trim()
                if ($t -match '^\[(.+)\]$') { $inLoad = ($Matches[1] -eq 'load'); continue }
                if (-not $inLoad -or -not $t -or $t.StartsWith(';') -or $t.StartsWith('#')) { continue }
                $n = ($t -split '=', 2)[0].Trim()
                $names += $n
                $pkgDlls += ($n -split '[\\/]')[-1].ToLower()
                if ($n -match '^[\\/]|:|(^|[\\/])\.\.?([\\/]|$)') { N "sc3mods.d\$($pf.Name): $n is refused by the loader (absolute path or '.' / '..')" }
                elseif (-not (Test-Path -LiteralPath (Join-Path $dir $n))) { N "sc3mods.d\$($pf.Name) lists $n, which is not in Apps" }
            }
            Write-Host ("  other package $($pf.BaseName) (sc3mods.d\$($pf.Name)): " + $(if ($names.Count) { $names -join ', ' } else { 'no [load] lines' }))
        }
    }
    # the optional community add-ons community_patch.ps1 installs (Civic Deals, Extra Cheats, Apache flyover): ours, fine
    $community = 'sc3kcivicdeals.dll', 'sc3kextracheats.dll', 'sc3kuapacheflyover.dll'
    $comm = @()
    foreach ($e in (Get-ChildItem -LiteralPath $dir -Filter 'sc3*.dll' -File)) {
        if ($community -contains $e.Name.ToLower()) { $comm += $e.Name; continue }
        if ($pkgDlls -contains $e.Name.ToLower()) { continue }   # listed by a package in sc3mods.d, shown above
        if ($known -notcontains $e.Name.ToLower()) { N "$($e.Name) is not part of the current release (the game maps every DLL in Apps)." }
    }
    if ($comm.Count) { Write-Host ("  community add-ons (community_patch.ps1, optional): " + ($comm -join ', ')) }
    # 4. DirectDraw wrappers and other DLLs that change the display or input path
    foreach ($f in 'ddraw.dll', 'dxgi.dll', 'd3d8.dll', 'd3d9.dll', 'dinput.dll', 'dinput8.dll', 'winmm.dll', 'dsound.dll', 'version.dll') {
        $p = Join-Path $dir $f
        if (-not (Test-Path -LiteralPath $p)) { continue }
        $vi = (Get-Item -LiteralPath $p).VersionInfo
        $what = (@($vi.ProductName, $vi.FileVersion, $vi.FileDescription) | Where-Object { $_ }) -join ' '
        if (-not $what) { $what = 'no version info' }
        if ($f -eq 'ddraw.dll' -and $vi.ProductName -eq 'DDrawCompat') { N "Apps\ddraw.dll = $what (the GOG build ships DDrawCompat v0.5.3, the mods are tested with it)" }
        else { N "Apps\$f = $what (not a game file: a wrapper here changes how the game draws or reads input)" }
    }
    # 5. Windows compatibility layers on this exe (Properties > Compatibility, or set by Windows itself)
    $full = (Resolve-Path -LiteralPath (Join-Path $dir 'SC3U.exe')).Path
    foreach ($hive in 'HKCU:', 'HKLM:') {
        $key = "$hive\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers"
        $v = $null
        try { $v = (Get-ItemProperty -LiteralPath $key -ErrorAction Stop).$full } catch { }
        if ($v) { N "compatibility layers on SC3U.exe ($hive): $v" }
        # blitzfix 2026-12-05: 16BITCOLOR makes Windows wrap DirectDraw's Blt (apphelp.dll). sc3resize builds without
        # BLTSHIM then refuse their Blt hook: no menu scaling, no click mapping, no HUD scale. The mods do not need it.
        if ($v -match '(^|\s)16BITCOLOR(\s|$)' -and -not (Test-Path -LiteralPath (Join-Path $dir 'ddraw.dll'))) {
            N "16BITCOLOR (Reduced color mode) is set ($hive). The mods run the game in 16-bit themselves and do not need it. With an sc3resize.dll older than the BLTSHIM fix it turns off menu scaling, click mapping and HUD scale (sc3resize.log: 'BLT> NOT hooked'). Untick 'Reduced color mode' in SC3U.exe Properties > Compatibility if that line shows."
        }
    }
    # 6. mods or features turned off on the "Activar mods" page
    $ini = Join-Path $dir 'sc3mods.ini'
    if (Test-Path -LiteralPath $ini) {
        $off = @(Select-String -LiteralPath $ini -Pattern '^\s*[^;\[\s][^=]*=\s*0\s*$' | ForEach-Object { $_.Line.Trim() })
        if ($off.Count) { N ("sc3mods.ini turns off: " + ($off -join ', ')) }
    }
    # 7. the log lines that tell the causes apart (last game start)
    if ($withLogs) {
        Write-Host "  log lines (last start):"
        $pat = @{
            'sc3mods.log'    = '\[!\]|mod\(s\) loaded|turned off|not patched|extra'
            'sc3resize.log'  = 'GAMEWIN>|POLL>|BLT>|FAILED|mismatch|never loaded|DPI>|DISPLAY>|MENUSCALE> (client|first)|STOREDRECT rect AFTER|inert'
            'sc3bigcity.log' = 'UI: (heartbeat|NOT|add radio|first|GetTickCount|dialog (built|hook)|root walk|option shown|New City dialog|[0-9]+ heartbeats|no heartbeat)|READY|unexpected|differs|inert|SIZE:'
        }
        foreach ($lf in 'sc3mods.log', 'sc3resize.log', 'sc3bigcity.log') {
            $p = Join-Path $dir $lf
            if (-not (Test-Path -LiteralPath $p)) { Write-Host "    ${lf}: not found"; continue }
            $lines = @(Get-Content -LiteralPath $p)
            if ($lf -eq 'sc3mods.log' -and $lines.Count) {   # appended across starts: keep the last start only
                $s = 0
                for ($i = 0; $i -lt $lines.Count; $i++) { if ($lines[$i] -match 'mod-load start') { $s = $i } }
                $lines = $lines[$s..($lines.Count - 1)]
            }
            Write-Host "    ${lf}:"
            foreach ($l in ($lines | Where-Object { $_ -match $pat[$lf] } | Select-Object -First 25)) {
                Write-Host ("      " + $l.Substring(0, [Math]::Min(200, $l.Length)))
            }
        }
    }
    if ($script:ciWarn) { Write-Host "  $($script:ciWarn) warning(s) above." -ForegroundColor Red } else { Write-Host "  no warnings." -ForegroundColor Green }
}

# --- locate the exe ---------------------------------------------------------------------------------------------
if (-not $Apps) {
    if (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'SC3U.exe')) { $Apps = $PSScriptRoot }
    elseif (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'Apps\SC3U.exe')) { $Apps = Join-Path $PSScriptRoot 'Apps' }
    else { $Apps = $PSScriptRoot }
}
$exe = Join-Path $Apps 'SC3U.exe'
$bak = Join-Path $Apps 'SC3U.exe.orig'
if (-not (Test-Path -LiteralPath $exe)) { throw "SC3U.exe not found in $Apps. Pass -Apps <folder>." }

# -Check (steamfix 2026-12-02): report only, nothing changes, works while the game runs
if ($Check) {
    $b0 = Get-Build $exe
    if ($b0) { Write-Host "SC3U.exe: stock build $b0, NOT patched: the mods do not load. Run this script without -Check." -ForegroundColor Red }
    elseif ([System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($exe), 0, 4096).Contains($SECNAME)) { Write-Host "SC3U.exe: patched (imports $DllName)." -ForegroundColor Green }
    else { Write-Host "SC3U.exe: unknown build $(Sha256Hex $exe)." -ForegroundColor Red }
    if (Test-Path -LiteralPath $bak) { Write-Host "SC3U.exe.orig: build $(Get-Build $bak)" }
    Check-Install $Apps $true
    exit 0
}

# only a game started from THIS folder holds this exe (dev trees run several installs side by side)
$full = (Resolve-Path -LiteralPath $exe).Path
if (Get-Process -Name 'SC3U', 'SC3U_mods' -ErrorAction SilentlyContinue |
        Where-Object { -not $_.Path -or [IO.Path]::GetDirectoryName($_.Path) -ieq [IO.Path]::GetDirectoryName($full) }) {
    throw "SimCity 3000 is running. Close it first."
}

# --- read a PE into a byte array and give field helpers ---------------------------------------------------------
function Read-Pe([string]$path) { return Read-PeBytes ([System.IO.File]::ReadAllBytes($path)) $path }
function Read-PeBytes([byte[]]$b, [string]$path) {
    $lfanew = [BitConverter]::ToInt32($b, 0x3c)
    if ([BitConverter]::ToUInt16($b, $lfanew) -ne 0x4550) { throw "$path is not a PE (no PE signature)." }
    $opt = $lfanew + 24
    if ([BitConverter]::ToUInt16($b, $opt) -ne 0x10b) { throw "$path is not PE32 (x86)." }
    [pscustomobject]@{
        Bytes   = $b
        Lfanew  = $lfanew
        Opt     = $opt
        NSec    = [BitConverter]::ToUInt16($b, $lfanew + 6)
        SizeOptHdr = [BitConverter]::ToUInt16($b, $lfanew + 20)
        SecAlign = [BitConverter]::ToUInt32($b, $opt + 0x20)
        FileAlign = [BitConverter]::ToUInt32($b, $opt + 0x24)
        SizeOfImage = [BitConverter]::ToUInt32($b, $opt + 0x38)
    }
}
function Sec-Table([object]$pe) { $pe.Lfanew + 24 + $pe.SizeOptHdr }
function Has-Section([object]$pe, [string]$name) {
    $t = Sec-Table $pe
    for ($i = 0; $i -lt $pe.NSec; $i++) {
        $o = $t + $i * 40
        $n = [System.Text.Encoding]::ASCII.GetString($pe.Bytes, $o, 8).TrimEnd([char]0)
        if ($n -eq $name) { return $true }
    }
    return $false
}

# --- standard PE checksum (imagehlp CheckSumMappedFile): DWORD sum with carry, fold to 16 bits, + file length ----
function Set-Checksum([byte[]]$b, [int]$opt) {
    $cf = $opt + 0x40
    $b[$cf] = 0; $b[$cf + 1] = 0; $b[$cf + 2] = 0; $b[$cf + 3] = 0
    $len = $b.Length
    [uint64]$sum = 0
    $full = $len - ($len % 4)
    for ($i = 0; $i -lt $full; $i += 4) {
        $sum = ($sum -band 0xffffffffL) + [BitConverter]::ToUInt32($b, $i) + ($sum -shr 32)
    }
    if ($full -lt $len) {                       # tail bytes (zero-padded) as a final dword
        [uint32]$tail = 0
        for ($k = 0; $k -lt ($len - $full); $k++) { $tail = $tail -bor ([uint32]$b[$full + $k] -shl (8 * $k)) }
        $sum = ($sum -band 0xffffffffL) + $tail + ($sum -shr 32)
    }
    $sum = ($sum -band 0xffff) + ($sum -shr 16)
    $sum = $sum + ($sum -shr 16)
    [uint32]$chk = ([uint32]($sum -band 0xffff)) + [uint32]$len
    [Array]::Copy([BitConverter]::GetBytes($chk), 0, $b, $cf, 4)
}

function Write-Atomic([string]$dest, [byte[]]$bytes) {
    # never patch in place: dev trees hard-link the exe, so an in-place write would change every linked tree.
    $tmp = "$dest.patch_tmp"
    [System.IO.File]::WriteAllBytes($tmp, $bytes)
    Move-Item -LiteralPath $tmp -Destination $dest -Force
}

# ================================================================================================================
# REWARD PLUGIN (2026-11-19, civmod, owner call "Loader declares")
# ================================================================================================================
# New rewards made by the building importer live in their own plugin, PlugIn\bldimport_rewards. Their type ids are
# declared by the mods loader (sc3mods.dll), so the bare stock exe would stop while loading a city that holds one.
# -Restore moves that one folder out of PlugIn (to Apps\sc3mods_off\PlugIn), a normal run moves it back. Civic looks
# and landmarks (PlugIn\bldimport) stay: they use stock types.
function Move-RewardPlugin([bool]$Out) {
    $root = $Apps
    $ini = Join-Path $Apps 'SC3U.ini'
    if (Test-Path -LiteralPath $ini) {   # [Directories] PlugIn= moves the plugin root (cGZFileSystem::PlugInDirectory)
        $m = Select-String -LiteralPath $ini -Pattern '^\s*PlugIn\s*=\s*(.+?)\s*$' | Select-Object -First 1
        if ($m) { $root = $m.Matches[0].Groups[1].Value }
    }
    $live = Join-Path (Join-Path $root 'PlugIn') 'bldimport_rewards'
    $off = Join-Path (Join-Path (Join-Path $Apps 'sc3mods_off') 'PlugIn') 'bldimport_rewards'
    $from = if ($Out) { $live } else { $off }
    $to = if ($Out) { $off } else { $live }
    if (-not (Test-Path -LiteralPath $from)) { return }
    if (Test-Path -LiteralPath $to) {
        Write-Host "  note: $to already exists: left $from where it is." -ForegroundColor DarkYellow
        return
    }
    New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
    Move-Item -LiteralPath $from -Destination $to
    if ($Out) { Write-Host "Moved the imported rewards out of PlugIn (to $to): the stock game never sees their types." -ForegroundColor Green }
    else { Write-Host "Moved the imported rewards back into PlugIn ($to)." -ForegroundColor Green }
}

# ================================================================================================================
# RESTORE
# ================================================================================================================
if ($Restore) {
    Move-RewardPlugin $true
    if (-not (Test-Path -LiteralPath $bak)) { throw "No backup SC3U.exe.orig in $Apps. Nothing to restore." }
    if (-not (Get-Build $bak)) { throw "Backup SC3U.exe.orig ($(Sha256Hex $bak)) is not a known stock build. Refusing to restore it." }
    if (Get-Build $exe) {
        Write-Host "SC3U.exe is already stock. Nothing to restore." -ForegroundColor Green
    } else {
        Write-Atomic $exe ([System.IO.File]::ReadAllBytes($bak))
        Write-Host "Restored stock SC3U.exe from the backup." -ForegroundColor Green
    }
    Remove-Item -LiteralPath $bak -Force
    Write-Host "Removed the backup. The mods will not load now (stock game)." -ForegroundColor Green
    Write-Host "To load the mods again, run this script with no arguments."
    exit 0
}

# ================================================================================================================
# PATCH
# ================================================================================================================
Move-RewardPlugin $false
$h = Sha256Hex $exe

# already patched?
$pe0 = Read-Pe $exe
if (Has-Section $pe0 $SECNAME) {
    Write-Host "SC3U.exe already imports $DllName (section $SECNAME present). Nothing to do." -ForegroundColor Green
    if (-not (Test-Path -LiteralPath $bak)) {
        Write-Host "  note: no SC3U.exe.orig backup is present; -Restore will not work until you reinstall stock." -ForegroundColor DarkYellow
    }
    # still check the loader DLL is here
    if (-not (Test-Path -LiteralPath (Join-Path $Apps $DllName))) {
        Write-Host "  WARNING: $DllName is missing from $Apps. The game will fail to start until it is there." -ForegroundColor Red
    }
    Check-Install $Apps $false
    exit 0
}

$build = Get-Build $exe
if (-not $build) {
    Write-Host "SC3U.exe is not a build this script knows. Details for a bug report:" -ForegroundColor Red
    Show-ExeReport $exe
    throw "SC3U.exe hash $h is neither a known stock build (GOG 2.0.0.3, GOG/Steam 2.0.949, or a signed copy of one) nor an exe this script patched. Refusing. Please post the lines above in a bug report."
}
Write-Host "Stock SC3U.exe build $build recognised." -ForegroundColor Green

# back up the pristine exe
if (-not (Test-Path -LiteralPath $bak)) {
    [System.IO.File]::Copy($exe, $bak)   # Copy, not link: the backup must survive a rewrite of the exe
    Write-Host "Backed up stock SC3U.exe -> SC3U.exe.orig" -ForegroundColor Green
} else {
    $bb = Get-Build $bak
    if (-not $bb) {
        throw "SC3U.exe.orig exists but is not a known stock build. Move it aside and run again."
    }
    if ((Sha256Hex $bak) -ne $h) {   # backup from another stock build (the game was updated since): keep the exe that is here now
        [System.IO.File]::Copy($exe, $bak, $true)
        Write-Host "Replaced SC3U.exe.orig (build $bb) with this stock SC3U.exe (build $build)." -ForegroundColor Green
    }
}

# a signed copy: patch the unsigned program (the signature would sit between the last section and ours, at an offset the
# loader may not accept, and it no longer matches once the import table changes). The backup keeps the signed file.
if ($build -like '*signed copy*') {
    $pe0 = Read-PeBytes (Strip-Signature $pe0.Bytes) $exe
    Write-Host "  removed the file signature from the copy being patched (SC3U.exe.orig keeps it)." -ForegroundColor DarkYellow
}
$b = $pe0.Bytes
$opt = $pe0.Opt
$secAlign = $pe0.SecAlign
$fileAlign = $pe0.FileAlign
function Align([uint32]$v, [uint32]$a) { return [uint32](([uint32]($v + $a - 1)) -band (-bnot ($a - 1))) }

# read the existing import directory
$impVA = [BitConverter]::ToUInt32($b, $opt + 0x68)
$impSz = [BitConverter]::ToUInt32($b, $opt + 0x6c)

# map an RVA to a file offset through the section table
$secTab = Sec-Table $pe0
function Rva-ToOff([uint32]$rva) {
    for ($i = 0; $i -lt $pe0.NSec; $i++) {
        $o = $secTab + $i * 40
        $vs = [BitConverter]::ToUInt32($b, $o + 8)
        $va = [BitConverter]::ToUInt32($b, $o + 12)
        $rs = [BitConverter]::ToUInt32($b, $o + 16)
        $pr = [BitConverter]::ToUInt32($b, $o + 20)
        $span = [Math]::Max($vs, $rs)
        if ($rva -ge $va -and $rva -lt $va + $span) { return [int]($pr + ($rva - $va)) }
    }
    throw "RVA 0x$("{0:X}" -f $rva) is in no section."
}

# copy the original descriptors (20 bytes each) up to the null terminator
$impOff = Rva-ToOff $impVA
$orig = New-Object System.Collections.Generic.List[byte[]]
$p = $impOff
while ($true) {
    $entry = New-Object byte[] 20
    [Array]::Copy($b, $p, $entry, 0, 20)
    $allZero = $true
    foreach ($x in $entry) { if ($x -ne 0) { $allZero = $false; break } }
    if ($allZero) { break }
    $orig.Add($entry)
    $p += 20
}
Write-Host ("Found {0} existing import descriptors." -f $orig.Count)

# ---- build the new section blob ----
$newVA  = Align $pe0.SizeOfImage $secAlign       # new section's RVA (SizeOfImage is already section-aligned)
$descCount = $orig.Count + 1                      # + sc3mods; a null terminator follows
$descBytes = ($descCount + 1) * 20
# layout after the descriptor array
$iltOff  = $descBytes                             # ILT: 2 DWORDs
$iatOff  = $iltOff + 8                            # IAT: 2 DWORDs
$ibnOff  = $iatOff + 8                            # IMAGE_IMPORT_BY_NAME: WORD hint + name + NUL
$nameBytes = [System.Text.Encoding]::ASCII.GetBytes($EXPORT)
$ibnLen  = 2 + $nameBytes.Length + 1
if (($ibnLen -band 1) -ne 0) { $ibnLen++ }       # keep the next item WORD-aligned
$dllOff  = $ibnOff + $ibnLen                      # DLL name string
$dllBytes = [System.Text.Encoding]::ASCII.GetBytes($DllName)
$dllLen  = $dllBytes.Length + 1
$blobLen = $dllOff + $dllLen

$blob = New-Object byte[] $blobLen
# original descriptors verbatim (their RVA fields still point into the original sections)
for ($i = 0; $i -lt $orig.Count; $i++) { [Array]::Copy($orig[$i], 0, $blob, $i * 20, 20) }
# our descriptor
$d = $orig.Count * 20
[Array]::Copy([BitConverter]::GetBytes([uint32]($newVA + $iltOff)), 0, $blob, $d + 0, 4)   # OriginalFirstThunk
[Array]::Copy([BitConverter]::GetBytes([uint32]0), 0, $blob, $d + 4, 4)                     # TimeDateStamp
[Array]::Copy([BitConverter]::GetBytes([uint32]0), 0, $blob, $d + 8, 4)                     # ForwarderChain
[Array]::Copy([BitConverter]::GetBytes([uint32]($newVA + $dllOff)), 0, $blob, $d + 12, 4)   # Name
[Array]::Copy([BitConverter]::GetBytes([uint32]($newVA + $iatOff)), 0, $blob, $d + 16, 4)   # FirstThunk
# (the null terminator descriptor is already all-zero)
# ILT + IAT both point at the IMAGE_IMPORT_BY_NAME, then a null thunk
[Array]::Copy([BitConverter]::GetBytes([uint32]($newVA + $ibnOff)), 0, $blob, $iltOff, 4)
[Array]::Copy([BitConverter]::GetBytes([uint32]($newVA + $ibnOff)), 0, $blob, $iatOff, 4)
# IMAGE_IMPORT_BY_NAME: hint 0, name, NUL
[Array]::Copy($nameBytes, 0, $blob, $ibnOff + 2, $nameBytes.Length)
# DLL name
[Array]::Copy($dllBytes, 0, $blob, $dllOff, $dllBytes.Length)

$rawLen = [int](Align ([uint32]$blobLen) $fileAlign)
$newRaw = [int](Align ([uint32]$b.Length) $fileAlign)   # append at the end of file, file-aligned (a cut signature can end mid-block)

# ---- assemble the new file ----
$out = New-Object byte[] ($newRaw + $rawLen)
[Array]::Copy($b, 0, $out, 0, $b.Length)
[Array]::Copy($blob, 0, $out, $newRaw, $blobLen)

# new section header
$shOff = $secTab + $pe0.NSec * 40
$nameField = New-Object byte[] 8
[Array]::Copy([System.Text.Encoding]::ASCII.GetBytes($SECNAME), 0, $nameField, 0, $SECNAME.Length)
[Array]::Copy($nameField, 0, $out, $shOff, 8)
[Array]::Copy([BitConverter]::GetBytes([uint32]$blobLen), 0, $out, $shOff + 8, 4)   # VirtualSize
[Array]::Copy([BitConverter]::GetBytes([uint32]$newVA),   0, $out, $shOff + 12, 4)  # VirtualAddress
[Array]::Copy([BitConverter]::GetBytes([uint32]$rawLen),  0, $out, $shOff + 16, 4)  # SizeOfRawData
[Array]::Copy([BitConverter]::GetBytes([uint32]$newRaw),  0, $out, $shOff + 20, 4)  # PointerToRawData
# relocations/linenumbers all zero (already)
$chars = [Convert]::ToUInt32('C0000040', 16)   # CNT_INIT_DATA|READ|WRITE (write: the loader fills our IAT in place)
[Array]::Copy([BitConverter]::GetBytes($chars), 0, $out, $shOff + 36, 4)

# header edits
[Array]::Copy([BitConverter]::GetBytes([uint16]($pe0.NSec + 1)), 0, $out, $pe0.Lfanew + 6, 2)   # NumberOfSections
$newSizeImg = Align ([uint32]($newVA + $blobLen)) $secAlign
[Array]::Copy([BitConverter]::GetBytes([uint32]$newSizeImg), 0, $out, $opt + 0x38, 4)            # SizeOfImage
[Array]::Copy([BitConverter]::GetBytes([uint32]$newVA), 0, $out, $opt + 0x68, 4)                 # IMPORT dir VA
[Array]::Copy([BitConverter]::GetBytes([uint32]$descBytes), 0, $out, $opt + 0x6c, 4)             # IMPORT dir size
# clear the bound-import directory (index 11): a stale bound table would skip our new import
[Array]::Copy([BitConverter]::GetBytes([uint32]0), 0, $out, $opt + 0xb8, 4)
[Array]::Copy([BitConverter]::GetBytes([uint32]0), 0, $out, $opt + 0xbc, 4)

# recompute the PE checksum
Set-Checksum $out $opt

Write-Atomic $exe $out
$nh = Sha256Hex $exe
Write-Host ("Patched SC3U.exe: added import of {0} (new section {1} at RVA 0x{2:X})." -f $DllName, $SECNAME, $newVA) -ForegroundColor Green
Write-Host ("  new SHA-256: {0}" -f $nh)

# remove a leftover loader from older releases (version.dll beside the exe), only if it is ours
$oldLoader = Join-Path $Apps 'version.dll'
if (Test-Path -LiteralPath $oldLoader) {
    $txt = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($oldLoader))
    if ($txt.Contains('sc3modldr ') -or $txt.Contains('sc3mods ')) {
        Remove-Item -LiteralPath $oldLoader -Force
        Write-Host "  removed the old Apps\version.dll loader (superseded by $DllName)." -ForegroundColor DarkYellow
    } else {
        Write-Host "  note: Apps\version.dll is present but is not ours (left as-is)." -ForegroundColor DarkYellow
    }
}

if (-not (Test-Path -LiteralPath (Join-Path $Apps $DllName))) {
    Write-Host "  WARNING: $DllName is not in $Apps yet. Copy it there before starting the game." -ForegroundColor Red
}
Check-Install $Apps $false
Write-Host ""
Write-Host "Start the game normally (SC3U.exe or your shortcut). To go back to stock: run this with -Restore." -ForegroundColor Cyan
exit 0
