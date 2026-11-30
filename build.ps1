<#
.SYNOPSIS
    Builds TWD3D12 (build\d3d9.dll), its tests and the installer build\TWD3D12Setup.exe with Zig 0.13.0.
    -Game KW -ProjectRoot <..\CNC3-KW_D3D12>: the Kane's Wrath edition KWD3D12 from the same source
    (-DTWD_GAME_KW); outputs go to that project. -Release also publishes dist\<product>-<version>
    (immutable once it exists); without it the package goes to dist-dev\ only.
    Reproducible: PE and debug-directory timestamps are zeroed; two builds are byte-identical.
.PARAMETER ZigPath
    zig.exe. Defaults to ZIG_EXE, then the copy vendored by the sibling Minimap_Rotator project, then PATH.
#>
param([string]$ZigPath, [switch]$Release, [ValidateSet('TW', 'KW')][string]$Game = 'TW', [string]$ProjectRoot)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$proj = if ($ProjectRoot) { (Resolve-Path -LiteralPath $ProjectRoot).Path } else { $root }
$prod = if ($Game -eq 'KW') { 'KWD3D12' } else { 'TWD3D12' }
if (-not $ZigPath) { $ZigPath = $env:ZIG_EXE }
if (-not $ZigPath) {
    $vendored = Join-Path $root '..\Minimap_Rotator\tools\compiler\zig-windows-x86_64-0.13.0\zig.exe'
    if (Test-Path -LiteralPath $vendored) { $ZigPath = (Resolve-Path -LiteralPath $vendored).Path }
}
if (-not $ZigPath) { $c = Get-Command zig -ErrorAction SilentlyContinue; if ($c) { $ZigPath = $c.Source } }
if (-not $ZigPath -or -not (Test-Path -LiteralPath $ZigPath)) { throw 'Zig 0.13.0 not found: pass -ZigPath or set ZIG_EXE.' }
if ((& $ZigPath version) -ne '0.13.0') { throw 'Zig 0.13.0 is required.' }

$build = Join-Path $proj 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$flags = @('-target', 'x86-windows-gnu', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-unused-parameter', '-I', (Join-Path $root 'src'))
if ($Game -eq 'KW') { $flags += '-DTWD_GAME_KW' }
$def = Join-Path $root 'src\d3d9.def'
if ($Game -eq 'KW') {
    $def = Join-Path $build 'd3d9_kw.def'
    (Get-Content -Raw (Join-Path $root 'src\d3d9.def')).Replace('TWD3D12_Version=', 'KWD3D12_Version=') | Set-Content -NoNewline -Encoding ascii $def
}

function Clear-PeTimestamps([string]$Path) {
    $b = [IO.File]::ReadAllBytes($Path)
    $pe = [BitConverter]::ToInt32($b, 0x3c)
    [Array]::Clear($b, $pe + 8, 4)
    $opt = $pe + 24; $nsec = [BitConverter]::ToUInt16($b, $pe + 6); $optSize = [BitConverter]::ToUInt16($b, $pe + 20)
    $dbgRva = [BitConverter]::ToUInt32($b, $opt + 96 + 6 * 8); $dbgSize = [BitConverter]::ToUInt32($b, $opt + 96 + 6 * 8 + 4)
    if ($dbgRva) {
        for ($i = 0; $i -lt $nsec; $i++) {
            $s = $opt + $optSize + 40 * $i
            $va = [BitConverter]::ToUInt32($b, $s + 12); $vs = [BitConverter]::ToUInt32($b, $s + 8); $raw = [BitConverter]::ToUInt32($b, $s + 20)
            if ($dbgRva -ge $va -and $dbgRva -lt $va + $vs) {
                $off = $raw + ($dbgRva - $va)
                for ($e = 0; $e -lt $dbgSize; $e += 28) {
                    [Array]::Clear($b, $off + $e + 4, 4)
                    # CodeView (type 2) entry: the linker derives the PDB GUID from a hash that includes the
                    # link timestamp, so it differs per build; zero the GUID (RSDS signature + 16 bytes).
                    if ([BitConverter]::ToUInt32($b, $off + $e + 12) -eq 2) {
                        $p = [BitConverter]::ToUInt32($b, $off + $e + 24)
                        if ($p -gt 0 -and [BitConverter]::ToUInt32($b, $p) -eq 0x53445352) { [Array]::Clear($b, $p + 4, 16) }
                    }
                }
            }
        }
    }
    [IO.File]::WriteAllBytes($Path, $b)
}

$dll = Join-Path $build 'd3d9.dll'
& $ZigPath cc @flags -shared (Join-Path $root 'src\proxy.c') $def -o $dll
if ($LASTEXITCODE -ne 0) { throw "$prod build failed." }
Clear-PeTimestamps $dll

& $ZigPath cc @flags (Join-Path $root 'tests\test_proxy.c') -luser32 -o (Join-Path $build 'test_proxy.exe')
if ($LASTEXITCODE -ne 0) { throw 'Test build failed.' }
& $ZigPath cc @flags (Join-Path $root 'tests\probe_9on12.c') -luser32 -o (Join-Path $build 'probe_9on12.exe')
if ($LASTEXITCODE -ne 0) { throw 'Probe build failed.' }

# Installer: setup stub + appended payload. Layout: files, then a table of 136-byte entries
# (name[64], offset u32, size u32, sha256 hex[64]), then count u32, table offset u32, "TWDPAYL1".
$stub = Join-Path $build 'setup_stub.exe'
& $ZigPath cc @flags -municode (Join-Path $root 'src\setup.c') (Join-Path $root 'src\identity.c') -ladvapi32 -o $stub
if ($LASTEXITCODE -ne 0) { throw 'Setup build failed.' }
Clear-PeTimestamps $stub
$files = @(@{ Name = 'd3d9.dll'; Path = $dll }, @{ Name = "$prod.ini"; Path = (Join-Path $proj "kits\$prod.ini") })
$ms = New-Object IO.MemoryStream
$stubBytes = [IO.File]::ReadAllBytes($stub); $ms.Write($stubBytes, 0, $stubBytes.Length)
$table = New-Object IO.MemoryStream
foreach ($f in $files) {
    $data = [IO.File]::ReadAllBytes($f.Path); $off = [uint32]$ms.Length; $ms.Write($data, 0, $data.Length)
    $sha = (Get-FileHash -Algorithm SHA256 $f.Path).Hash.ToLowerInvariant()
    $name = New-Object byte[] 64; $nb = [Text.Encoding]::ASCII.GetBytes($f.Name); [Array]::Copy($nb, $name, $nb.Length)
    $table.Write($name, 0, 64)
    $table.Write([BitConverter]::GetBytes($off), 0, 4); $table.Write([BitConverter]::GetBytes([uint32]$data.Length), 0, 4)
    $sb = [Text.Encoding]::ASCII.GetBytes($sha); $table.Write($sb, 0, 64)
}
$tableOff = [uint32]$ms.Length; $tb = $table.ToArray(); $ms.Write($tb, 0, $tb.Length)
$ms.Write([BitConverter]::GetBytes([uint32]$files.Count), 0, 4); $ms.Write([BitConverter]::GetBytes($tableOff), 0, 4)
$magic = [Text.Encoding]::ASCII.GetBytes('TWDPAYL1'); $ms.Write($magic, 0, 8)
[IO.File]::WriteAllBytes((Join-Path $build "${prod}Setup.exe"), $ms.ToArray())

# Player package: dist-dev\<product>-<version>\ with the installer, readme and checksums; with -Release also
# dist\<product>-<version>, immutable once it exists.
$ver = (Select-String -Path (Join-Path $root 'src\twd3d12.h') -Pattern "TWD_${Game}_VERSION ""([^""]+)""").Matches[0].Groups[1].Value
$pkg = Join-Path $proj "dist-dev\$prod-$ver"
if (Test-Path $pkg) { Remove-Item -Recurse -Force $pkg }
New-Item -ItemType Directory -Force -Path $pkg | Out-Null
Copy-Item -Force (Join-Path $build "${prod}Setup.exe") $pkg
Copy-Item -Force (Join-Path $proj "README-$prod.txt") $pkg
Get-ChildItem $pkg -File | Where-Object Name -ne 'SHA256SUMS.txt' | ForEach-Object {
    "{0}  {1}" -f (Get-FileHash -Algorithm SHA256 $_.FullName).Hash.ToLowerInvariant(), $_.Name } |
    Set-Content -Encoding ascii (Join-Path $pkg 'SHA256SUMS.txt')
foreach ($f in @($dll, (Join-Path $build "${prod}Setup.exe"))) {
    "{0}  {1}" -f (Split-Path -Leaf $f), (Get-FileHash -Algorithm SHA256 $f).Hash.ToLowerInvariant()
}
if ($Release) {
    $rel = Join-Path $proj "dist\$prod-$ver"
    if (Test-Path $rel) {
        if ((Get-Content -Raw (Join-Path $rel 'SHA256SUMS.txt')) -ne (Get-Content -Raw (Join-Path $pkg 'SHA256SUMS.txt'))) {
            throw "dist\$prod-$ver exists and differs from this build: a released version is immutable; bump TWD_${Game}_VERSION." }
        "dist\$prod-$ver unchanged (identical rebuild)"
    } else { New-Item -ItemType Directory -Force -Path (Split-Path $rel) | Out-Null; Copy-Item -Recurse $pkg $rel; "published dist\$prod-$ver" }
}
