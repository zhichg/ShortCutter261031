/* Dashboard custom icons inside the program folder are stored relative to it.
   Uses a private folder under tests\.output; no windows, hooks or user files. */
#include "../src/main.h"
AppConfig g_cfg;
int g_enabled = 1;
HINSTANCE g_hInst;
HWND g_hWnd;
HMENU g_hTrayMenu;
int g_dpiScale = 96;
wchar_t g_exeDir[SC_PATH_CAP];
BOOL Config_Save(void) { return TRUE; }
DWORD Config_GetLastError(void) { return 0; }
void SC_ReportError(const wchar_t *operation, DWORD error) { (void)operation; (void)error; }
void Scripts_ScanAndSync(void) { }
void Action_ExecuteCommand(int id) { (void)id; }
#include "../src/dashboard.c"
#include "../src/pinyin.c"

static int failures;
static void Check(int passed, const char *what)
{
    printf("%s: %s\n", passed ? "PASS" : "FAIL", what);
    if (!passed) failures++;
}

static int Stored(const wchar_t *chosen, const wchar_t *expected)
{
    return !wcscmp(Dash_IconPathForStorage(chosen), expected);
}

static int Resolved(const char *stored, const char *expected)
{
    char resolved[SC_PATH_CAP];
    Dash_IconSourcePath(stored, resolved, sizeof(resolved));
    return !strcmp(resolved, expected);
}

int main(void)
{
    lstrcpyW(g_exeDir, L"D:\\Apps\\ShortCutter");
    Check(Stored(L"D:\\Apps\\ShortCutter\\icons\\ChatGPT.ico", L"icons\\ChatGPT.ico"),
          "an icon inside the program folder is stored relative to it");
    Check(Stored(L"d:\\apps\\shortcutter\\icons\\Claude.ico", L"icons\\Claude.ico"),
          "folder matching ignores letter case");
    Check(Stored(L"D:\\Apps\\ShortCutterOld\\icons\\a.ico", L"D:\\Apps\\ShortCutterOld\\icons\\a.ico"),
          "a sibling folder with a longer name keeps its full path");
    Check(Stored(L"C:\\Other\\a.ico", L"C:\\Other\\a.ico"), "icons elsewhere keep their full path");
    Check(Resolved("icons\\ChatGPT.ico", "D:\\Apps\\ShortCutter\\icons\\ChatGPT.ico"),
          "a relative icon path resolves against the program folder");
    Check(Resolved("C:\\Other\\a.ico", "C:\\Other\\a.ico") && Resolved("\\\\server\\share\\a.ico", "\\\\server\\share\\a.ico") &&
          Resolved("%SystemRoot%\\system32\\shell32.dll", "%SystemRoot%\\system32\\shell32.dll") && Resolved("", ""),
          "drive, network and environment-variable paths are used as written");

    /* A real relative icon loads through the same code as the Dashboard worker. */
    wchar_t output[SC_PATH_CAP], icons[SC_PATH_CAP], target[SC_PATH_CAP], source[SC_PATH_CAP];
    GetFullPathNameW(L"tests\\.output", SC_PATH_CAP, output, NULL);
    CreateDirectoryW(output, NULL);
    swprintf(g_exeDir, SC_PATH_CAP, L"%ls\\iconpath-%lu", output, GetCurrentProcessId());
    swprintf(icons, SC_PATH_CAP, L"%ls\\icons", g_exeDir);
    swprintf(target, SC_PATH_CAP, L"%ls\\app.ico", icons);
    GetFullPathNameW(L"src\\app.ico", SC_PATH_CAP, source, NULL);
    CreateDirectoryW(g_exeDir, NULL);
    CreateDirectoryW(icons, NULL);
    int copied = CopyFileW(source, target, FALSE);
    char resolved[SC_PATH_CAP];
    Dash_IconSourcePath("icons\\app.ico", resolved, sizeof(resolved));
    HICON icon = copied ? Dash_GetIconFromUtf8Path(resolved, 48) : NULL;
    Check(icon != NULL, "a relative icon in the program's icons folder loads");
    if (icon) DestroyIcon(icon);
    DeleteFileW(target);
    RemoveDirectoryW(icons);
    RemoveDirectoryW(g_exeDir);

    printf("RESULT failures=%d\n", failures);
    return failures ? 1 : 0;
}
