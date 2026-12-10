# launch.ps1 -Tree <tree dir> [-City <file in tree\Cities>]: start the tree's SC3U.exe like sc3dev.ps1 run, print the PID
param([Parameter(Mandatory)] [string] $Tree, [string] $City = '')
$sp = @{ FilePath = "$Tree\Apps\SC3U.exe"; WorkingDirectory = "$Tree\Apps"; PassThru = $true }
if ($City) { $sp.ArgumentList = "`"$Tree\Cities\$City`"" }
$p = Start-Process @sp
$p.Id
