/* The one-pass configuration reader must load exactly what the Windows INI
   parser loads. Works in a private folder under tests\.output. An optional
   argument names an existing ShortCutter.ini to compare read-only. */
#include "../src/main.h"
#include <stdlib.h>

AppConfig g_cfg;
int g_enabled = 1, g_dpiScale = 96;
HINSTANCE g_hInst; HWND g_hWnd; HMENU g_hTrayMenu;
wchar_t g_exeDir[SC_PATH_CAP];
static wchar_t g_iniPath[SC_PATH_CAP];
const wchar_t *GetExeDir(void) { return g_exeDir; }
const wchar_t *GetIniPath(void) { return g_iniPath; }
static int g_positions[MAX_DOCK_ITEMS];
static char g_history[MAX_USAGE_HIST][SC_NAME_CAP];
static int g_historyCount;
void Dashboard_SetDockPos(int index, int position) { if (index >= 0 && index < MAX_DOCK_ITEMS) g_positions[index] = position; }
int Dashboard_GetDockPos(int index) { return index >= 0 && index < MAX_DOCK_ITEMS ? g_positions[index] : 0; }
void Dashboard_ClearHist(void) { g_historyCount = 0; memset(g_history, 0, sizeof(g_history)); }
void Dashboard_AddHistItem(const char *name)
{ if (g_historyCount < MAX_USAGE_HIST) lstrcpynA(g_history[g_historyCount++], name, SC_NAME_CAP); }
int Dashboard_GetHistCount(void) { return g_historyCount; }
const char *Dashboard_GetHistItem(int index) { return index >= 0 && index < g_historyCount ? g_history[index] : NULL; }
#include "../src/config.c"

static int failures;
static void Check(int passed, const char *what)
{
    printf("%s: %s\n", passed ? "PASS" : "FAIL", what);
    if (!passed) failures++;
}

typedef struct {
    AppConfig config;
    int positions[MAX_DOCK_ITEMS];
    char history[MAX_USAGE_HIST][SC_NAME_CAP];
    int historyCount;
    DWORD error;
} Loaded;
static Loaded g_windows, g_fast;

static void Capture(Loaded *loaded)
{
    loaded->config = g_cfg;
    memcpy(loaded->positions, g_positions, sizeof(g_positions));
    memcpy(loaded->history, g_history, sizeof(g_history));
    loaded->historyCount = g_historyCount;
    loaded->error = Config_GetLastError();
}

/* Returns 1 when both parsers agree; *fast reports whether the one-pass reader served the load. */
static int LoadBoth(int *fast, double *windowsMs, double *fastMs)
{
    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    g_iniFastDisabled = 1;
    QueryPerformanceCounter(&start); Config_Load(); QueryPerformanceCounter(&end);
    if (windowsMs) *windowsMs = (end.QuadPart - start.QuadPart) * 1000.0 / frequency.QuadPart;
    Capture(&g_windows);
    g_iniFastDisabled = 0;
    int before = g_iniFastLoads;
    QueryPerformanceCounter(&start); Config_Load(); QueryPerformanceCounter(&end);
    if (fastMs) *fastMs = (end.QuadPart - start.QuadPart) * 1000.0 / frequency.QuadPart;
    Capture(&g_fast);
    if (fast) *fast = g_iniFastLoads != before;
    return !memcmp(&g_windows, &g_fast, sizeof(Loaded));
}

static void WriteRaw(const wchar_t *text, int bom)
{
    FILE *file = _wfopen(g_iniPath, L"wb");
    if (!file) return;
    if (bom) { wchar_t mark = 0xFEFF; fwrite(&mark, sizeof(mark), 1, file); }
    fwrite(text, sizeof(wchar_t), wcslen(text), file);
    fclose(file);
    WritePrivateProfileStringW(NULL, NULL, NULL, g_iniPath);
}

static wchar_t *ReadWhole(DWORD *bytes)
{
    HANDLE file = CreateFileW(g_iniPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    *bytes = GetFileSize(file, NULL);
    wchar_t *text = calloc(*bytes + 4, 1);
    DWORD read = 0;
    ReadFile(file, text, *bytes, &read, NULL);
    CloseHandle(file);
    return text;
}

static void Variant(const char *what, const wchar_t *find, const wchar_t *replace)
{
    DWORD bytes = 0;
    wchar_t *text = ReadWhole(&bytes);
    if (!text) { Check(0, what); return; }
    wchar_t *at = wcsstr(text + 1, find);
    size_t total = wcslen(text + 1) + wcslen(replace) + 1;
    wchar_t *changed = calloc(total, sizeof(wchar_t));
    if (at) {
        wcsncpy(changed, text + 1, (size_t)(at - (text + 1)));
        wcscat(changed, replace);
        wcscat(changed, at + wcslen(find));
    }
    WriteRaw(changed, 1);
    int fast = 1;
    int same = at && LoadBoth(&fast, NULL, NULL);
    Check(same && !fast, what);
    free(changed);
    free(text);
}

static Command *Add(int id, const wchar_t *name)
{
    Command *command = &g_cfg.commands[g_cfg.commandCount++];
    memset(command, 0, sizeof(*command));
    command->id = id;
    command->type = CMD_RUN;
    command->activateExisting = id & 1;
    SC_Utf8FromWide(command->name, sizeof(command->name), name);
    SC_CopyUtf8(command->runPath, sizeof(command->runPath), "C:\\Program Files\\App\\app.exe");
    SC_CopyUtf8(command->group, sizeof(command->group), "Apps");
    return command;
}

int main(int argc, char **argv)
{
    wchar_t folder[SC_PATH_CAP];
    GetFullPathNameW(L"tests\\.output", SC_PATH_CAP, folder, NULL);
    CreateDirectoryW(folder, NULL);
    swprintf(g_exeDir, SC_PATH_CAP, L"%ls\\fastload-%lu", folder, GetCurrentProcessId());
    CreateDirectoryW(g_exeDir, NULL);
    swprintf(g_iniPath, SC_PATH_CAP, L"%ls\\ShortCutter.ini", g_exeDir);

    /* A configuration written by Config_Write, with awkward text in every field. */
    Config_SetDefaults();
    g_cfg.nextCmdId = 500;
    g_cfg.uiLanguage = UI_LANG_CHINESE;
    g_cfg.settingsColumnWidths[0][0] = 121;
    g_cfg.settingsColumnWidths[2][5] = 0;
    SC_CopyUtf8(g_cfg.toggleLabel, sizeof(g_cfg.toggleLabel), "Ctrl+Alt+P");
    const wchar_t *names[] = {L"Plain", L"\x5fae\x4fe1", L" Leading space", L"Trailing space ", L"\"Quoted\"",
        L"'Single'", L";Semicolon", L"Equals=Sign", L"Back\\slash", L"Tab\tInside", L"Mixed \x97f3\x4e50 Name"};
    for (int i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++) Add(100 + i, names[i]);
    Command *keys = Add(200, L"Macro");
    keys->type = CMD_KEYS;
    SC_CopyUtf8(keys->keySeq, sizeof(keys->keySeq), "{Ctrl down}{C}{Ctrl up}\r\n{Sleep 100}\r\n{Ctrl down}{V}{Ctrl up}");
    SC_CopyUtf8(g_cfg.commands[0].arguments, sizeof(g_cfg.commands[0].arguments), "--profile=\"Work Profile\" -x");
    SC_CopyUtf8(g_cfg.commands[0].workingDir, sizeof(g_cfg.commands[0].workingDir), "%USERPROFILE%\\Desktop");
    g_cfg.gestureCount = 2;
    for (int i = 0; i < 2; i++) {
        GestureDef *g = &g_cfg.gestures[i];
        SC_CopyUtf8(g->name, sizeof(g->name), i ? "Up" : "Down");
        SC_CopyUtf8(g->chains[0], sizeof(g->chains[0]), i ? "0" : "1");
        g->chainCount = 1;
        for (int p = 0, used = 0; p < 120; p++) used += snprintf(g->ptsStr[0] + used, sizeof(g->ptsStr[0]) - used, "%d,%d;", p * 3, -p);
        g->commandId = 100 + i; g->enabled = 1; g->zone = i ? ZONE_ALL : ZONE_TL; g->modifier = i ? SC_MOD_CTRL : 0;
    }
    g_cfg.hotkeyCount = 1;
    g_cfg.hotkeys[0] = (HotkeyDef){SC_MOD_CTRL | SC_MOD_ALT, 'N', "Ctrl+Alt+N", "Open \"notes\"", 101, 1};
    g_cfg.dockCount = 3; g_cfg.dockPageCount = 2;
    g_cfg.dockItems[0].commandId = 100;
    g_cfg.dockItems[1].folderId = 1; g_cfg.dockItems[1].pageCount = 2;
    SC_CopyUtf8(g_cfg.dockItems[1].folderName, SC_NAME_CAP, "Tools \xe5\xb7\xa5\xe5\x85\xb7");
    g_cfg.dockItems[2].commandId = 101; g_cfg.dockItems[2].parentFolderId = 1;
    SC_CopyUtf8(g_cfg.dockItems[2].iconSource, SC_PATH_CAP, "D:\\Icons\\app.ico");
    g_positions[0] = 0; g_positions[1] = 5; g_positions[2] = 30;
    g_cfg.usage[0] = (UsageEntry){100, 7};
    g_cfg.usage[5] = (UsageEntry){101, 2};
    Dashboard_ClearHist();
    Dashboard_AddHistItem("Plain");
    Dashboard_AddHistItem("Mixed \xe9\x9f\xb3\xe4\xb9\x90 Name");
    Check(Config_Save(), "fixture configuration is written by Config_Write");

    int fast = 0;
    Check(LoadBoth(&fast, NULL, NULL) && fast, "a written configuration loads identically through the one-pass reader");
    int trimmed = 0, chinese = 0, macro = 0;
    for (int i = 0; i < g_fast.config.commandCount; i++) {
        const Command *c = &g_fast.config.commands[i];
        if (!strcmp(c->name, "Leading space")) trimmed = 1; /* Windows trims the leading blank */
        if (!strcmp(c->name, "\xe5\xbe\xae\xe4\xbf\xa1")) chinese = 1;
        if (!strcmp(c->name, "Macro") && strstr(c->keySeq, "\r\n{Sleep 100}\r\n")) macro = 1;
    }
    Check(g_fast.config.commandCount > 11 && trimmed && chinese && macro && g_fast.historyCount == 2,
          "fixture contents survived the round trip");

    /* Hand edits outside the written layout fall back to Windows parsing. */
    Variant("a comment line falls back to the Windows parser", L"[Commands]\r\n", L"; note\r\n[Commands]\r\n");
    Variant("a blank line falls back to the Windows parser", L"[Gestures]\r\n", L"\r\n[Gestures]\r\n");
    Variant("spaces around '=' fall back to the Windows parser", L"Count=", L"Count = ");
    Variant("a repeated key falls back to the Windows parser", L"[Hotkeys]\r\n", L"[Hotkeys]\r\nCount=0\r\n");
    Config_Save();
    DWORD bytes = 0;
    wchar_t *text = ReadWhole(&bytes);
    if (text) {
        WriteRaw(text + 1, 0);
        free(text);
        Check(LoadBoth(&fast, NULL, NULL) && !fast, "a file without a byte-order mark falls back to the Windows parser");
    }

    /* Integer values: plain decimals are read directly, anything else by Windows. */
    WriteRaw(L"[Settings]\r\nA=-1\r\nB=007\r\nC=\r\nD=5x\r\nE=2147483647\r\nF=-2147483648\r\nG=99999999999\r\nH=+4\r\nI=0x10\r\n", 1);
    Ini_Open(g_iniPath);
    int agree = g_iniCache.active;
    const wchar_t *intKeys[] = {L"A", L"B", L"C", L"D", L"E", L"F", L"G", L"H", L"I", L"Missing"};
    for (int i = 0; i < (int)(sizeof(intKeys) / sizeof(intKeys[0])); i++) {
        UINT windows = GetPrivateProfileIntW(L"Settings", intKeys[i], 77, g_iniPath);
        UINT mine = Ini_Int(L"Settings", intKeys[i], 77, g_iniPath);
        if (windows != mine) { printf("    key %ls: windows=%d fast=%d\n", intKeys[i], (int)windows, (int)mine); agree = 0; }
    }
    wchar_t a[64], b[64];
    DWORD lengthWindows = GetPrivateProfileStringW(L"Settings", L"D", L"x", a, 3, g_iniPath);
    DWORD lengthFast = Ini_String(L"Settings", L"D", L"x", b, 3, g_iniPath);
    agree = agree && lengthWindows == lengthFast && !wcscmp(a, b);
    lengthWindows = GetPrivateProfileStringW(L"Settings", L"Missing", L"None", a, 64, g_iniPath);
    lengthFast = Ini_String(L"Settings", L"Missing", L"None", b, 64, g_iniPath);
    agree = agree && lengthWindows == lengthFast && !wcscmp(a, b);
    Ini_Close();
    Check(agree, "integer, truncated and missing values match GetPrivateProfile*");

    /* Optional: a real configuration, compared read-only. */
    if (argc > 1) {
        wchar_t real[SC_PATH_CAP];
        MultiByteToWideChar(CP_UTF8, 0, argv[1], -1, real, SC_PATH_CAP);
        if (CopyFileW(real, g_iniPath, FALSE)) {
            WritePrivateProfileStringW(NULL, NULL, NULL, g_iniPath);
            double windowsMs = 0, fastMs = 0;
            int same = LoadBoth(&fast, &windowsMs, &fastMs);
            printf("    commands=%d gestures=%d hotkeys=%d dock=%d; Windows parser %.1f ms, one-pass %.1f ms\n",
                g_fast.config.commandCount, g_fast.config.gestureCount, g_fast.config.hotkeyCount,
                g_fast.config.dockCount, windowsMs, fastMs);
            Check(same && fast, "the supplied configuration loads identically and uses the one-pass reader");
        } else Check(0, "the supplied configuration could be copied");
    }

    DeleteFileW(g_iniPath);
    wchar_t backup[SC_PATH_CAP];
    swprintf(backup, SC_PATH_CAP, L"%ls.bak", g_iniPath);
    DeleteFileW(backup);
    RemoveDirectoryW(g_exeDir);
    printf("RESULT failures=%d\n", failures);
    return failures ? 1 : 0;
}
