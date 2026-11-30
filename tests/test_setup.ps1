<#
  TWD3D12Setup scenarios on throw-away fake game folders (build\setup_run\), alone and together with
  TWEngineSetup (..\CNC3-TW_Engine_Improvements\build\TWEngineSetup.exe) in both install orders.
  Each scenario snapshots every file (name + SHA-256) and requires the exact snapshot after the
  uninstalls. Needs a TW 1.9 engine image (..\CNC3-TW_Engine_Improvements\sandbox\exe\cnc3game.dat).
#>
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$setup = Join-Path $root 'build\TWD3D12Setup.exe'
$twe = Join-Path $root '..\CNC3-TW_Engine_Improvements\build\TWEngineSetup.exe'
$engine = Join-Path $root '..\CNC3-TW_Engine_Improvements\sandbox\exe\cnc3game.dat'
if (-not (Test-Path $engine)) { Write-Host 'SKIP no TW 1.9 engine image'; exit 0 }
$run = Join-Path $root 'build\setup_run'
$script:fail = 0
function Check($ok, $what) { if ($ok) { Write-Host "PASS $what" } else { Write-Host "FAIL $what"; $script:fail++ } }
function Snapshot($dir) {
    Get-ChildItem -LiteralPath $dir -Recurse -File | Sort-Object FullName | ForEach-Object {
        "{0} {1}" -f $_.FullName.Substring($dir.Length), (Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash }
}
function Same($a, $b) { return (Compare-Object @($a) @($b)) -eq $null }
function NewGame([string]$name, [scriptblock]$prep) {
    $g = Join-Path $run $name; if (Test-Path $g) { Remove-Item -Recurse -Force $g }
    $exeDir = Join-Path $g 'RetailExe\1.9'; New-Item -ItemType Directory -Force $exeDir | Out-Null
    Copy-Item $engine (Join-Path $exeDir 'cnc3game.dat')
    Set-Content -LiteralPath (Join-Path $exeDir 'config.txt') -Value 'add-big *.big'
    if ($prep) { & $prep $exeDir }
    return $g
}
function D([string[]]$a) { $out = & $setup @a 2>&1 | Out-String; return @{ Code = $LASTEXITCODE; Out = $out } }
function T([string[]]$a) { $out = & $twe @a 2>&1 | Out-String; return @{ Code = $LASTEXITCODE; Out = $out } }
function Marker($p, $m) { (Test-Path $p) -and ([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($p)) -match $m) }

# 1. Alone: clean install puts the layer in as d3d9.dll; uninstall restores the folder exactly.
$g = NewGame 'alone' $null; $x = "$g\RetailExe\1.9"; $before = Snapshot $g
$r = D @('install', '--path', $g, '--yes'); Check ($r.Code -eq 0) 'alone: install exit 0'
Check ((Marker "$x\d3d9.dll" 'TWD3D12_Version') -and (Test-Path "$x\TWD3D12.ini") -and (Test-Path "$x\TWD3D12.install.txt")) 'alone: layer is d3d9.dll, ini and manifest present'
$r = D @('status', '--path', $g); Check ($r.Code -eq 0 -and $r.Out -match 'TWD3D12: installed') 'alone: status installed + supported'
$r = D @('install', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and $r.Out -match 'installed again') 'alone: reinstall works'
$r = D @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0) 'alone: uninstall exit 0'
Check (Same $before (Snapshot $g)) 'alone: folder identical after uninstall'

# 2. Refusals: unsupported exe, a foreign d3d9.dll; nothing changed.
$g = NewGame 'unsupported' { param($d) $b = [IO.File]::ReadAllBytes("$d\cnc3game.dat"); $b[0x2000] = $b[0x2000] -bxor 1; [IO.File]::WriteAllBytes("$d\cnc3game.dat", $b) }
$before = Snapshot $g; $r = D @('install', '--path', $g, '--yes')
Check ($r.Code -ne 0 -and $r.Out -match 'not a supported version' -and (Same $before (Snapshot $g))) 'unsupported exe: refused, nothing changed'
$g = NewGame 'foreign' { param($d) [IO.File]::WriteAllBytes("$d\d3d9.dll", [Text.Encoding]::ASCII.GetBytes('MZ fake wrapper')) }
$before = Snapshot $g; $r = D @('install', '--path', $g, '--yes')
Check ($r.Code -ne 0 -and $r.Out -match 'another Direct3D 9 wrapper' -and (Same $before (Snapshot $g))) 'foreign d3d9.dll: refused, nothing changed'
$g = NewGame 'dry' $null; $before = Snapshot $g; $r = D @('install', '--path', $g, '--dry-run')
Check ($r.Code -eq 0 -and (Same $before (Snapshot $g))) 'dry run: nothing changed'
$g = NewGame 'laa' { param($d) $b = [IO.File]::ReadAllBytes("$d\cnc3game.dat"); $pe = [BitConverter]::ToInt32($b, 0x3c); $b[$pe + 22] = $b[$pe + 22] -bor 0x20; [IO.File]::WriteAllBytes("$d\cnc3game.dat", $b) }
$before = Snapshot $g; $r = D @('install', '--path', $g, '--yes'); $r2 = D @('uninstall', '--path', $g, '--yes')
Check ($r.Code -eq 0 -and $r2.Code -eq 0 -and (Same $before (Snapshot $g))) 'LAA exe: accepted, folder identical after uninstall'

if (-not (Test-Path $twe)) { Write-Host 'SKIP combined scenarios (TWEngineSetup.exe not built)' }
else {
    # 3. Order A: TWEngine first, then D3D12 (layer becomes TWD3D12.dll, Chain= set).
    $g = NewGame 'twe_then_d3d12' $null; $x = "$g\RetailExe\1.9"; $s0 = Snapshot $g
    $r = T @('install', '--path', $g, '--yes'); Check ($r.Code -eq 0) 'A: TWEngine installed'
    $s1 = Snapshot $g
    $r = D @('install', '--path', $g, '--yes')
    Check ($r.Code -eq 0 -and (Marker "$x\d3d9.dll" 'TWEngine_Version') -and (Marker "$x\TWD3D12.dll" 'TWD3D12_Version')) 'A: D3D12 installed as TWD3D12.dll behind TWEngine'
    Check ((Get-Content "$x\TWEngine.ini" -Raw) -match '(?m)^Chain=TWD3D12.dll') 'A: TWEngine.ini Chain=TWD3D12.dll'
    $r = D @('uninstall', '--path', $g, '--yes')
    Check ($r.Code -eq 0 -and (Same $s1 (Snapshot $g))) 'A1: D3D12 uninstall returns to the TWEngine-only state byte for byte'
    $r = T @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $s0 (Snapshot $g))) 'A1: then TWEngine uninstall restores the original folder'
    # A2: same order, but TWEngine is removed first: the layer must survive as d3d9.dll.
    $g = NewGame 'twe_then_d3d12_b' $null; $x = "$g\RetailExe\1.9"; $s0 = Snapshot $g
    T @('install', '--path', $g, '--yes') | Out-Null; D @('install', '--path', $g, '--yes') | Out-Null
    $r = T @('uninstall', '--path', $g, '--yes')
    Check ($r.Code -eq 0 -and (Marker "$x\d3d9.dll" 'TWD3D12_Version') -and -not (Test-Path "$x\TWEngine.ini")) 'A2: TWEngine uninstall hands the layer back as d3d9.dll'
    $r = D @('status', '--path', $g); Check ($r.Out -match 'layer file: d3d9.dll') 'A2: D3D12 status finds the layer'
    $r = D @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $s0 (Snapshot $g))) 'A2: D3D12 uninstall restores the original folder'

    # 4. Order B: D3D12 first, then TWEngine (TWEngine keeps the layer as d3d9_chained.dll).
    $g = NewGame 'd3d12_then_twe' $null; $x = "$g\RetailExe\1.9"; $s0 = Snapshot $g
    D @('install', '--path', $g, '--yes') | Out-Null; $s1 = Snapshot $g
    $r = T @('install', '--path', $g, '--yes')
    Check ($r.Code -eq 0 -and (Marker "$x\d3d9_chained.dll" 'TWD3D12_Version') -and ((Get-Content "$x\TWEngine.ini" -Raw) -match 'Chain=d3d9_chained.dll')) 'B: TWEngine chains the layer as d3d9_chained.dll'
    $before = Snapshot $g; $r = D @('uninstall', '--path', $g, '--yes')
    Check ($r.Code -ne 0 -and $r.Out -match 'Uninstall TWEngine first' -and (Same $before (Snapshot $g))) 'B1: D3D12 uninstall while chained is refused, nothing changed'
    $r = T @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $s1 (Snapshot $g))) 'B: TWEngine uninstall returns to the D3D12-only state byte for byte'
    $r = D @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $s0 (Snapshot $g))) 'B: D3D12 uninstall restores the original folder'
}
if ($script:fail) { Write-Host "FAILED ($script:fail)"; exit 1 } else { Write-Host 'ALL PASSED'; exit 0 }
