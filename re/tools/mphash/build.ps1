<#
  build.ps1 - build mphash.dll (x86) from mphash.c next to this script.
  pwsh re/tools/mphash/build.ps1 -Out <dir>      (default: this folder\bin, gitignored by the deny-by-default .gitignore)
#>
param([string] $Out = (Join-Path $PSScriptRoot 'bin'))
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$vsroot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vsroot 'VC\Auxiliary\Build\vcvars32.bat'
$src = Join-Path $PSScriptRoot 'mphash.c'
$env:CL = ''
$cmd = "`"$vcvars`" >nul && cd /d `"$Out`" && cl /nologo /W3 /O2 /MT /GS- /D_CRT_SECURE_NO_WARNINGS /LD `"$src`" /Fe:mphash.dll /link /NOLOGO kernel32.lib"
cmd /c $cmd
if ($LASTEXITCODE) { throw "build failed $LASTEXITCODE" }
Get-Item (Join-Path $Out 'mphash.dll') | Select-Object FullName, Length
