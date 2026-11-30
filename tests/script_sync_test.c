/* Script commands after the program folder is copied or moved.
   Uses a private folder under tests\.output; never reads or writes user configuration. */
#include "../src/main.h"
#include <stdlib.h>

AppConfig g_cfg;
int g_enabled = 1, g_dpiScale = 96;
HINSTANCE g_hInst; HWND g_hWnd; HMENU g_hTrayMenu;
wchar_t g_exeDir[SC_PATH_CAP];
const wchar_t *GetExeDir(void) { return g_exeDir; }
const wchar_t *GetIniPath(void)
{
    static wchar_t path[SC_PATH_CAP + 32];
    swprintf(path, SC_PATH_CAP + 32, L"%ls\\ShortCutter.ini", g_exeDir);
    return path;
}
void Dashboard_SetDockPos(int index, int position) { (void)index; (void)position; }
int Dashboard_GetDockPos(int index) { return index; }
void Dashboard_ClearHist(void) {}
void Dashboard_AddHistItem(const char *name) { (void)name; }
int Dashboard_GetHistCount(void) { return 0; }
const char *Dashboard_GetHistItem(int index) { (void)index; return NULL; }
#include "../src/config.c"

static int failures;
static void Check(int passed, const char *what)
{
    printf("%s: %s\n", passed ? "PASS" : "FAIL", what);
    if (!passed) failures++;
}

static void Touch(const wchar_t *folder, const wchar_t *name)
{
    wchar_t path[SC_PATH_CAP];
    swprintf(path, SC_PATH_CAP, L"%ls\\%ls", folder, name);
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
}

static void AddScript(int id, const char *name, const wchar_t *path, int locked)
{
    Command *command = &g_cfg.commands[g_cfg.commandCount++];
    memset(command, 0, sizeof(*command));
    command->id = id;
    command->type = CMD_SCRIPT;
    command->locked = locked;
    SC_CopyUtf8(command->name, sizeof(command->name), name);
    SC_Utf8FromWide(command->runPath, sizeof(command->runPath), path);
    SC_CopyUtf8(command->group, sizeof(command->group), "Scripts");
}

static const Command *Find(int id)
{
    for (int i = 0; i < g_cfg.commandCount; i++)
        if (g_cfg.commands[i].id == id) return &g_cfg.commands[i];
    return NULL;
}

static const UsageEntry *Usage(int id)
{
    for (int i = 0; i < MAX_COMMANDS; i++)
        if (g_cfg.usage[i].cmdId == id) return &g_cfg.usage[i];
    return NULL;
}

static int PathIs(const Command *command, const wchar_t *expected)
{
    wchar_t path[SC_PATH_CAP];
    return command && SC_WideFromUtf8(path, SC_PATH_CAP, command->runPath) && !lstrcmpiW(path, expected);
}

static void RemoveTree(const wchar_t *folder)
{
    wchar_t pattern[SC_PATH_CAP], path[SC_PATH_CAP];
    swprintf(pattern, SC_PATH_CAP, L"%ls\\*", folder);
    WIN32_FIND_DATAW data;
    HANDLE find = FindFirstFileW(pattern, &data);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..")) continue;
            swprintf(path, SC_PATH_CAP, L"%ls\\%ls", folder, data.cFileName);
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveTree(path);
            else DeleteFileW(path);
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    RemoveDirectoryW(folder);
}

int main(void)
{
    wchar_t root[SC_PATH_CAP], current[SC_PATH_CAP], old[SC_PATH_CAP], older[SC_PATH_CAP];
    wchar_t oldFolder[SC_PATH_CAP], olderFolder[SC_PATH_CAP], path[SC_PATH_CAP];
    GetFullPathNameW(L"tests\\.output", SC_PATH_CAP, path, NULL);
    CreateDirectoryW(path, NULL);
    swprintf(root, SC_PATH_CAP, L"%ls\\script-sync-%lu", path, GetCurrentProcessId());
    RemoveTree(root);
    swprintf(oldFolder, SC_PATH_CAP, L"%ls\\old", root);
    swprintf(olderFolder, SC_PATH_CAP, L"%ls\\older", root);
    swprintf(current, SC_PATH_CAP, L"%ls\\scripts", root);
    swprintf(old, SC_PATH_CAP, L"%ls\\scripts", oldFolder);
    swprintf(older, SC_PATH_CAP, L"%ls\\scripts", olderFolder);
    const wchar_t *folders[] = {root, oldFolder, olderFolder, current, old, older};
    for (int i = 0; i < 6; i++) CreateDirectoryW(folders[i], NULL);
    Touch(current, L"A.bat"); Touch(current, L"B.cmd"); Touch(current, L"C.ps1");
    Touch(old, L"A.bat"); Touch(old, L"B.cmd"); Touch(old, L"D.bat");
    Touch(older, L"A.bat");
    lstrcpynW(g_exeDir, root, SC_PATH_CAP);

    Config_SetDefaults();
    g_cfg.nextCmdId = 100;
    swprintf(path, SC_PATH_CAP, L"%ls\\A.bat", old);   AddScript(10, "A", path, 1);
    swprintf(path, SC_PATH_CAP, L"%ls\\B.cmd", current); AddScript(20, "B", path, 1);
    swprintf(path, SC_PATH_CAP, L"%ls\\D.bat", old);   AddScript(30, "D", path, 1);
    swprintf(path, SC_PATH_CAP, L"%ls\\B.cmd", old);   AddScript(40, "My old script", path, 0);
    Command *run = &g_cfg.commands[g_cfg.commandCount++];
    run->id = 50; run->type = CMD_RUN;
    SC_CopyUtf8(run->name, sizeof(run->name), "Notepad");
    SC_CopyUtf8(run->runPath, sizeof(run->runPath), "notepad.exe");

    g_cfg.gestureCount = 2;
    g_cfg.gestures[0].commandId = 10; g_cfg.gestures[0].enabled = 1;
    g_cfg.gestures[1].commandId = 30; g_cfg.gestures[1].enabled = 1;
    g_cfg.hotkeyCount = 1;
    g_cfg.hotkeys[0].commandId = 10; g_cfg.hotkeys[0].enabled = 1; g_cfg.hotkeys[0].vk = 'K';
    g_cfg.dockCount = 2;
    g_cfg.dockItems[0].commandId = 10;
    g_cfg.dockItems[1].commandId = 30;
    g_cfg.usage[0] = (UsageEntry){10, 2};
    g_cfg.usage[1] = (UsageEntry){30, 1};

    Scripts_ScanAndSync();

    swprintf(path, SC_PATH_CAP, L"%ls\\A.bat", current);
    Check(PathIs(Find(10), path), "an old-folder script is pointed at the same file in the current folder");
    swprintf(path, SC_PATH_CAP, L"%ls\\B.cmd", current);
    Check(PathIs(Find(20), path), "a command already in the current folder is unchanged");
    Check(!Find(30), "an old script without a file in the current folder is removed");
    swprintf(path, SC_PATH_CAP, L"%ls\\B.cmd", old);
    Check(PathIs(Find(40), path), "custom script commands keep their own target");
    Check(Find(50) != NULL, "non-script commands are untouched");
    Check(g_cfg.gestures[0].commandId == 10 && g_cfg.gestures[0].enabled &&
          g_cfg.hotkeys[0].commandId == 10 && g_cfg.hotkeys[0].enabled && g_cfg.dockItems[0].commandId == 10,
          "gestures, hotkeys and Dashboard shortcuts keep the re-pointed command");
    Check(g_cfg.gestures[1].commandId == CMDID_NONE && !g_cfg.gestures[1].enabled &&
          g_cfg.dockItems[1].commandId == CMDID_NONE, "bindings of a removed script are released");
    const UsageEntry *usage = Usage(10);
    Check(usage && usage->useCount == 2 && !Usage(30), "usage stays with the re-pointed command and goes with a removed one");

    int locked = 0, newScript = 0, duplicates = 0;
    for (int i = 0; i < g_cfg.commandCount; i++) {
        const Command *a = &g_cfg.commands[i];
        if (a->type != CMD_SCRIPT || !a->locked) continue;
        locked++;
        if (!strcmp(a->name, "C")) newScript = 1;
        for (int j = 0; j < i; j++) {
            const Command *b = &g_cfg.commands[j];
            if (b->type == CMD_SCRIPT && b->locked && !lstrcmpiA(a->runPath, b->runPath)) duplicates++;
        }
    }
    Check(locked == 3 && newScript && !duplicates, "the current folder yields exactly one command per script");

    int before = g_cfg.commandCount;
    Command snapshot[MAX_COMMANDS];
    memcpy(snapshot, g_cfg.commands, sizeof(snapshot));
    Scripts_ScanAndSync();
    Check(g_cfg.commandCount == before && !memcmp(snapshot, g_cfg.commands, sizeof(Command) * (size_t)before),
          "a second synchronization changes nothing");

    RemoveTree(root);
    printf("RESULT failures=%d\n", failures);
    return failures ? 1 : 0;
}
