/* Popup menus in the interface style. While a menu is open its items are
   owner-drawn; afterwards their text and type are restored, so code that
   edits the menu (language, check marks) keeps working with plain items.
   The owner window forwards WM_MEASUREITEM / WM_DRAWITEM for ODT_MENU to
   SkinMenu_Measure / SkinMenu_Draw. Include after skin.h and skin_draw.h. */
#ifndef SC_SKIN_MENU_H
#define SC_SKIN_MENU_H

#define SKIN_MENU_MAX 96

typedef struct {
    wchar_t text[128];
    UINT type;
    int submenu;
} SkinMenuItem;

static SkinMenuItem g_skinMenuItems[SKIN_MENU_MAX];
static int g_skinMenuCount;
static const UiSkin *g_skinMenuSkin;
static HFONT g_skinMenuFont;
static HBRUSH g_skinMenuBrush;
static int g_skinMenuDpi = 96;

static int SkinMenu_Scale(int value) { return MulDiv(value, g_skinMenuDpi, 96); }

static void SkinMenu_Convert(HMENU menu)
{
    int count = GetMenuItemCount(menu);
    for (int i = 0; i < count && g_skinMenuCount < SKIN_MENU_MAX; i++) {
        SkinMenuItem *item = &g_skinMenuItems[g_skinMenuCount];
        MENUITEMINFOW info = {0};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_FTYPE | MIIM_STRING | MIIM_SUBMENU;
        info.dwTypeData = item->text;
        info.cch = 128;
        item->text[0] = 0;
        if (!GetMenuItemInfoW(menu, i, TRUE, &info) || (info.fType & MFT_OWNERDRAW)) continue;
        item->type = info.fType;
        item->submenu = info.hSubMenu != NULL;
        g_skinMenuCount++;
        MENUITEMINFOW owner = {0};
        owner.cbSize = sizeof(owner);
        owner.fMask = MIIM_FTYPE | MIIM_DATA;
        owner.fType = info.fType | MFT_OWNERDRAW;
        owner.dwItemData = (ULONG_PTR)item;
        SetMenuItemInfoW(menu, i, TRUE, &owner);
        if (info.hSubMenu) SkinMenu_Convert(info.hSubMenu);
    }
    MENUINFO background = {0};
    background.cbSize = sizeof(background);
    background.fMask = MIM_BACKGROUND;
    background.hbrBack = g_skinMenuBrush;
    SetMenuInfo(menu, &background);
}

static void SkinMenu_Restore(HMENU menu)
{
    int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; i++) {
        MENUITEMINFOW info = {0};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_FTYPE | MIIM_DATA | MIIM_SUBMENU;
        if (!GetMenuItemInfoW(menu, i, TRUE, &info)) continue;
        SkinMenuItem *item = (SkinMenuItem*)info.dwItemData;
        if (info.hSubMenu) SkinMenu_Restore(info.hSubMenu);
        if (!(info.fType & MFT_OWNERDRAW) || item < g_skinMenuItems || item >= g_skinMenuItems + SKIN_MENU_MAX)
            continue;
        MENUITEMINFOW plain = {0};
        plain.cbSize = sizeof(plain);
        plain.fMask = MIIM_FTYPE | MIIM_DATA | ((item->type & MFT_SEPARATOR) ? 0 : MIIM_STRING);
        plain.fType = item->type;
        plain.dwItemData = 0;
        plain.dwTypeData = item->text;
        SetMenuItemInfoW(menu, i, TRUE, &plain);
    }
    MENUINFO background = {0};
    background.cbSize = sizeof(background);
    background.fMask = MIM_BACKGROUND;
    background.hbrBack = NULL;
    SetMenuInfo(menu, &background);
}

/* Shows a menu like TrackPopupMenu, drawn in the given style. */
static int SkinMenu_Track(HMENU menu, UINT flags, int x, int y, HWND owner, const UiSkin *skin, int dpi)
{
    g_skinMenuSkin = skin;
    g_skinMenuDpi = dpi >= 96 ? dpi : 96;
    g_skinMenuCount = 0;
    g_skinMenuBrush = CreateSolidBrush(skin->card);
    g_skinMenuFont = CreateFontW(-MulDiv(9, g_skinMenuDpi, 72), 0, 0, 0, skin->pop ? FW_BOLD : FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FF_DONTCARE, L"Microsoft YaHei UI");
    int skinned = g_skinMenuBrush && g_skinMenuFont;
    if (skinned) SkinMenu_Convert(menu);
    int result = (int)TrackPopupMenu(menu, flags, x, y, 0, owner, NULL);
    if (skinned) SkinMenu_Restore(menu);
    if (g_skinMenuFont) DeleteObject(g_skinMenuFont);
    if (g_skinMenuBrush) DeleteObject(g_skinMenuBrush);
    g_skinMenuFont = NULL;
    g_skinMenuBrush = NULL;
    g_skinMenuCount = 0;
    return result;
}

static void SkinMenu_Measure(MEASUREITEMSTRUCT *measure)
{
    const SkinMenuItem *item = (const SkinMenuItem*)measure->itemData;
    if (!item || !g_skinMenuFont) return;
    if (item->type & MFT_SEPARATOR) {
        measure->itemWidth = 0;
        measure->itemHeight = SkinMenu_Scale(9);
        return;
    }
    HDC dc = GetDC(NULL);
    HFONT old = SelectObject(dc, g_skinMenuFont);
    RECT text = {0, 0, 0, 0};
    DrawTextW(dc, item->text, -1, &text, DT_SINGLELINE | DT_CALCRECT);
    SelectObject(dc, old);
    ReleaseDC(NULL, dc);
    measure->itemWidth = text.right + SkinMenu_Scale(60);
    measure->itemHeight = SkinMenu_Scale(30);
}

/* Sky: the pointed item fills with the accent. Pop: it turns yellow with an
   ink outline; separators are ink rules. */
static void SkinMenu_Draw(const DRAWITEMSTRUCT *draw)
{
    const UiSkin *s = g_skinMenuSkin;
    const SkinMenuItem *item = (const SkinMenuItem*)draw->itemData;
    if (!s || !item) return;
    HDC dc = draw->hDC;
    RECT rect = draw->rcItem;
    Skin_ColorRect(dc, rect, s->card);
    if (item->type & MFT_SEPARATOR) {
        int line = s->pop ? SkinMenu_Scale(2) : 1;
        int y = (rect.top + rect.bottom - line) / 2;
        Skin_ColorRect(dc, (RECT){rect.left + SkinMenu_Scale(8), y, rect.right - SkinMenu_Scale(8), y + line},
                       s->pop ? s->border : s->separator);
        return;
    }
    int disabled = (draw->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0;
    int selected = (draw->itemState & ODS_SELECTED) && !disabled;
    int checked = (draw->itemState & ODS_CHECKED) != 0;
    if (selected) {
        RECT body = rect;
        InflateRect(&body, -SkinMenu_Scale(4), -SkinMenu_Scale(1));
        Skin_RoundFill(dc, &body, SkinMenu_Scale(16), s->accent);
        if (s->pop) Skin_RoundStroke(dc, &body, SkinMenu_Scale(16), SkinMenu_Scale(2), s->border);
    }
    COLORREF ink = disabled ? s->disabled : selected ? s->onAccent : s->text;
    int middle = (rect.top + rect.bottom) / 2;
    int width = s->pop ? SkinMenu_Scale(2) : (SkinMenu_Scale(1) > 1 ? SkinMenu_Scale(2) : 2);
    if (checked) {
        int x = rect.left + SkinMenu_Scale(14);
        Skin_LineAA(dc, x - SkinMenu_Scale(4), middle, x - SkinMenu_Scale(1), middle + SkinMenu_Scale(3), width, ink);
        Skin_LineAA(dc, x - SkinMenu_Scale(1), middle + SkinMenu_Scale(3), x + SkinMenu_Scale(5), middle - SkinMenu_Scale(4), width, ink);
    }
    HFONT old = SelectObject(dc, g_skinMenuFont);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ink);
    RECT text = {rect.left + SkinMenu_Scale(30), rect.top, rect.right - SkinMenu_Scale(24), rect.bottom};
    DrawTextW(dc, item->text, -1, &text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS |
              ((draw->itemState & ODS_NOACCEL) ? DT_HIDEPREFIX : 0));
    SelectObject(dc, old);
    if (item->submenu) {
        int x = rect.right - SkinMenu_Scale(14);
        Skin_LineAA(dc, x - SkinMenu_Scale(2), middle - SkinMenu_Scale(4), x + SkinMenu_Scale(2), middle, width, ink);
        Skin_LineAA(dc, x + SkinMenu_Scale(2), middle, x - SkinMenu_Scale(2), middle + SkinMenu_Scale(4), width, ink);
        /* Keep Windows from drawing its own arrow over this one. */
        ExcludeClipRect(dc, rect.left, rect.top, rect.right, rect.bottom);
    }
}

/* Forwards owner-draw menu messages; returns 1 when the message was a menu's. */
static int SkinMenu_HandleMessage(UINT msg, LPARAM lp)
{
    if (msg == WM_MEASUREITEM && ((MEASUREITEMSTRUCT*)lp)->CtlType == ODT_MENU) {
        SkinMenu_Measure((MEASUREITEMSTRUCT*)lp);
        return 1;
    }
    if (msg == WM_DRAWITEM && ((DRAWITEMSTRUCT*)lp)->CtlType == ODT_MENU) {
        SkinMenu_Draw((DRAWITEMSTRUCT*)lp);
        return 1;
    }
    return 0;
}

#endif
