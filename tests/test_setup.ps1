<#
  TWD3D12Setup scenarios on throw-away fake game folders (build\setup_run\), alone and together with
  TWEngineSetup (..\CNC3-TW_Engine_Improvements\build\TWEngineSetup.exe) in both install orders.
  Each scenario snapshots every file (name + SHA-256) and requires the exact snapshot after the
  uninstalls. Needs the engine image in the engine project's sandbox (-Game TW: cnc3game.dat, KW: cnc3ep1.dat).
#>
param([ValidateSet('TW', 'KW')][string]$Game = 'TW', [string]$ProjectRoot, [string]$EngineImage)
$ErrorActionPreference = 'Stop'
if (-not $ProjectRoot) { $ProjectRoot = Split-Path -Parent $PSScriptRoot }
$root = $ProjectRoot
if ($Game -eq 'KW') { $prod = 'KWD3D12'; $eng = 'KWEngine'; $engProj = 'CNC3-KW_Engine_Improvements'; $exe = 'cnc3ep1.dat'; $sub = 'RetailExe\1.2'; $sub2 = 'RetailExe\1.3' }
else { $prod = 'TWD3D12'; $eng = 'TWEngine'; $engProj = 'CNC3-TW_Engine_Improvements'; $exe = 'cnc3game.dat'; $sub = 'RetailExe\1.9'; $sub2 = 'RetailExe\1.10' }
$setup = Join-Path $root "build\${prod}Setup.exe"
$twe = Join-Path $root "..\$engProj\build\${eng}Setup.exe"
$engine = Join-Path $root "..\$engProj\sandbox\exe\$exe"
if ($EngineImage) { $engine = $EngineImage }   # any build of the game file, e.g. <game>\RetailExe\1.10\cnc3game.dat
if (-not (Test-Path $engine)) { Write-Host "SKIP no engine image ($engine)"; exit 0 }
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
    $exeDir = Join-Path $g $sub; New-Item -ItemType Directory -Force $exeDir | Out-Null
    Copy-Item $engine (Join-Path $exeDir $exe)
    Set-Content -LiteralPath (Join-Path $exeDir 'config.txt') -Value 'add-big *.big'
    if ($prep) { & $prep $exeDir }
    return $g
}
function D([string[]]$a) { $out = & $setup @a 2>&1 | Out-String; return @{ Code = $LASTEXITCODE; Out = $out } }
function T([string[]]$a) { $out = & $twe @a 2>&1 | Out-String; return @{ Code = $LASTEXITCODE; Out = $out } }
function Marker($p, $m) { (Test-Path $p) -and ([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($p)) -match $m) }

# 1. Alone: clean install puts the layer in as d3d9.dll; uninstall restores the folder exactly.
$g = NewGame 'alone' $null; $x = "$g\$sub"; $before = Snapshot $g
$r = D @('install', '--path', $g, '--yes'); Check ($r.Code -eq 0) 'alone: install exit 0'
Check ((Marker "$x\d3d9.dll" "${prod}_Version") -and (Test-Path "$x\$prod.ini") -and (Test-Path "$x\$prod.install.txt")) 'alone: layer is d3d9.dll, ini and manifest present'
$r = D @('status', '--path', $g); Check ($r.Code -eq 0 -and $r.Out -match "${prod}: installed") 'alone: status installed + supported'
$r = D @('install', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and $r.Out -match 'installed again') 'alone: reinstall works'
$r = D @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0) 'alone: uninstall exit 0'
Check (Same $before (Snapshot $g)) 'alone: folder identical after uninstall'

# 2. Any build installs (a byte changed: an untested build); a file that is not an executable is refused.
$g = NewGame 'untested' { param($d) $b = [IO.File]::ReadAllBytes("$d\$exe"); $b[0x2000] = $b[0x2000] -bxor 1; [IO.File]::WriteAllBytes("$d\$exe", $b) }
$before = Snapshot $g; $r = D @('install', '--path', $g, '--yes')
Check ($r.Code -eq 0 -and $r.Out -match 'not one of the builds tested' -and (Marker "$g\$sub\d3d9.dll" "${prod}_Version")) 'untested build: installed, with a note'
$r = D @('status', '--path', $g); Check ($r.Code -eq 0 -and $r.Out -match 'not tested yet') 'untested build: status exit 0'
$r = D @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $before (Snapshot $g))) 'untested build: uninstall restores the folder'
$g = NewGame 'notexe' { param($d) [IO.File]::WriteAllBytes("$d\$exe", [Text.Encoding]::ASCII.GetBytes('not an executable')) }
$before = Snapshot $g; $r = D @('install', '--path', $g, '--yes')
Check ($r.Code -ne 0 -and $r.Out -match 'not a 32-bit Windows executable' -and (Same $before (Snapshot $g))) 'not an executable: refused, nothing changed'
$g = NewGame 'foreign' { param($d) [IO.File]::WriteAllBytes("$d\d3d9.dll", [Text.Encoding]::ASCII.GetBytes('MZ fake wrapper')) }
$before = Snapshot $g; $r = D @('install', '--path', $g, '--yes')
Check ($r.Code -ne 0 -and $r.Out -match 'another Direct3D 9 wrapper' -and (Same $before (Snapshot $g))) 'foreign d3d9.dll: refused, nothing changed'
$g = NewGame 'dry' $null; $before = Snapshot $g; $r = D @('install', '--path', $g, '--dry-run')
Check ($r.Code -eq 0 -and (Same $before (Snapshot $g))) 'dry run: nothing changed'
$g = NewGame 'laa' { param($d) $b = [IO.File]::ReadAllBytes("$d\$exe"); $pe = [BitConverter]::ToInt32($b, 0x3c); $b[$pe + 22] = $b[$pe + 22] -bor 0x20; [IO.File]::WriteAllBytes("$d\$exe", $b) }
$before = Snapshot $g; $r = D @('install', '--path', $g, '--yes'); $r2 = D @('uninstall', '--path', $g, '--yes')
Check ($r.Code -eq 0 -and $r2.Code -eq 0 -and (Same $before (Snapshot $g))) 'LAA exe: accepted, folder identical after uninstall'

# 2b. Both build folders (classic and the 2025 update): the game folder covers both, one record each; a
#     RetailExe\<build> folder given alone covers only itself.
$g = NewGame 'two_builds' { param($d) $u = Join-Path (Split-Path (Split-Path $d)) $sub2; New-Item -ItemType Directory -Force $u | Out-Null; Copy-Item "$d\$exe" "$u\$exe" }
$before = Snapshot $g; $r = D @('install', '--path', $g, '--yes')
Check ($r.Code -eq 0 -and (Marker "$g\$sub\d3d9.dll" "${prod}_Version") -and (Marker "$g\$sub2\d3d9.dll" "${prod}_Version") -and (Test-Path "$g\$sub2\$prod.install.txt")) 'two builds: installed in both folders'
$r = D @('status', '--path', $g); Check ($r.Code -eq 0 -and ([regex]::Matches($r.Out, "${prod}: installed")).Count -eq 2) 'two builds: status lists both installed'
$r = D @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $before (Snapshot $g))) 'two builds: uninstall restores both folders'
$r = D @('install', '--path', "$g\$sub2", '--yes')
Check ($r.Code -eq 0 -and (Marker "$g\$sub2\d3d9.dll" "${prod}_Version") -and -not (Test-Path "$g\$sub\d3d9.dll")) 'two builds: a RetailExe folder given alone gets the layer alone'
$r = D @('uninstall', '--path', "$g\$sub2", '--yes'); Check ($r.Code -eq 0 -and (Same $before (Snapshot $g))) 'two builds: and its uninstall restores it'

if (-not (Test-Path $twe)) { Write-Host 'SKIP combined scenarios (TWEngineSetup.exe not built)' }
else {
    # 3. Order A: TWEngine first, then D3D12 (layer becomes TWD3D12.dll, Chain= set).
    $g = NewGame 'twe_then_d3d12' $null; $x = "$g\$sub"; $s0 = Snapshot $g
    $r = T @('install', '--path', $g, '--yes'); Check ($r.Code -eq 0) 'A: TWEngine installed'
    $s1 = Snapshot $g
    $r = D @('install', '--path', $g, '--yes')
    Check ($r.Code -eq 0 -and (Marker "$x\d3d9.dll" "${eng}_Version") -and (Marker "$x\$prod.dll" "${prod}_Version")) 'A: D3D12 installed as TWD3D12.dll behind TWEngine'
    Check ((Get-Content "$x\$eng.ini" -Raw) -match "(?m)^Chain=$prod.dll") 'A: TWEngine.ini Chain=TWD3D12.dll'
    $r = D @('uninstall', '--path', $g, '--yes')
    Check ($r.Code -eq 0 -and (Same $s1 (Snapshot $g))) 'A1: D3D12 uninstall returns to the TWEngine-only state byte for byte'
    $r = T @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $s0 (Snapshot $g))) 'A1: then TWEngine uninstall restores the original folder'
    # A2: same order, but TWEngine is removed first: the layer must survive as d3d9.dll.
    $g = NewGame 'twe_then_d3d12_b' $null; $x = "$g\$sub"; $s0 = Snapshot $g
    T @('install', '--path', $g, '--yes') | Out-Null; D @('install', '--path', $g, '--yes') | Out-Null
    $r = T @('uninstall', '--path', $g, '--yes')
    Check ($r.Code -eq 0 -and (Marker "$x\d3d9.dll" "${prod}_Version") -and -not (Test-Path "$x\$eng.ini")) 'A2: TWEngine uninstall hands the layer back as d3d9.dll'
    $r = D @('status', '--path', $g); Check ($r.Out -match 'layer file: d3d9.dll') 'A2: D3D12 status finds the layer'
    $r = D @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $s0 (Snapshot $g))) 'A2: D3D12 uninstall restores the original folder'

    # 4. Order B: D3D12 first, then TWEngine (TWEngine keeps the layer as d3d9_chained.dll).
    $g = NewGame 'd3d12_then_twe' $null; $x = "$g\$sub"; $s0 = Snapshot $g
    D @('install', '--path', $g, '--yes') | Out-Null; $s1 = Snapshot $g
    $r = T @('install', '--path', $g, '--yes')
    Check ($r.Code -eq 0 -and (Marker "$x\d3d9_chained.dll" "${prod}_Version") -and ((Get-Content "$x\$eng.ini" -Raw) -match 'Chain=d3d9_chained.dll')) 'B: TWEngine chains the layer as d3d9_chained.dll'
    $before = Snapshot $g; $r = D @('uninstall', '--path', $g, '--yes')
    Check ($r.Code -ne 0 -and $r.Out -match "Uninstall $eng first" -and (Same $before (Snapshot $g))) 'B1: D3D12 uninstall while chained is refused, nothing changed'
    $r = T @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $s1 (Snapshot $g))) 'B: TWEngine uninstall returns to the D3D12-only state byte for byte'
    $r = D @('uninstall', '--path', $g, '--yes'); Check ($r.Code -eq 0 -and (Same $s0 (Snapshot $g))) 'B: D3D12 uninstall restores the original folder'
}
if ($script:fail) { Write-Host "FAILED ($script:fail)"; exit 1 } else { Write-Host 'ALL PASSED'; exit 0 }
