/* The command box of the hotkey and gesture editors: an editable combo box
   whose list narrows to the typed text. Linked with the program's manifest,
   so the combo box is the one users get; without it Windows supplies an older
   one that completes and selects differently. Works on in-memory settings:
   no configuration is read or written and no command runs. */
#include "../src/main.h"

static int boxes;
static int TestBox(HWND window,LPCWSTR text,LPCWSTR title,UINT flags)
{ (void)window;(void)text;(void)title;(void)flags;boxes++;return IDOK; }
#define MessageBoxW TestBox
#include "../src/ui.c"
#include "../src/pinyin.c"
#undef MessageBoxW
#undef g_cfg
#undef SC_Text

static int checks,failures;
static HWND combo,edit,list;

static void Check(int passed,const char *what)
{
    checks++;printf("%s: %s\n",passed?"PASS":"FAIL",what);if(!passed)failures++;
}
static void Pump(void)
{
    MSG message;
    while(PeekMessageW(&message,NULL,0,0,PM_REMOVE))
        if(!UI_ProcessDialogMessage(&message)){TranslateMessage(&message);DispatchMessageW(&message);}
}
static void Add(int id,const char *name)
{
    AppConfig *config=UI_ActualConfig();
    Command *command=&config->commands[config->commandCount++];
    memset(command,0,sizeof(*command));
    command->id=id;command->type=CMD_RUN;
    SC_CopyUtf8(command->name,sizeof(command->name),name);
    SC_CopyUtf8(command->runPath,sizeof(command->runPath),"fixture.exe");
    SC_CopyUtf8(command->group,sizeof(command->group),"Apps");
    config->nextCmdId=id+1;
}
static void Attach(HWND box)
{
    COMBOBOXINFO info={0};info.cbSize=sizeof(info);
    GetComboBoxInfo(box,&info);
    combo=box;edit=info.hwndItem;list=info.hwndList;
}
static int Count(void) { return (int)SendMessageW(combo,CB_GETCOUNT,0,0); }
static int Open(void) { return (int)SendMessageW(combo,CB_GETDROPPEDSTATE,0,0); }
static int Highlighted(void) { return (int)SendMessageW(list,LB_GETCURSEL,0,0); }
static int TextIs(const wchar_t *expected)
{
    wchar_t text[UI_CHOICE_CAP];
    GetWindowTextW(combo,text,UI_CHOICE_CAP);
    return !wcscmp(text,expected);
}
/* Entries of the list as it stands that contain the text, in any letter case. */
static int Containing(const wchar_t *part)
{
    int found=0;
    for(int row=0;row<Count();row++){
        wchar_t entry[UI_CHOICE_CAP];
        SendMessageW(combo,CB_GETLBTEXT,row,(LPARAM)entry);
        if(UI_Contains(entry,part))found++;
    }
    return found;
}
/* Replaces the text key by key. A combo box hears of typing, not of text the
   program sets into its edit. */
static void Type(const wchar_t *typed)
{
    SendMessageW(edit,EM_SETSEL,0,-1);
    if(!*typed)SendMessageW(edit,WM_CHAR,VK_BACK,0);
    for(;*typed;typed++)SendMessageW(edit,WM_CHAR,*typed,0);
    Pump();
}
/* Types text that has matches, then presses a key in the list this opens,
   as the dialog loop delivers it. Another program taking the mouse closes an
   open list; type again in that case. Returns 0 if the list never stayed open. */
static int TypeThenKey(const wchar_t *typed,UINT key)
{
    for(int attempt=0;attempt<5;attempt++){
        Type(typed);
        if(!Open()){Type(L"");continue;}
        SendMessageW(edit,WM_KEYDOWN,key,0);
        if(key==VK_RETURN || key==VK_ESCAPE)SendMessageW(edit,WM_CHAR,key==VK_RETURN?L'\r':0x1B,0);
        Pump();
        return 1;
    }
    return 0;
}

int main(void)
{
    g_hInst=GetModuleHandleW(NULL);SetProcessDPIAware();
    HDC screen=GetDC(NULL);
    if(screen){g_dpiScale=GetDeviceCaps(screen,LOGPIXELSX);ReleaseDC(NULL,screen);}
    INITCOMMONCONTROLSEX controls={sizeof(controls),ICC_WIN95_CLASSES|ICC_LISTVIEW_CLASSES|ICC_TAB_CLASSES|ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);
    Config_SetDefaults();
    Add(901,"A");Add(902,"B");Add(903,"C");Add(905,"BaiduNetdisk");Add(906,"Bilibili");Add(907,"Notes");

    HkDlg_Show(NULL,-1);Pump();Attach(g_hHkDlgCmdEdit);
    int all=Count(),withA=Containing(L"a"),withB=Containing(L"b");
    Check(all==5+UI_ActualConfig()->commandCount && UI_ChoiceRow(combo)<0 && TextIs(L"") &&
        withB>1 && withB<all && Containing(L"bai")==1 && Containing(L"NETDISK")==1 && Containing(L"i")>1,
        "the box starts empty with the fixed actions and every command in its list");

    Type(L"b");
    Check(Count()==withB && Containing(L"b")==withB && TextIs(L"b") && UI_ChoiceRow(combo)<0,
        "typing lists exactly the entries that contain the text, keeps the text and chooses nothing yet");
    int begins=(int)SendMessageW(combo,CB_FINDSTRING,(WPARAM)-1,(LPARAM)L"b");
    Check(begins>0 && Highlighted()==begins,
        "the entry the typed text begins is highlighted, ahead of entries that merely contain it");

    int pressed=TypeThenKey(L"bai",VK_RETURN);
    Check(pressed && !Open() && Count()==1 && UI_ChoiceRow(combo)==0 && !boxes &&
        UI_ChoiceCommand(g_hHkDlg,combo)==905,
        "typing on narrows the open list, and Enter chooses its highlighted entry");
    SendMessageW(combo,CB_SHOWDROPDOWN,TRUE,0);Pump();
    Check(Count()==all && UI_ChoiceCommand(g_hHkDlg,combo)==905,
        "opening the list of a chosen command shows every command again and keeps the choice");
    SendMessageW(combo,CB_SHOWDROPDOWN,FALSE,0);Pump();

    pressed=TypeThenKey(L"netdisk",VK_ESCAPE);
    Check(pressed && !Open() && TextIs(L"netdisk") && Highlighted()==0 && UI_ChoiceRow(combo)<0,
        "Escape closes the list and leaves text from the middle of a name as typed");
    Check(UI_ChoiceCommand(g_hHkDlg,combo)==905 && !boxes,
        "typed text that leaves a single entry names that command");

    Type(L"B");SendMessageW(combo,CB_SHOWDROPDOWN,FALSE,0);Pump();
    Check(UI_ChoiceCommand(g_hHkDlg,combo)==902 && !boxes,
        "a closing list completes the text to the highlighted entry it begins, here the command of that exact name");

    Type(L"i");SendMessageW(combo,CB_SHOWDROPDOWN,FALSE,0);Pump();
    Check(Count()>1 && TextIs(L"i") && !UI_ChoiceCommand(g_hHkDlg,combo) && boxes==1,
        "text that several entries contain and none begins asks for a choice from the list");

    Type(L"no such command");
    Check(!Count() && !Open() && TextIs(L"no such command"),
        "text matching nothing closes the list and stays in the box");
    Type(L"");
    Check(Count()==all && !Open() && Highlighted()<0 && TextIs(L""),
        "clearing the text lists every command again without opening or highlighting anything");

    int walked=0,rows=0;
    for(int attempt=0;attempt<5 && !walked;attempt++){
        Type(L"a");rows=Count();
        if(!Open()){Type(L"");continue;}
        SendMessageW(edit,WM_KEYDOWN,VK_DOWN,0);Pump();
        walked=1;
    }
    int walkedRow=UI_ChoiceRow(combo);
    if(!(walked && rows==withA && Count()==withA && walkedRow>=0)){
        wchar_t shown[UI_CHOICE_CAP];GetWindowTextW(combo,shown,UI_CHOICE_CAP);
        printf("Down arrow details: walked=%d rows=%d expected=%d count=%d open=%d highlighted=%d shown=[%ls] foreground=%d\n",
            walked,rows,withA,Count(),Open(),Highlighted(),shown,GetForegroundWindow()==g_hHkDlg);
    }
    Check(walked && rows==withA && Count()==withA && walkedRow>=0,
        "the Down arrow walks the narrowed list and shows each entry without narrowing it again");
    SendMessageW(combo,CB_SHOWDROPDOWN,FALSE,0);Pump();
    DestroyWindow(g_hHkDlg);Pump();

    RecDlg_Show(NULL,-1);Pump();Attach(g_hRecCmdEdit);
    pressed=TypeThenKey(L"bili",VK_RETURN);
    Check(pressed && Count()==1 && UI_ChoiceCommand(g_hRecDlg,combo)==906 && boxes==1,
        "the gesture editor's command box narrows and chooses the same way");
    DestroyWindow(g_hRecDlg);Pump();

    printf("RESULT checks=%d failures=%d\n",checks,failures);
    return failures?1:0;
}
