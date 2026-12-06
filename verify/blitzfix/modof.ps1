# modof.ps1 -Pid <pid> -Addr 0x...   which module of that process holds the address (module+rva)
param([Parameter(Mandatory)][int]$ProcId, [Parameter(Mandatory)][string]$Addr)
$t = [Convert]::ToInt64(($Addr -replace '^0x', ''), 16)
$hit = Get-Process -Id $ProcId | ForEach-Object { $_.Modules } | Where-Object {
    $b = [int64]$_.BaseAddress; $t -ge $b -and $t -lt $b + $_.ModuleMemorySize } | Select-Object -First 1
if ($hit) { '{0}+0x{1:X} ({2})' -f $hit.ModuleName, ($t - [int64]$hit.BaseAddress), $hit.FileName } else { "$Addr not in any module" }
