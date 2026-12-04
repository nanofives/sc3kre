<#
.SYNOPSIS
  mplan guest side (stream mplan 2026-12-03, mplan2 2026-12-04): build the guest test tree, then join the host's
  session and play the guest's half of one test (-Test, the same name the host runs).

.DESCRIPTION
  Run from the unpacked bundle (this script's folder). Nothing is written inside the game folder except under
  <Game>\stage\mplan_pa\. The game is started by mplan.py and stopped only by its own PID. Posted input only.
  Steps (one line each, "[N/M] name STATUS"):
    1 python      py -3.12 with Pillow (sc3io imports it)
    2 host        ping the host (read only; nothing in the network settings is changed)
    3 tree        mktree.py --strict: byte-identical copy of the host's test tree, hard links from <Game>
    4 inst        the bundle's mods folder copied to <Work>\inst, every file hash-checked
    5 session     mplan.py --role guest (its own [N/M] lines), through the workspace test slot when present
    6 result      <Work>\out\<run>\two60_guest.json

.PARAMETER HostIp  The host PC's IPv4 address on the LAN (LIVING-PC). Required.
.PARAMETER Test    two60 pause resync rejoin third undo modcmd budget gameover (mplan.py's tests). Default two60.
.PARAMETER Shots   Pictures of the guest's screen into <Work>\out\<run>\shots (allmods only: needs sc3resize).
.PARAMETER Mode    stock (sc3winonly + sc3perf + sc3mp) or allmods (every mod, SC3RESIZE_CIVDLG=0). Must match the host's run.
.PARAMETER Join    ctl (control file) or window (the Multiplayer window, one posted click on Join).
.PARAMETER CloseWindow  -Join window: close the window in the lobby (default; before the city transfer), once
                   running, or never. In stock mode a load under the open window took 81-86 s instead of 4 s (no sc3perf,
                   so no sysmem; dry run 2026-12-03).
.PARAMETER Game    The player install (has Apps\SC3U.exe). Default: two folders above the bundle.
.PARAMETER Work    Where the tree, mods folder and results go. Default <Game>\stage\mplan_pa.
.PARAMETER Port    TCP port. Default 30300.
.PARAMETER NoSlot  Run mplan.py directly instead of through the workspace test slot.
#>
param(
    [Parameter(Mandatory)] [string]$HostIp,
    [ValidateSet('two60', 'pause', 'resync', 'rejoin', 'third', 'undo', 'modcmd', 'budget', 'gameover')] [string]$Test = 'two60',
    [ValidateSet('stock', 'allmods')] [string]$Mode = 'stock',
    [switch]$Shots,
    [ValidateSet('ctl', 'window')] [string]$Join = 'ctl',
    [ValidateSet('lobby', 'running', 'never')] [string]$CloseWindow = 'lobby',
    [string]$Game = (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent),
    [string]$Work = '',
    [int]$Port = 30300,
    [switch]$NoSlot
)
$ErrorActionPreference = 'Stop'
$Py = (Get-Command py.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (-not $Py) { throw 'py.exe (the Python launcher) not found' }
$B = $PSScriptRoot
if (-not $Work) { $Work = Join-Path $Game 'stage\mplan_pa' }
$Tree = Join-Path $Work 'tree'
$Inst = Join-Path $Work 'inst'
$RunName = "{0}_{1}_{2}_{3}" -f $Test, $Mode, $Join, (Get-Date -Format 'MMdd_HHmmss')
$Out = Join-Path $Work "out\$RunName"
$total = 6
$step = 0
function Say($name, $status) { $script:step++; Write-Host ("[{0}/{1}] {2} {3}" -f $script:step, $total, $name, $status) }

if (-not (Test-Path (Join-Path $Game 'Apps\SC3U.exe'))) { throw "no Apps\SC3U.exe under $Game (pass -Game)" }
New-Item -ItemType Directory -Force $Out | Out-Null

# 1. python + Pillow
$pv = & $Py -3.12 -c "import PIL, sys; print(sys.version.split()[0], PIL.__version__)" 2>$null
if ($LASTEXITCODE -ne 0 -or -not $pv) { Say 'python' 'FAIL: py -3.12 -m pip install pillow'; exit 2 }
Say 'python' "OK $pv"

# 2. host reachable (ICMP, read only)
$pings = @(Test-Connection -TargetName $HostIp -Count 4 -ErrorAction SilentlyContinue)
$okp = @($pings | Where-Object { $_.Status -eq 'Success' })
if ($okp.Count) { Say 'host' ("OK {0}: {1} of 4 replies, {2} ms average" -f $HostIp, $okp.Count, [math]::Round(($okp | Measure-Object Latency -Average).Average, 1)) }
else { Say 'host' "WARN no ICMP reply from $HostIp (the session may still work: the game uses TCP $Port)" }

# 3. tree
if (Test-Path (Join-Path $Tree 'mktree.json')) {
    $mj = Get-Content (Join-Path $Tree 'mktree.json') -Raw | ConvertFrom-Json
    if ($mj.critical) { Say 'tree' "FAIL existing tree has $($mj.critical) critical mismatches (delete $Tree to rebuild)"; exit 1 }
    Say 'tree' "EXISTS $Tree (delete the folder to rebuild)"
} else {
    & $Py -3.12 (Join-Path $B 'tools\mpe2\mktree.py') --game $Game --bundle $B --out $Tree --strict 2>&1 | Tee-Object -FilePath (Join-Path $Work 'mktree.out')
    if ($LASTEXITCODE -ne 0) { Say 'tree' "MISMATCH (see $Work\mktree.out): stop and report the listed files"; exit 1 }
    Say 'tree' "OK $Tree"
}

# 4. inst (hash-checked copy of the bundle's mods folder)
$sums = Get-Content (Join-Path $B 'bundle_sha256.json') -Raw | ConvertFrom-Json
$bad = 0; $n = 0
if (Test-Path $Inst) { Remove-Item -LiteralPath $Inst -Recurse -Force }
foreach ($p in $sums.PSObject.Properties) {
    if (-not $p.Name.StartsWith('inst/')) { continue }
    $src = Join-Path $B $p.Name
    $h = (Get-FileHash -Algorithm SHA256 -LiteralPath $src).Hash.ToLower()
    if ($h -ne $p.Value) { $bad++; Write-Host "  hash mismatch $($p.Name)"; continue }
    $dst = Join-Path $Inst $p.Name.Substring(5)
    New-Item -ItemType Directory -Force (Split-Path $dst -Parent) | Out-Null
    Copy-Item -LiteralPath $src -Destination $dst
    $n++
}
if ($bad) { Say 'inst' "FAIL $bad file(s) differ from bundle_sha256.json"; exit 1 }
Say 'inst' "OK $n files in $Inst"

# 5. session
$margs = @((Join-Path $B 'tools\mplan\mplan.py'), '--role', 'guest', '--peer', $HostIp, '--port', $Port, '--tree', $Tree,
           '--inst', $Inst, '--out', $Out, '--mode', $Mode, '--join', $Join, '--close-window', $CloseWindow)
if ($Shots) { $margs += @('--shots', (Join-Path $Out 'shots')) }
$margs += @($Test)
$slot = Join-Path (Split-Path $Game -Parent) '.claude\scripts\testslot\proyectos_test_slot.py'
$env:PROYECTOS_TEST_HUB = 'off'    # the game runs HERE: a slotted run is never dispatched to the test hub PC
if (-not $NoSlot -and (Test-Path $slot)) {
    & $Py -3.12 $slot $Py -3.12 @margs 2>&1 | Tee-Object -FilePath "$Out\run.out"
} else {
    & $Py -3.12 @margs 2>&1 | Tee-Object -FilePath "$Out\run.out"
}
$rc = $LASTEXITCODE
Say 'session' ("done, exit {0}" -f $rc)

# 6. result
$js = Join-Path $Out "$($Test)_guest.json"
if (Test-Path $js) { $r = Get-Content $js -Raw | ConvertFrom-Json; Say 'result' ("{0}: {1}" -f $r.result, $js) }
else { Say 'result' "FAIL no $js" }
exit $rc
