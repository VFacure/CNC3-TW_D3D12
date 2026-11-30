<# Runs the headless tests (build first with build.ps1). Exit code 0 = all passed.
   -Game KW -ProjectRoot <..\CNC3-KW_D3D12>: the Kane's Wrath edition (called by ..\CNC3-KW_D3D12\test.ps1). #>
param([ValidateSet('TW', 'KW')][string]$Game = 'TW', [string]$ProjectRoot)
$ErrorActionPreference = 'Stop'
$proj = if ($ProjectRoot) { (Resolve-Path -LiteralPath $ProjectRoot).Path } else { $PSScriptRoot }
$build = Join-Path $proj 'build'
$failed = 0
Write-Host '== test_proxy.exe'
Push-Location $build; try { & (Join-Path $build 'test_proxy.exe'); if ($LASTEXITCODE -ne 0) { $failed++ } } finally { Pop-Location }
Write-Host '== test_setup.ps1'
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'tests\test_setup.ps1') -Game $Game -ProjectRoot $proj
if ($LASTEXITCODE -ne 0) { $failed++ }
if ($failed) { Write-Host "$failed test group(s) failed"; exit 1 } else { Write-Host 'all tests passed' }
