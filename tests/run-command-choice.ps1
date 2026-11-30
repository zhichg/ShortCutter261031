$ErrorActionPreference = 'Stop'
$projectDir = Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'toolchain.ps1')
$compiler = Get-ShortCutterTestCompiler
$outputDir = Join-Path $PSScriptRoot '.output'
New-Item -ItemType Directory -Force -Path $outputDir | Out-Null
Push-Location $projectDir
try {
    # The program's manifest selects the combo box users get; the test needs the same one.
    $resource = Join-Path $outputDir 'command-choice-resource.o'
    & (Join-Path (Split-Path $compiler -Parent) 'windres.exe') 'src/resource.rc' -o $resource
    if ($LASTEXITCODE -ne 0) { throw 'Command choice test resource compilation failed.' }
    $executable = Join-Path $outputDir 'command-choice-test.exe'
    & $compiler -static -Os -Wall -Wextra -o $executable `
        'tests/command_choice_test.c' 'src/main.c' 'src/config.c' 'src/gesture.c' `
        'src/actions.c' 'src/dashboard.c' 'src/quick_input.c' $resource `
        -lcomctl32 -lgdi32 -luser32 -lkernel32 -lshell32 -limm32 -ladvapi32 `
        -lole32 -ldwmapi -luuid -luxtheme -lcomdlg32
    if ($LASTEXITCODE -ne 0) { throw 'Command choice test compilation failed.' }
    Invoke-ShortCutterTest $executable
    if ($LASTEXITCODE -ne 0) { throw 'Command choice tests failed.' }
} finally {
    Pop-Location
}
