$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'toolchain.ps1')
$compiler = if ($env:MINGW) { Join-Path $env:MINGW 'bin\gcc.exe' } else { 'gcc' }
$resourceCompiler = if ($env:MINGW) { Join-Path $env:MINGW 'bin\windres.exe' } else { 'windres' }
$outputDir = Join-Path $PSScriptRoot '.output'
New-Item -ItemType Directory -Force -Path $outputDir | Out-Null
$executable = Join-Path $outputDir 'settings-input-test.exe'
Push-Location $projectRoot
try {
    $resource = Join-Path $outputDir 'settings-input-resource.o'
    & $resourceCompiler 'src/resource.rc' -o $resource
    if ($LASTEXITCODE -ne 0) { throw 'Settings input test resource compilation failed.' }
    & $compiler -static -Os -Wall -Wextra -o $executable `
        'tests/settings_input_test.c' 'src/main.c' 'src/config.c' `
        'src/actions.c' 'src/dashboard.c' 'src/quick_input.c' $resource `
        -lcomctl32 -lgdi32 -luser32 -lkernel32 -lshell32 -limm32 -ladvapi32 `
        -lole32 -ldwmapi -luuid -luxtheme -lcomdlg32
    if ($LASTEXITCODE -ne 0) { throw 'Settings input test compilation failed.' }
    Invoke-ShortCutterTest $executable
    if ($LASTEXITCODE -ne 0) { throw 'Settings input tests failed.' }
} finally {
    Pop-Location
}
