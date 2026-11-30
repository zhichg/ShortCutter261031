/* Exercises the real settings and gesture lifecycles with fake input hooks.
   No system-wide listener, input injection, disk save or script scan runs. */
#include <assert.h>
#include "../src/main.h"

static int mouseInstalled, keyboardInstalled, installs, removes;
static int scans, saves, foregroundQueries, nextCalls, failSettingsWindow, reportedErrors;
static HHOOK TestInstallHook(int id,HOOKPROC callback,HINSTANCE instance,DWORD thread)
{
    (void)callback;(void)instance;(void)thread;
    if(id==WH_MOUSE_LL){assert(!mouseInstalled);mouseInstalled=1;installs++;}
    else {assert(id==WH_KEYBOARD_LL && !keyboardInstalled);keyboardInstalled=1;}
    return (HHOOK)(INT_PTR)id;
}
static BOOL TestRemoveHook(HHOOK hook)
{
    if((INT_PTR)hook==WH_MOUSE_LL){assert(mouseInstalled);mouseInstalled=0;removes++;}
    else {assert((INT_PTR)hook==WH_KEYBOARD_LL && keyboardInstalled);keyboardInstalled=0;}
    return TRUE;
}
static LRESULT TestNextHook(HHOOK hook,int code,WPARAM message,LPARAM data)
{ (void)hook;(void)code;(void)message;(void)data;nextCalls++;return 0x51; }
static HWND TestForeground(void) { foregroundQueries++;return NULL; }
static SHORT TestKeyState(int key) { (void)key;return 0; }
static void TestReportError(const wchar_t *operation,DWORD error)
{ (void)operation;assert(error);reportedErrors++; }
#define SetWindowsHookExW TestInstallHook
#define UnhookWindowsHookEx TestRemoveHook
#define CallNextHookEx TestNextHook
#define GetForegroundWindow TestForeground
#define GetAsyncKeyState TestKeyState
#define SC_ReportError TestReportError
#include "../src/gesture.c"

static void TestScanScripts(void)
{ assert(Gesture_IsSuspended() && !mouseInstalled);scans++; }
static BOOL TestSave(void)
{ assert(Gesture_IsSuspended() && !mouseInstalled);saves++;return TRUE; }
static HWND TestCreateWindow(DWORD ex,const wchar_t *kind,const wchar_t *title,DWORD style,
    int x,int y,int width,int height,HWND parent,HMENU menu,HINSTANCE instance,LPVOID param)
{
    if(!wcscmp(kind,L"ShortCutterSettings")){
        assert(Gesture_IsSuspended() && !mouseInstalled);
        if(failSettingsWindow){SetLastError(ERROR_NOT_ENOUGH_MEMORY);return NULL;}
    }
    return CreateWindowExW(ex,kind,title,style,x,y,width,height,parent,menu,instance,param);
}
#define Scripts_ScanAndSync TestScanScripts
#define Config_Save TestSave
#define CreateWindowExW TestCreateWindow
#include "../src/ui.c"
#include "../src/pinyin.c"

static void OpenSettings(void)
{
    UI_Show();
    assert(g_hDlg && IsWindow(g_hDlg) && Gesture_IsSuspended());
    assert(!mouseInstalled && !Gesture_GetHookStatus());
}
static void CloseSettings(void)
{
    DestroyWindow(g_hDlg);
    assert(!g_hDlg && !g_uiEditing && !Gesture_IsSuspended());
}

int main(void)
{
    g_hInst=GetModuleHandleW(NULL);
    INITCOMMONCONTROLSEX controls={sizeof(controls),ICC_WIN95_CLASSES|ICC_LISTVIEW_CLASSES|ICC_TAB_CLASSES|ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);Config_SetDefaults();g_enabled=1;
    Gesture_Start();assert(mouseInstalled && installs==1);

    /* Ordinary pointer samples should never query foreground UI state. */
    MSLLHOOKSTRUCT sample={0};foregroundQueries=nextCalls=0;
    LARGE_INTEGER start,end,frequency;QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&start);
    for(int i=0;i<100000;i++)assert(MouseProc(HC_ACTION,WM_MOUSEMOVE,(LPARAM)&sample)==0x51);
    QueryPerformanceCounter(&end);
    assert(!foregroundQueries && nextCalls==100000);
    printf("PASS: 100000 idle mouse samples, no foreground queries (%.2f ms)\n",
        (end.QuadPart-start.QuadPart)*1000.0/frequency.QuadPart);
    /* A gesture already in progress must still collect motion. */
    g_state=1;g_pointCount=1;g_points[0]=(POINT){0,0};sample.pt=(POINT){20,20};
    UI_ActualConfig()->trailEnabled=0;
    MouseProc(HC_ACTION,WM_MOUSEMOVE,(LPARAM)&sample);
    assert(g_pointCount==2 && !foregroundQueries);Gesture_Cancel();

    OpenSettings();assert(scans==1 && removes==1);
    int priorInstalls=installs;
    UI_Show();assert(scans==1 && installs==priorInstalls && !mouseInstalled);
    /* Applying a re-enable request cannot reattach the hook under the UI. */
    Gesture_Start();assert(!mouseInstalled && installs==priorInstalls);
    for(int tab=0;tab<5;tab++){g_activeTab=tab;Tab_Refresh(g_hDlg);assert(!mouseInstalled);}
    MSG message={0};message.hwnd=g_hCmdList;
    const UINT bypass[]={WM_MOUSEMOVE,WM_NCMOUSEMOVE,WM_PAINT,WM_TIMER};
    for(size_t i=0;i<sizeof(bypass)/sizeof(bypass[0]);i++){
        message.message=bypass[i];assert(!UI_ProcessDialogMessage(&message));
    }
    /* The command recorder uses its own keyboard hook and remains available. */
    CmdDlg_Show(g_hDlg,-1);assert(g_hCmdDlg && !mouseInstalled);
    SendMessageW(g_hCmdDlgType,CB_SETCURSEL,CMD_KEYS,0);CmdDlg_UpdateFields();
    Cmd_RecordStart();assert(keyboardInstalled && !mouseInstalled);
    Cmd_RecordStop();assert(!keyboardInstalled && !mouseInstalled);
    DestroyWindow(g_hCmdDlg);assert(!mouseInstalled);
    RecDlg_Show(g_hDlg,-1);assert(g_hRecDlg && IsWindowEnabled(g_hRecCanvas) && !mouseInstalled);
    DestroyWindow(g_hRecDlg);assert(!mouseInstalled);
    /* Layout saves also happen while the system mouse hook is detached. */
    g_settingsWindowWidth++;Settings_SaveSize();assert(saves>0 && !mouseInstalled);
    CloseSettings();assert(mouseInstalled && installs==priorInstalls+1);

    OpenSettings();Gesture_Stop();g_enabled=0;
    CloseSettings();assert(!mouseInstalled); /* Stay paused on close. */
    OpenSettings();g_enabled=1;Gesture_Start();assert(!mouseInstalled);
    CloseSettings();assert(mouseInstalled); /* Enable during editing, then close. */
    OpenSettings();Gesture_Stop();CloseSettings();assert(!mouseInstalled); /* Shutdown. */
    Gesture_Start();priorInstalls=installs;
    failSettingsWindow=1;UI_Show();failSettingsWindow=0;
    assert(!g_hDlg && !g_uiEditing && !Gesture_IsSuspended());
    assert(mouseInstalled && installs==priorInstalls+1 && reportedErrors==1);
    Gesture_Stop();assert(!mouseInstalled && !keyboardInstalled);
    puts("PASS: settings detach before scan/create/save; tabs, recording, repeated open, close, pause, enable, shutdown and creation failure");
    return 0;
}
