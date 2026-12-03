<#
  TEST ONLY (stream mpui): builds <Out>\sc3mp.dll from sc3mp_ui.c + mpui_stub\mp_stub.c (a fake session), the same
  compiler flags as re/scripts/build_mod.ps1. The real sc3mp.dll is build_mod.ps1 -Mod sc3mp (mpnet's files + sc3mp_ui.c).
  pwsh re/harness/src/mpui_stub/build_test.ps1 -Out <inst>
#>
param([Parameter(Mandatory)] [string] $Out)
$ErrorActionPreference = 'Stop'
$src = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$obj = Join-Path $Out 'obj_sc3mp_uitest'
New-Item -ItemType Directory -Force -Path $obj | Out-Null
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$vsroot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vsroot 'VC\Auxiliary\Build\vcvars32.bat'
$cl = '/nologo /W3 /O2 /MT /GS- /D_CRT_SECURE_NO_WARNINGS /DWIN32 /D_WIN32_WINNT=0x0501'
$bat = Join-Path $obj '_build.bat'
Set-Content -Path $bat -Encoding ASCII -Value @"
set CL=
call "$vcvars" >nul
cd /d "$obj"
cl $cl /LD "$src\sc3mp_ui.c" "$src\mpui_stub\mp_stub.c" /Fe"$Out\sc3mp.dll" /link /SUBSYSTEM:WINDOWS kernel32.lib user32.lib
if errorlevel 1 exit /b 1
"@
& cmd.exe /c "`"$bat`""
if ($LASTEXITCODE -ne 0) { throw "build failed (exit $LASTEXITCODE)" }
Write-Host ("[+] built {0}\sc3mp.dll (TEST: ui + stub session)" -f $Out)
