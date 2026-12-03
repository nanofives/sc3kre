<#
.SYNOPSIS
  E2 second-PC half (stream mpe2, 2026-12-03): build the test tree, run the pinned twin games, compare.

.DESCRIPTION
  Run from the unpacked bundle (this script's folder). Nothing is written inside the game folder except under
  <Game>\stage\mpe2_pa\. Every game is spawned by Frida and killed by its own PID by twin.py.
  Steps (one line each, "[N/M] name STATUS"):
    1 python + frida check      (frida must be the version in README.md)
    2 tree                      mktree.py: byte-identical copy of the LIVING-PC tree, hard links from <Game>
    3.. runs                    twin.py, 2 games each, stops at +60 and +365, seeds pinned, disasters off, fix-b8
    last compare                cmpsec.py: inside this PC (A vs B) and against the LIVING-PC saves in living\

.PARAMETER Game     The player install (has Apps\SC3U.exe). Default: two folders above the bundle (<Game>\stage\mpe2_bundle).
.PARAMETER Runs     Comma list of affinity runs: default (OS scheduling), ecores, pcores (hybrid CPUs). Default "default,ecores".
.PARAMETER NoSlot   Run twin.py directly instead of through the workspace test slot.
.PARAMETER Work     Where the tree and the results go. Default <Game>\stage\mpe2_pa.
.PARAMETER Days     Stop days. Default "60,365" (what the LIVING-PC saves in living\ were taken at).
#>
param(
    [string]$Game = (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent),
    [string]$Runs = 'default,ecores',
    [switch]$NoSlot,
    [string]$Work = '',
    [string]$Days = '60,365'
)
$ErrorActionPreference = 'Stop'
$Py = (Get-Command py.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source   # the launcher exe, not a same-named script on PATH
if (-not $Py) { throw 'py.exe (the Python launcher) not found' }
$B = $PSScriptRoot
if (-not $Work) { $Work = Join-Path $Game 'stage\mpe2_pa' }
$Tree = Join-Path $Work 'tree'
$Out = Join-Path $Work 'out'
$FridaWant = (Get-Content (Join-Path $B 'README.md') | Select-String 'FRIDA_VERSION=(\S+)').Matches[0].Groups[1].Value
$runList = $Runs.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ }
$total = 3 + $runList.Count
$step = 0
function Say($name, $status) { $script:step++; Write-Host ("[{0}/{1}] {2} {3}" -f $script:step, $total, $name, $status) }

if (-not (Test-Path (Join-Path $Game 'Apps\SC3U.exe'))) { throw "no Apps\SC3U.exe under $Game (pass -Game)" }

# 1. python + frida
$fv = & $Py -3.12 -c "import frida; print(frida.__version__)" 2>$null
if ($LASTEXITCODE -ne 0 -or -not $fv) { Say 'python+frida' "FAIL: py -3.12 -m pip install frida==$FridaWant"; exit 2 }
if ($fv.Trim() -ne $FridaWant) { Say 'python+frida' "WARN frida $fv, LIVING-PC used $FridaWant" } else { Say 'python+frida' "OK frida $fv" }

# 2. tree
New-Item -ItemType Directory -Force $Out | Out-Null
if (Test-Path (Join-Path $Tree 'mktree.json')) {
    Say 'tree' "EXISTS $Tree (delete the folder to rebuild)"
} else {
    & $Py -3.12 (Join-Path $B 'tools\mpe2\mktree.py') --game $Game --bundle $B --out $Tree 2>&1 | Tee-Object -FilePath (Join-Path $Work 'mktree.out')
    if ($LASTEXITCODE -ne 0) { Say 'tree' "MISMATCH (see $Work\mktree.out; Apps binaries must all match, stop if one does not)"; exit 1 }
    Say 'tree' "OK $Tree"
}

# 3.. runs
$slot = Join-Path (Split-Path $Game -Parent) '.claude\scripts\testslot\proyectos_test_slot.py'
foreach ($r in $runList) {
    $name = "e2_pa_$r"
    $dst = Join-Path $Out $name
    $targs = @((Join-Path $B 'tools\mpe1\twin.py'), '--tree', $Tree, '--inst', (Join-Path $B 'inst'),
              '--city', 'Frankfurt, Germany.sc3', '--out', $dst, '--days', $Days, '--speed', '3',
              '--disasters', '0', '--pin', '--fix-b8', '--games', '2')
    if ($r -ne 'default') { $targs += @('--affinity', $r) }
    if (-not $NoSlot -and (Test-Path $slot)) {
        & $Py -3.12 $slot $Py -3.12 @targs 2>&1 | Tee-Object -FilePath "$dst.out"
    } else {
        & $Py -3.12 @targs 2>&1 | Tee-Object -FilePath "$dst.out"
    }
    Say $name ("done, exit {0}" -f $LASTEXITCODE)
}

# last: compare
$cmp = Join-Path $B 'tools\mpe1\cmpsec.py'
$lines = @()
foreach ($r in $runList) {
    foreach ($d in ($Days.Split(',') | ForEach-Object { 'd' + $_.Trim() })) {
        $pa = Join-Path $Out "e2_pa_$r"
        foreach ($pair in @(@("$pa\A\$d\twin.sc3", "$pa\B\$d\twin.sc3", "PA $r A vs PA $r B $d"),
                            @("$B\living\A\$d\twin.sc3", "$pa\A\$d\twin.sc3", "LIVING A vs PA $r A $d"))) {
            $res = & $Py -3.12 $cmp $pair[0] $pair[1] 2>&1 | Select-Object -Last 1
            $lines += ("{0}: {1}" -f $pair[2], $res)
        }
    }
}
$lines | Tee-Object -FilePath (Join-Path $Out 'compare.txt')
Say 'compare' "written $Out\compare.txt"
