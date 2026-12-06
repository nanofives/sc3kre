<#
.SYNOPSIS
  Build one mod DLL from any source folder into any output folder.

.DESCRIPTION
  The per-mod scripts in re/harness/build_*.ps1 are gitignored and always write to re/harness/bin, which every
  session shares. This one is tracked, so it exists in a git worktree too, and it writes where you tell it:
  a child session builds from its own worktree into its own instance folder (re/harness/inst_<name>/) and never
  touches bin/, obj/ or combo/. Same compiler flags as the per-mod scripts.

.EXAMPLE
  pwsh re/scripts/build_mod.ps1 -Mod sc3resize -Src <worktree>\re\harness\src -Out re\harness\inst_query
  (mods_launch.exe is retired 2026-10-25: launch with sc3wait.launch_game, direct Apps\SC3U.exe + SC3MODS_* env.)
#>
param(
    [Parameter(Mandatory)] [ValidateSet('sc3resize', 'sc3bigcity', 'sc3overscroll', 'sc3simrun', 'sc3perf', 'sc3netmod', 'sc3cartrips', 'sc3undo', 'sc3autosave', 'sc3landfill', 'sc3dataview', 'sc3restore', 'sc3mp', 'sc3mods', 'sc3winonly', 'bawinonly', 'sc3loadtest')]
    [string] $Mod,
    [Parameter(Mandatory)] [string] $Src,
    [Parameter(Mandatory)] [string] $Out,
    [switch] $NoVersionInfo
)
$ErrorActionPreference = 'Stop'
$Src = (Resolve-Path $Src).Path
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$obj = Join-Path $Out "obj_$Mod"
New-Item -ItemType Directory -Force -Path $obj | Out-Null

$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw "vswhere.exe not found" }
$vsroot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsroot) { $vsroot = (& $vswhere -products * -property installationPath | Select-Object -First 1) }
$vcvars = Join-Path $vsroot 'VC\Auxiliary\Build\vcvars32.bat'
if (-not (Test-Path $vcvars)) { throw "vcvars32.bat not found at $vcvars" }

$cl = '/nologo /W3 /O2 /MT /GS- /D_CRT_SECURE_NO_WARNINGS /DWIN32 /D_WIN32_WINNT=0x0501'

# AVVERSION (2026-11-10): every mod DLL carries a VERSIONINFO resource. Without one, every sc3netmod.dll build since
# 2026-10-27 was flagged Gen:Variant.Draftor.8144 by the Bitdefender engine (BitDefender, eScan, G DATA; the other 10
# engines on Jotti found nothing). The same code with this resource scanned 0 of 13 (verify/avflag/RESULTS.md).
# -NoVersionInfo builds without it, for A/B scans.
$resArg = ''
$rcLine = ''
if (-not $NoVersionInfo) {
    $what = @{
        sc3resize = 'resizable window, interface scaling and fixes'; sc3bigcity = '512 and 1024 city sizes'
        sc3overscroll = 'camera past the map edge'; sc3simrun = 'simulation keeps running while the camera moves'
        sc3perf = 'performance and stability fixes'; sc3netmod = 'roads, avenues and highways'
        sc3cartrips = 'car trips'; sc3undo = 'undo'; sc3autosave = 'autosave'; sc3landfill = 'landfill tool'
        sc3dataview = 'extra data views'; sc3restore = 'restore tool'; sc3mp = 'multiplayer'; sc3mods = 'mod loader'; sc3winonly = 'test control: windowed only'; sc3loadtest = 'test only: extra load list'
        bawinonly = 'Building Architect windowed batch render (BaappW.exe)'
    }[$Mod]
    $d = Get-Date
    $rc = Join-Path $obj "$Mod.rc"
    Set-Content -Path $rc -Encoding ASCII -Value @"
#include <winver.h>
VS_VERSION_INFO VERSIONINFO
 FILEVERSION $($d.Year),$($d.Month),$($d.Day),0
 PRODUCTVERSION $($d.Year),$($d.Month),$($d.Day),0
 FILEFLAGSMASK 0x3fL
 FILEFLAGS 0x0L
 FILEOS VOS_NT_WINDOWS32
 FILETYPE VFT_DLL
 FILESUBTYPE 0x0L
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904b0"
    BEGIN
      VALUE "CompanyName", "sc3kre (github.com/nanofives/sc3kre)"
      VALUE "FileDescription", "SimCity 3000 Unlimited $(if ($Mod -eq 'bawinonly') { 'tool' } else { 'mod' }): $what"
      VALUE "FileVersion", "$($d.ToString('yyyy.MM.dd'))"
      VALUE "InternalName", "$Mod"
      VALUE "LegalCopyright", "Copyright (c) 2026 nanofives, MIT License"
      VALUE "OriginalFilename", "$Mod.dll"
      VALUE "ProductName", "sc3mods for SimCity 3000 Unlimited"
      VALUE "ProductVersion", "$($d.ToString('yyyy.MM.dd'))"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
"@
    $rcLine = "rc /nologo /fo `"$obj\$Mod.res`" `"$rc`"`r`nif errorlevel 1 exit /b 1"
    $resArg = " `"$obj\$Mod.res`""
}

if ($Mod -eq 'sc3mods') {
    # The mod loader (2026-10-27, replaces the version.dll proxy): Apps\sc3mods.dll, imported by an SC3U.exe that
    # re/scripts/sc3mods_patch.ps1 has patched.
    $line = "cl $cl /LD `"$Src\sc3mods.c`"$resArg /Fe`"$Out\sc3mods.dll`" /link /SUBSYSTEM:WINDOWS /DEF:`"$Src\sc3mods.def`" kernel32.lib"
} elseif ($Mod -eq 'sc3mp') {
    # Multiplayer (2026-12-03, MP_DESIGN.md): one DLL from every sc3mp*.c (sc3mp.c + sc3mp_net.c + sc3mp_session.c from
    # stream mpnet, sc3mp_ui.c from stream mpui when present; sc3mp.c links the ui entry points weakly).
    $parts = (Get-ChildItem -LiteralPath $Src -Filter 'sc3mp*.c' -File | Sort-Object Name | ForEach-Object { "`"$($_.FullName)`"" }) -join ' '
    $line = "cl $cl /LD $parts$resArg /Fe`"$Out\sc3mp.dll`" /link /SUBSYSTEM:WINDOWS kernel32.lib user32.lib gdi32.lib ws2_32.lib advapi32.lib version.lib"
} else {
    $libs = 'kernel32.lib user32.lib' + $(if ($Mod -eq 'sc3perf') { ' gdi32.lib' } else { '' })
    $line = "cl $cl /LD `"$Src\$Mod.c`"$resArg /Fe`"$Out\$Mod.dll`" /link /SUBSYSTEM:WINDOWS $libs"
}
# A global CL=/MP12 breaks VC6-era builds of these sources; clear it for the child cmd.
$bat = Join-Path $obj '_build.bat'
Set-Content -Path $bat -Encoding ASCII -Value @"
set CL=
call "$vcvars" >nul
cd /d "$obj"
$rcLine
$line
if errorlevel 1 exit /b 1
"@
& cmd.exe /c "`"$bat`""
if ($LASTEXITCODE -ne 0) { throw "build failed (exit $LASTEXITCODE)" }
$f = if ($Mod -eq 'sc3mods') { "$Out\sc3mods.dll" } else { "$Out\$Mod.dll" }
Write-Host ("[+] built {0} ({1} bytes)" -f $f, (Get-Item $f).Length)

# menubtn 2026-12-06: sc3resize's main-menu button sheets (our own art, re/tools/menubtn_render.py) go beside the DLL.
# Delete then copy, as below: in a test tree the old file may be a hard link into the base.
$art = Join-Path (Split-Path $Src) 'art'
if ($Mod -eq 'sc3resize' -and (Test-Path $art)) {
    foreach ($t in Get-ChildItem -Path $art -Filter 'menubtn_*.bmp') {
        $d = Join-Path $Out $t.Name
        if (Test-Path $d) { Remove-Item -LiteralPath $d -Force }
        Copy-Item -LiteralPath $t.FullName -Destination $d
    }
}

# modlang 2026-11-02: the mods' string tables go beside the DLLs (sc3mods.dll reads <mods dir>\sc3lang\<code>.txt).
# Delete then copy: in a test tree the old file may be a hard link into the base, never write through it.
$lang = Join-Path (Split-Path $Src) 'lang'
if (Test-Path $lang) {
    $dst = Join-Path $Out 'sc3lang'
    New-Item -ItemType Directory -Force -Path $dst | Out-Null
    foreach ($t in Get-ChildItem -Path $lang -Filter '*.txt') {
        $d = Join-Path $dst $t.Name
        if (Test-Path $d) { Remove-Item -LiteralPath $d -Force }
        Copy-Item -LiteralPath $t.FullName -Destination $d
    }
}
