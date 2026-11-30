param([string]$LogDirectory)
$ErrorActionPreference = 'Stop'
$projectDir = Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'toolchain.ps1')
$testCompiler = Get-ShortCutterTestCompiler
if (-not $env:MINGW) { $env:MINGW = Split-Path (Split-Path $testCompiler -Parent) -Parent }
$testLogDir = if ($LogDirectory) { [IO.Path]::GetFullPath($LogDirectory) } else { Join-Path $PSScriptRoot '.output\logs' }
New-Item -ItemType Directory -Path $testLogDir -Force | Out-Null
$failed = @()
Push-Location $projectDir
try {
    foreach ($suite in 'config-safety','dashboard-folders','dashboard-quick-input','dashboard-multiselect','dashboard-response',
                       'gesture-zones','key-record','command-choice','scan-search','settings-input','settings-scroll','settings-tabs') {
        try {
            & (Join-Path $PSScriptRoot "run-$suite.ps1") *> (Join-Path $testLogDir "$suite.log")
            if ($LASTEXITCODE -ne 0) { throw "exit code $LASTEXITCODE" }
            Write-Output "PASS: $suite"
        } catch {
            $failed += $suite
            Write-Output "FAIL: $suite ($($_.Exception.Message)); see $testLogDir\$suite.log"
        }
    }
    foreach ($fixture in 'actions_resilience','actions_activation','actions_foreground','actions_input_thread','actions_hotkey',
                         'settings_resilience','gesture_resilience','gesture_dispatch','gesture_trail_test',
                         'dashboard_input_safety','dashboard_focus_lifecycle','dashboard_search_test','dashboard_icon_path_test',
                         'script_sync_test','config_fastload_test','skin_contrast_test') {
        $binary = Join-Path $PSScriptRoot "$fixture.exe"
        $log = Join-Path $testLogDir "$fixture.log"
        try {
            & $testCompiler -static -Os -Wall -Wextra -Werror -o $binary "tests/$fixture.c" `
                -lcomctl32 -lgdi32 -luser32 -lkernel32 -lshell32 -limm32 -lole32 -ldwmapi -luuid -lcomdlg32 -ladvapi32 -luxtheme `
                *> $log
            if ($LASTEXITCODE -ne 0) { throw 'compilation failed' }
            Invoke-ShortCutterTest $binary *>> $log
            if ($LASTEXITCODE -ne 0) { throw "exit code $LASTEXITCODE" }
            if ($fixture -eq 'gesture_dispatch') {
                Invoke-ShortCutterTest $binary 'right' *>> $log
                if ($LASTEXITCODE -ne 0) { throw 'right-button check failed' }
            }
            Write-Output "PASS: $fixture"
        } catch {
            $failed += $fixture
            Write-Output "FAIL: $fixture ($($_.Exception.Message)); see $log"
        } finally {
            if (Test-Path -LiteralPath $binary) { Remove-Item -LiteralPath $binary }
        }
    }
} finally { Pop-Location }
if ($failed.Count) {
    Write-Output "FAILED: $($failed -join ', ')"
    exit 1
}
Write-Output 'All suites passed.'
