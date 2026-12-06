# layers.ps1 -Exe <path> [-Value "<layers>"]   set (or with no -Value remove) the HKCU compat layers on ONE exe path.
# Test tool for verify/sizeopt: only ever pointed at an exe copy inside dev\sizeopt\tree.
param([Parameter(Mandatory)][string]$Exe, [string]$Value = '')
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Exe -notmatch '\\dev\\sizeopt\\tree\\') { throw "refusing: $Exe is not inside dev\sizeopt\tree" }
$k = 'HKCU:\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers'
if (-not (Test-Path $k)) { New-Item $k -Force | Out-Null }
if ($Value) { New-ItemProperty -Path $k -Name $Exe -Value $Value -PropertyType String -Force | Out-Null }
else { Remove-ItemProperty -Path $k -Name $Exe -ErrorAction SilentlyContinue }
$v = (Get-ItemProperty $k -ErrorAction SilentlyContinue).$Exe
Write-Host "layers on $([IO.Path]::GetFileName((Split-Path $Exe)))\$([IO.Path]::GetFileName($Exe)): '$v'"
