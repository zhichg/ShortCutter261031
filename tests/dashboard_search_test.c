/* Dashboard search ranking: names, pinyin and initials. No windows, hooks,
   launches or configuration writes. */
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

static void Add(int id, const wchar_t *name, int uses)
{
    Command *command = &g_cfg.commands[g_cfg.commandCount++];
    memset(command, 0, sizeof(*command));
    command->id = id;
    command->type = CMD_RUN;
    SC_Utf8FromWide(command->name, sizeof(command->name), name);
    SC_CopyUtf8(command->runPath, sizeof(command->runPath), "fixture.exe");
    if (uses) {
        for (int i = 0; i < MAX_COMMANDS; i++)
            if (!g_cfg.usage[i].cmdId) { g_cfg.usage[i].cmdId = id; g_cfg.usage[i].useCount = uses; break; }
    }
}

static MatchEntry results[DASH_MAX_MATCHES];
static int Search(const char *filter) { return Dash_Search(filter, results); }
static int IndexOf(int count, int id)
{
    for (int i = 0; i < count; i++) if (results[i].cmdId == id) return i;
    return -1;
}

int main(void)
{
    memset(&g_cfg, 0, sizeof(g_cfg));
    Add(1, L"\x5fae\x4fe1", 0);                          /* WeChat (weixin) */
    Add(2, L"\x7f51\x6613\x4e91\x97f3\x4e50", 5);        /* NetEase Cloud Music */
    Add(3, L"QQ\x97f3\x4e50", 2);                        /* QQ Music */
    Add(4, L"QQ", 9);
    Add(5, L"Notepad", 3);
    Add(6, L"NetEaseMusic", 1);
    Add(7, L"Task Manager", 0);
    Add(8, L"TaskManager", 4);
    Add(9, L"\x91cd\x5e86\x5730\x56fe", 0);              /* Chongqing map: polyphonic first character */
    Add(10, L"test1", 0);
    Add(11, L"test", 0);

    int count = Search("wx");
    Check(count >= 1 && results[0].cmdId == 1, "initials \"wx\" find the Chinese name first");
    count = Search("weixin");
    Check(count >= 1 && results[0].cmdId == 1 && results[0].tier == MATCH_EXACT, "full pinyin \"weixin\" is an exact match");
    count = Search("WeiXin");
    Check(count >= 1 && results[0].cmdId == 1, "pinyin matching ignores letter case");
    count = Search("wyy");
    Check(count >= 1 && results[0].cmdId == 2, "initials prefix \"wyy\" finds the five-character name");
    count = Search("yinyue");
    Check(IndexOf(count, 2) >= 0 && IndexOf(count, 3) >= 0 && IndexOf(count, 2) < IndexOf(count, 3),
          "a pinyin substring finds both names, the more used one first");
    count = Search("qq");
    Check(count >= 2 && results[0].cmdId == 4 && results[1].cmdId == 3, "an exact name ranks before a longer prefix match");
    count = Search("cq");
    Check(IndexOf(count, 9) == 0, "phrase readings handle polyphonic characters");
    count = Search("music");
    Check(IndexOf(count, 6) >= 0 && results[IndexOf(count, 6)].tier == MATCH_WORD, "a CamelCase word start counts as a word match");
    count = Search("manager");
    Check(IndexOf(count, 7) >= 0 && IndexOf(count, 8) >= 0 && results[IndexOf(count, 7)].tier == MATCH_WORD,
          "words after a space are word matches");
    count = Search("test");
    Check(count >= 2 && results[0].cmdId == 11 && results[1].cmdId == 10, "an exact match precedes a prefix match");
    count = Search("1");
    Check(IndexOf(count, 10) >= 0 && results[IndexOf(count, 10)].tier == MATCH_WORD, "digits after letters start a word");
    count = Search("np");
    Check(IndexOf(count, 5) >= 0, "letters in order still match (Notepad)");
    count = Search("tmgr");
    Check(count >= 2 && results[0].cmdId == 8, "within one kind of match, the more used command ranks first");
    count = Search("sc");
    Check(count >= 1 && results[0].cmdId == CMDID_SETTINGS, "the sc alias still opens Settings first");
    count = Search("zzzz");
    Check(count == 0, "unrelated letters find nothing");

    /* The search runs inside the keyboard hook for every key: keep it brief. */
    memset(&g_cfg, 0, sizeof(g_cfg));
    const wchar_t *parts[] = {L"\x5fae\x4fe1", L"\x7f51\x6613\x4e91", L"\x97f3\x4e50", L"\x5de5\x5177", L"App"};
    for (int i = 0; i < MAX_COMMANDS; i++) {
        wchar_t name[64];
        swprintf(name, 64, L"%ls%ls%d", parts[i % 5], parts[(i / 5) % 5], i);
        Add(100 + i, name, i % 7);
    }
    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    for (int i = 0; i < 200; i++) count = Search(i & 1 ? "yy" : "a");
    QueryPerformanceCounter(&end);
    double average = (end.QuadPart - start.QuadPart) * 1000.0 / frequency.QuadPart / 200;
    printf("Average search over %d mostly Chinese names: %.3f ms\n", MAX_COMMANDS, average);
    Check(average < 5.0, "a full search stays well inside the keyboard hook time limit");

    printf("RESULT failures=%d\n", failures);
    return failures ? 1 : 0;
}
