/* Runs a test program on a separate desktop that is never shown, so the
   windows it opens stay off the screen, cannot take the foreground and receive
   none of the user's mouse or keyboard input.

       hidden-desktop.exe <program> [arguments...]

   Output and the exit code pass through. The desktop goes away when the last
   program on it has ended. A program on such a desktop is never the foreground
   window, so checks that need the real foreground still run on the visible
   desktop. */
#include <windows.h>
#include <stdio.h>

/* The command line after this program's own name, quoting untouched. */
static wchar_t *Remainder(wchar_t *line)
{
    int quoted = 0;
    for (; *line && (quoted || (*line != L' ' && *line != L'\t')); line++)
        if (*line == L'"') quoted = !quoted;
    while (*line == L' ' || *line == L'\t') line++;
    return line;
}

int main(void)
{
    wchar_t *command = Remainder(GetCommandLineW());
    if (!*command) { fputs("usage: hidden-desktop <program> [arguments...]\n", stderr); return 2; }
    wchar_t name[64], target[96];
    swprintf(name, 64, L"ShortCutterTests-%lu", GetCurrentProcessId());
    swprintf(target, 96, L"WinSta0\\%ls", name);
    HDESK desktop = CreateDesktopW(name, NULL, NULL, 0, GENERIC_ALL, NULL);
    if (!desktop) { fprintf(stderr, "hidden-desktop: CreateDesktop failed (%lu)\n", GetLastError()); return 2; }
    STARTUPINFOW startup = {0};
    startup.cb = sizeof(startup);
    startup.lpDesktop = target;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION process = {0};
    DWORD code = 2;
    if (CreateProcessW(NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process)) {
        WaitForSingleObject(process.hProcess, INFINITE);
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    } else {
        fprintf(stderr, "hidden-desktop: could not start the program (%lu)\n", GetLastError());
    }
    CloseDesktop(desktop);
    return (int)code;
}
