<# Runs the headless tests (build first with build.ps1). Exit code 0 = all passed. #>
$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot 'build'
$failed = 0
Write-Host '== test_proxy.exe'
Push-Location $build; try { & (Join-Path $build 'test_proxy.exe'); if ($LASTEXITCODE -ne 0) { $failed++ } } finally { Pop-Location }
Write-Host '== test_setup.ps1'
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'tests\test_setup.ps1')
if ($LASTEXITCODE -ne 0) { $failed++ }
if ($failed) { Write-Host "$failed test group(s) failed"; exit 1 } else { Write-Host 'all tests passed' }
