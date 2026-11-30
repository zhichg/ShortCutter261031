function Get-ShortCutterTestCompiler {
    if ($env:MINGW) {
        $configuredCompiler = Join-Path $env:MINGW 'bin\gcc.exe'
        if (Test-Path -LiteralPath $configuredCompiler) { return $configuredCompiler }
    }
    $availableCompiler = Get-Command gcc.exe -ErrorAction SilentlyContinue
    if ($availableCompiler) { return $availableCompiler.Source }
    $workspaceCompiler = 'D:\7-AIWorkspace\tools\mingw64\bin\gcc.exe'
    if (Test-Path -LiteralPath $workspaceCompiler) { return $workspaceCompiler }
    throw 'MinGW GCC was not found. Set MINGW for this process or add GCC to PATH.'
}

# Test programs open real windows. They run on a separate desktop that is never
# shown, so the windows stay off the screen, cannot take the foreground and
# get none of the user's mouse or keyboard input. Set SHORTCUTTER_TESTS_VISIBLE=1
# to watch them on the normal desktop instead. Output and $LASTEXITCODE are
# those of the test program either way.
function Invoke-ShortCutterTest {
    param([Parameter(Mandatory = $true)][string]$Program, [string[]]$Arguments = @())
    if ($env:SHORTCUTTER_TESTS_VISIBLE) { & $Program @Arguments; return }
    $source = Join-Path $PSScriptRoot 'hidden_desktop.c'
    $launcher = Join-Path $PSScriptRoot '.output\hidden-desktop.exe'
    if (-not (Test-Path -LiteralPath $launcher) -or
        (Get-Item -LiteralPath $launcher).LastWriteTime -lt (Get-Item -LiteralPath $source).LastWriteTime) {
        New-Item -ItemType Directory -Force -Path (Split-Path $launcher -Parent) | Out-Null
        & (Get-ShortCutterTestCompiler) -static -Os -Wall -Wextra -o $launcher $source -luser32 -lkernel32
        if ($LASTEXITCODE -ne 0) { throw 'The hidden-desktop launcher did not compile.' }
    }
    & $launcher $Program @Arguments
}
