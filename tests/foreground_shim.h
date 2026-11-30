/* Tests run on a desktop that is never shown (tests/hidden_desktop.c). There
   Windows names no foreground window at all: GetForegroundWindow is NULL and
   SetForegroundWindow fails. This stands in for the two: the window last asked
   to be the foreground window is it, for as long as it is visible. On the
   normal desktop the real functions are used unchanged.

   Include after <windows.h>, then map the names for the code under test:
       #define GetForegroundWindow Shim_GetForegroundWindow
       #define SetForegroundWindow Shim_SetForegroundWindow */
#ifndef SC_FOREGROUND_SHIM_H
#define SC_FOREGROUND_SHIM_H

static HWND g_shimForeground;

static int Shim_HiddenDesktop(void)
{
    static int hidden = -1;
    if (hidden < 0) {
        wchar_t name[64] = L"";
        GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, name, sizeof(name), NULL);
        hidden = lstrcmpiW(name, L"Default") != 0;
    }
    return hidden;
}

static HWND Shim_GetForegroundWindow(void)
{
    if (!Shim_HiddenDesktop()) return GetForegroundWindow();
    return g_shimForeground && IsWindow(g_shimForeground) && IsWindowVisible(g_shimForeground) ? g_shimForeground : NULL;
}

static BOOL Shim_SetForegroundWindow(HWND window)
{
    if (!Shim_HiddenDesktop()) return SetForegroundWindow(window);
    if (!IsWindow(window)) return FALSE;
    g_shimForeground = window;
    /* As on the normal desktop, a window of this thread also becomes its active window. */
    if (GetWindowThreadProcessId(window, NULL) == GetCurrentThreadId()) SetActiveWindow(window);
    return TRUE;
}

#endif
