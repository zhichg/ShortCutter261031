param([switch]$Preview)
$ErrorActionPreference = 'Stop'
$projectDir = Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'toolchain.ps1')
$compiler = Get-ShortCutterTestCompiler
Push-Location $projectDir
try {
    $resource = @()
    if ($Preview) {
        # Previews link the program's manifest so controls render as users see them.
        $outputDir = Join-Path $PSScriptRoot '.output'
        New-Item -ItemType Directory -Force -Path $outputDir | Out-Null
        $resourceObject = Join-Path $outputDir 'dashboard-preview-resource.o'
        & (Join-Path (Split-Path $compiler -Parent) 'windres.exe') 'src/resource.rc' -o $resourceObject
        if ($LASTEXITCODE -ne 0) { throw 'Preview resource compilation failed.' }
        $resource = @($resourceObject)
    }
    & $compiler -static -Os -Wall -Wextra -o tests/dashboard_folders.exe `
        tests/dashboard_folders.c src/ui.c @resource -lcomctl32 -lgdi32 -luser32 -lkernel32 `
        -lshell32 -limm32 -lole32 -ldwmapi -luuid -lcomdlg32 -ladvapi32 -luxtheme
    if ($LASTEXITCODE -ne 0) { throw 'Dashboard folder test compilation failed.' }
    if ($Preview) { & .\tests\dashboard_folders.exe --preview }
    else { Invoke-ShortCutterTest .\tests\dashboard_folders.exe }
    if ($LASTEXITCODE -ne 0) { throw 'Dashboard folder test failed.' }
} finally {
    foreach ($testFile in 'dashboard_folders.exe', 'dashboard-test.ini', 'dashboard-test.ini.bak') {
        $testPath = Join-Path $PSScriptRoot $testFile
        if (Test-Path -LiteralPath $testPath) { Remove-Item -LiteralPath $testPath }
    }
    Pop-Location
}
