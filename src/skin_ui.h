/* Skinning for windows built from native controls: Settings and its dialogs.
   Controls keep their behaviour; only their look follows the interface style.
   - The window paints its background, the group-box cards and a rounded
     field around every edit and list in WM_ERASEBKGND (SkinUi_PaintWindow).
     Group boxes become transparent placeholders for those cards.
   - Edits and lists lose their native border and sit inside that field.
   - Combo boxes, the trackbar and list headers paint themselves here.
   - Buttons, switches and two-part switches use custom draw; list rows
     take the skin colours.
   Include after skin.h and skin_draw.h. The includer provides UI_Skin()
   and SCALE(). */
#ifndef SC_SKIN_UI_H
#define SC_SKIN_UI_H

#define SKIN_FIELD_PAD_X 8   /* an edit sits this far inside its field */
#define SKIN_FIELD_PAD_Y 4
#define SKIN_LIST_PAD 4      /* a list sits this far inside its panel */
#define SKIN_CARD_MARGIN 4   /* group boxes reserve room for the Pop shadow */
#define SKIN_TITLE_BAND 30   /* card title band */

static HFONT g_skinBoldFont, g_skinBoldBase;
static struct { COLORREF color; HBRUSH brush; } g_skinBrushes[16];

/* Brushes for WM_CTLCOLOR*: a few colours per style, created once. */
static HBRUSH SkinUi_Brush(COLORREF color)
{
    const int count = (int)(sizeof(g_skinBrushes) / sizeof(g_skinBrushes[0]));
    for (int i = 0; i < count; i++)
        if (g_skinBrushes[i].brush && g_skinBrushes[i].color == color) return g_skinBrushes[i].brush;
    int slot = count - 1;
    for (int i = 0; i < count; i++) if (!g_skinBrushes[i].brush) { slot = i; break; }
    if (g_skinBrushes[slot].brush) DeleteObject(g_skinBrushes[slot].brush);
    g_skinBrushes[slot].brush = CreateSolidBrush(color);
    g_skinBrushes[slot].color = color;
    return g_skinBrushes[slot].brush;
}

static HFONT SkinUi_BoldFont(HFONT base)
{
    if (g_skinBoldFont && g_skinBoldBase == base) return g_skinBoldFont;
    LOGFONTW font;
    if (!base || !GetObjectW(base, sizeof(font), &font)) return base;
    font.lfWeight = FW_BOLD;
    HFONT bold = CreateFontIndirectW(&font);
    if (!bold) return base;
    if (g_skinBoldFont) DeleteObject(g_skinBoldFont);
    g_skinBoldFont = bold;
    g_skinBoldBase = base;
    return bold;
}

static void SkinUi_ReleaseResources(void)
{
    for (int i = 0; i < (int)(sizeof(g_skinBrushes) / sizeof(g_skinBrushes[0])); i++) {
        if (g_skinBrushes[i].brush) DeleteObject(g_skinBrushes[i].brush);
        g_skinBrushes[i].brush = NULL;
    }
    if (g_skinBoldFont) DeleteObject(g_skinBoldFont);
    g_skinBoldFont = g_skinBoldBase = NULL;
    Skin_DeleteShapeSurface();
}

static int SkinUi_ClassIs(HWND control, const wchar_t *name)
{
    wchar_t className[32];
    return control && GetClassNameW(control, className, 32) && !lstrcmpiW(className, name);
}

static int SkinUi_ButtonType(HWND control)
{
    return (int)(GetWindowLongPtrW(control, GWL_STYLE) & BS_TYPEMASK);
}

static int SkinUi_IsGroup(HWND control)
{
    return SkinUi_ClassIs(control, L"Button") && SkinUi_ButtonType(control) == BS_GROUPBOX;
}

static int SkinUi_IsEdit(HWND control) { return SkinUi_ClassIs(control, L"Edit"); }
/* Lists, list boxes and custom panels (SC_SkinPanel) sit inside a panel. */
static int SkinUi_IsList(HWND control)
{
    return SkinUi_ClassIs(control, WC_LISTVIEWW) || SkinUi_ClassIs(control, L"ListBox") ||
           GetPropW(control, L"SC_SkinPanel") != NULL;
}

static RECT SkinUi_RectIn(HWND control, HWND parent)
{
    RECT rect;
    GetWindowRect(control, &rect);
    MapWindowPoints(NULL, parent, (POINT*)&rect, 2);
    return rect;
}

static RECT SkinUi_CardRect(HWND group, HWND parent)
{
    RECT card = SkinUi_RectIn(group, parent);
    card.right -= SCALE(SKIN_CARD_MARGIN);
    card.bottom -= SCALE(SKIN_CARD_MARGIN);
    return card;
}

/* The rounded field drawn around an edit or a list. Controls placed by
   SkinUi_AttachDialog carry their own insets (96-DPI pixels). */
static RECT SkinUi_FieldBox(HWND control, HWND parent)
{
    RECT box = SkinUi_RectIn(control, parent);
    int padX = (int)(INT_PTR)GetPropW(control, L"SC_SkinPadX");
    int padY = (int)(INT_PTR)GetPropW(control, L"SC_SkinPadY");
    if (padX || padY) InflateRect(&box, SCALE(padX), SCALE(padY));
    else if (SkinUi_IsList(control)) InflateRect(&box, SCALE(SKIN_LIST_PAD), SCALE(SKIN_LIST_PAD));
    else InflateRect(&box, SCALE(SKIN_FIELD_PAD_X), SCALE(SKIN_FIELD_PAD_Y));
    return box;
}

/* Anything wholly inside a visible card sits on the card colour. */
static COLORREF SkinUi_SurfaceAt(HWND parent, const RECT *rect)
{
    for (HWND child = GetWindow(parent, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        if (!IsWindowVisible(child) || !SkinUi_IsGroup(child)) continue;
        RECT card = SkinUi_CardRect(child, parent);
        if (rect->left >= card.left && rect->top >= card.top &&
            rect->right <= card.right && rect->bottom <= card.bottom) return UI_Skin()->card;
    }
    return UI_Skin()->window;
}

static COLORREF SkinUi_SurfaceOf(HWND control)
{
    HWND parent = GetParent(control);
    RECT rect = SkinUi_RectIn(control, parent);
    return SkinUi_SurfaceAt(parent, &rect);
}

/* Pop card header strips; the group-box ID picks a stable colour. */
static COLORREF SkinUi_StripColor(HWND group)
{
    static const COLORREF strips[5] = {RGB(255,143,184), RGB(110,231,183), RGB(142,197,255),
                                       RGB(201,182,255), RGB(255,169,77)};
    return strips[(unsigned)GetDlgCtrlID(group) % 5];
}

static int SkinUi_FieldDiameter(void) { return SCALE(UI_Skin()->pop ? 20 : 16); }

static COLORREF SkinUi_FieldFill(int focused, int enabled, int list)
{
    const UiSkin *s = UI_Skin();
    if (!enabled) return s->buttonDisabled;
    if (focused && s->pop && !list) return s->tint;
    return s->card;
}

/* Sky: hairline that turns into an accent ring on focus.
   Pop: ink outline; a focused field turns light yellow. */
static void SkinUi_DrawField(HDC dc, const RECT *box, int focused, int enabled, int list)
{
    const UiSkin *s = UI_Skin();
    int diameter = SkinUi_FieldDiameter();
    Skin_RoundFill(dc, box, diameter, SkinUi_FieldFill(focused, enabled, list));
    int width = s->pop || focused ? SCALE(2) : SCALE(1);
    COLORREF edge = !enabled ? s->buttonDisabledEdge : s->pop ? s->border :
                    focused ? s->accent : s->controlBorder;
    Skin_RoundStroke(dc, box, diameter, width, edge);
}

static void SkinUi_DrawCard(HDC dc, HWND group, const RECT *card)
{
    const UiSkin *s = UI_Skin();
    int diameter = SCALE(s->cardRadius * 2);
    int band = SCALE(SKIN_TITLE_BAND);
    if (s->cardShadow) {
        RECT shadow = *card;
        OffsetRect(&shadow, SCALE(s->cardShadow), SCALE(s->cardShadow));
        Skin_RoundFill(dc, &shadow, diameter, s->shadow);
    }
    Skin_RoundFill(dc, card, diameter, s->card);
    if (s->pop) {
        RECT strip = {card->left, card->top, card->right, card->top + band + diameter / 2};
        Skin_RoundFill(dc, &strip, diameter, SkinUi_StripColor(group));
        Skin_ColorRect(dc, (RECT){card->left, card->top + band, card->right,
                                  card->top + band + diameter / 2}, s->card);
        Skin_ColorRect(dc, (RECT){card->left, card->top + band - SCALE(s->cardBorder),
                                  card->right, card->top + band}, s->border);
    }
    Skin_RoundStroke(dc, card, diameter, SCALE(s->cardBorder), s->border);
    wchar_t title[128];
    if (!GetWindowTextW(group, title, 128)) return;
    HFONT old = SelectObject(dc, SkinUi_BoldFont((HFONT)SendMessageW(group, WM_GETFONT, 0, 0)));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, s->text);
    RECT text = {card->left + SCALE(14), card->top + (s->pop ? 0 : SCALE(4)),
                 card->right - SCALE(14), card->top + band};
    DrawTextW(dc, title, -1, &text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, old);
}

/* Background, cards and fields. Child controls paint over this. */
static void SkinUi_PaintWindow(HWND window, HDC dc)
{
    const UiSkin *s = UI_Skin();
    RECT client;
    GetClientRect(window, &client);
    Skin_ColorRect(dc, client, s->window);
    for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
        if (IsWindowVisible(child) && SkinUi_IsGroup(child)) {
            RECT card = SkinUi_CardRect(child, window);
            SkinUi_DrawCard(dc, child, &card);
        }
    HWND focus = GetFocus();
    for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
        if (IsWindowVisible(child) && (SkinUi_IsEdit(child) || SkinUi_IsList(child))) {
            RECT box = SkinUi_FieldBox(child, window);
            SkinUi_DrawField(dc, &box, focus == child, IsWindowEnabled(child), SkinUi_IsList(child));
        }
}

/* Repaints a field (and what it holds) after focus or enabled changes. */
static void SkinUi_InvalidateField(HWND control)
{
    HWND parent = GetParent(control);
    RECT box = SkinUi_FieldBox(control, parent);
    InflateRect(&box, 1, 1);
    RedrawWindow(parent, &box, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

/* Runs a message the native control may answer by painting at once,
   then lets the next WM_PAINT draw the skinned version instead. */
static LRESULT SkinUi_Quiet(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    int visible = (GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_VISIBLE) != 0;
    if (visible) SendMessageW(hWnd, WM_SETREDRAW, FALSE, 0);
    LRESULT result = DefSubclassProc(hWnd, msg, wp, lp);
    if (visible) SendMessageW(hWnd, WM_SETREDRAW, TRUE, 0);
    return result;
}

typedef void (*SkinUiPainter)(HWND, HDC);

static void SkinUi_PaintBuffered(HWND hWnd, SkinUiPainter painter)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hWnd, &ps);
    RECT client;
    GetClientRect(hWnd, &client);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bitmap = mem ? CreateCompatibleBitmap(dc, client.right, client.bottom) : NULL;
    if (bitmap) {
        HBITMAP old = SelectObject(mem, bitmap);
        painter(hWnd, mem);
        BitBlt(dc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bitmap);
    } else {
        painter(hWnd, dc);
    }
    if (mem) DeleteDC(mem);
    EndPaint(hWnd, &ps);
}

/* Group boxes draw nothing; the window paints their cards. */
static LRESULT CALLBACK SkinUi_GroupProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp,
                                         UINT_PTR id, DWORD_PTR data)
{
    (void)data;
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hWnd, &ps);
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PRINTCLIENT:
        return 0;
    case WM_SETTEXT:
    case WM_ENABLE:
    case WM_UPDATEUISTATE: {
        LRESULT result = SkinUi_Quiet(hWnd, msg, wp, lp);
        HWND parent = GetParent(hWnd);
        RECT rect = SkinUi_RectIn(hWnd, parent);
        RedrawWindow(parent, &rect, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
        return result;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(hWnd, SkinUi_GroupProc, id);
        break;
    }
    return DefSubclassProc(hWnd, msg, wp, lp);
}

static void SkinUi_DrawChevron(HDC dc, int x, int y, COLORREF color)
{
    int width = UI_Skin()->pop ? SCALE(2) : SCALE(1);
    Skin_LineAA(dc, x - SCALE(4), y - SCALE(2), x, y + SCALE(2), width, color);
    Skin_LineAA(dc, x, y + SCALE(2), x + SCALE(4), y - SCALE(2), width, color);
}

static void SkinUi_PaintCombo(HWND combo, HDC dc)
{
    const UiSkin *s = UI_Skin();
    RECT client;
    GetClientRect(combo, &client);
    Skin_ColorRect(dc, client, SkinUi_SurfaceOf(combo));
    int enabled = IsWindowEnabled(combo);
    int open = (int)SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0);
    HWND focus = GetFocus();
    int focused = focus == combo || (focus && IsChild(combo, focus)) || open;
    int editable = (GetWindowLongPtrW(combo, GWL_STYLE) & 3) == CBS_DROPDOWN;
    int hot = GetPropW(combo, L"SC_SkinHot") != NULL;
    SkinUi_DrawField(dc, &client, focused, enabled, 0);
    if (hot && enabled && !focused && !s->pop)
        Skin_RoundStroke(dc, &client, SkinUi_FieldDiameter(), SCALE(1), s->secondary);
    wchar_t text[256] = L"";
    int row = editable ? -1 : (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
    if (row >= 0 && SendMessageW(combo, CB_GETLBTEXTLEN, row, 0) < 256)
        SendMessageW(combo, CB_GETLBTEXT, row, (LPARAM)text);
    HFONT old = SelectObject(dc, (HFONT)SendMessageW(combo, WM_GETFONT, 0, 0));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, enabled ? s->text : s->disabled);
    RECT textRect = {client.left + SCALE(10), client.top, client.right - SCALE(26), client.bottom};
    DrawTextW(dc, text, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, old);
    SkinUi_DrawChevron(dc, client.right - SCALE(14), (client.top + client.bottom) / 2,
                       !enabled ? s->disabled : s->pop ? s->text : s->secondary);
}

/* An editable combo box keeps its edit inside the rounded field: clear of
   the outline and corners, left of the arrow, text in line with the other
   fields. The combo box re-places its edit whenever its layout changes, so
   the edit corrects every move. */
static LRESULT CALLBACK SkinUi_ComboEditProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp,
                                             UINT_PTR id, DWORD_PTR data)
{
    (void)data;
    if (msg == WM_WINDOWPOSCHANGING) {
        WINDOWPOS *pos = (WINDOWPOS*)lp;
        HWND combo = GetParent(hWnd);
        RECT client, now;
        if (combo && GetClientRect(combo, &client) && client.bottom > 0 && GetWindowRect(hWnd, &now)) {
            int height = (pos->flags & SWP_NOSIZE) ? now.bottom - now.top : pos->cy;
            int limit = client.bottom - 2 * SCALE(4);
            if (height > limit) height = limit;
            if (height < 1) height = 1;
            pos->x = SCALE(8);
            pos->y = (client.bottom - height) / 2;
            pos->cx = client.right - SCALE(8) - SCALE(28);
            pos->cy = height;
            pos->flags &= ~(SWP_NOMOVE | SWP_NOSIZE);
        }
    }
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(hWnd, SkinUi_ComboEditProc, id);
    return DefSubclassProc(hWnd, msg, wp, lp);
}

static void SkinUi_ComboEditPlace(HWND combo)
{
    if ((GetWindowLongPtrW(combo, GWL_STYLE) & 3) != CBS_DROPDOWN) return;
    COMBOBOXINFO info = {0};
    info.cbSize = sizeof(info);
    if (!GetComboBoxInfo(combo, &info) || !info.hwndItem) return;
    SetWindowSubclass(info.hwndItem, SkinUi_ComboEditProc, 1, 0);
    SetWindowPos(info.hwndItem, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(combo, NULL, FALSE);
}

static void SkinUi_TrackHover(HWND hWnd)
{
    if (GetPropW(hWnd, L"SC_SkinHot")) return;
    SetPropW(hWnd, L"SC_SkinHot", (HANDLE)1);
    TRACKMOUSEEVENT track = {sizeof(track), TME_LEAVE, hWnd, 0};
    TrackMouseEvent(&track);
    InvalidateRect(hWnd, NULL, FALSE);
}

static LRESULT CALLBACK SkinUi_ComboProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp,
                                         UINT_PTR id, DWORD_PTR data)
{
    (void)data;
    switch (msg) {
    case WM_PAINT:
        SkinUi_PaintBuffered(hWnd, SkinUi_PaintCombo);
        return 0;
    case WM_PRINTCLIENT:
        SkinUi_PaintCombo(hWnd, (HDC)wp);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE:
        SkinUi_TrackHover(hWnd);
        break;
    case WM_MOUSELEAVE:
        RemovePropW(hWnd, L"SC_SkinHot");
        InvalidateRect(hWnd, NULL, FALSE);
        break;
    case WM_SETFOCUS: case WM_KILLFOCUS: case WM_ENABLE: case WM_SETTEXT:
    case CB_SETCURSEL: case CB_SHOWDROPDOWN: case WM_CAPTURECHANGED:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_KEYDOWN: case WM_CHAR: case WM_MOUSEWHEEL: {
        LRESULT result = DefSubclassProc(hWnd, msg, wp, lp);
        InvalidateRect(hWnd, NULL, FALSE);
        return result;
    }
    case WM_SETFONT:
    case CB_SETITEMHEIGHT: {
        /* Both re-select an editable combo's text; keep it unselected unless
           the user is typing in it. */
        LRESULT result = DefSubclassProc(hWnd, msg, wp, lp);
        HWND focus = GetFocus();
        if ((GetWindowLongPtrW(hWnd, GWL_STYLE) & 3) == CBS_DROPDOWN && focus != hWnd &&
            !(focus && IsChild(hWnd, focus)))
            DefSubclassProc(hWnd, CB_SETEDITSEL, 0, MAKELPARAM(0xFFFF, 0));
        SkinUi_ComboEditPlace(hWnd);
        InvalidateRect(hWnd, NULL, FALSE);
        return result;
    }
    case WM_NCDESTROY:
        RemovePropW(hWnd, L"SC_SkinHot");
        RemoveWindowSubclass(hWnd, SkinUi_ComboProc, id);
        break;
    }
    return DefSubclassProc(hWnd, msg, wp, lp);
}

/* A closed combo box is 26 px tall, like the fields; list rows are taller
   than the system default so they are easy to hit. */
static void SkinUi_SetComboHeight(HWND combo)
{
    int height = SCALE(26);
    RECT rect;
    GetWindowRect(combo, &rect);
    int field = (int)SendMessageW(combo, CB_GETITEMHEIGHT, (WPARAM)-1, 0);
    int current = rect.bottom - rect.top;
    if (field > 0 && current > 0 && current != height)
        SendMessageW(combo, CB_SETITEMHEIGHT, (WPARAM)-1, field + height - current);
    SendMessageW(combo, CB_SETITEMHEIGHT, 0, SCALE(26));
    SkinUi_ComboEditPlace(combo);
}

static void SkinUi_PaintHeader(HWND header, HDC dc)
{
    const UiSkin *s = UI_Skin();
    RECT client;
    GetClientRect(header, &client);
    Skin_ColorRect(dc, client, s->pop ? s->hover : RGB(248,248,250));
    HFONT old = SelectObject(dc, SkinUi_BoldFont((HFONT)SendMessageW(header, WM_GETFONT, 0, 0)));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, s->pop ? s->text : s->secondary);
    int count = (int)SendMessageW(header, HDM_GETITEMCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        RECT item;
        if (!SendMessageW(header, HDM_GETITEMRECT, i, (LPARAM)&item)) continue;
        wchar_t text[64] = L"";
        HDITEMW info = {0};
        info.mask = HDI_TEXT;
        info.pszText = text;
        info.cchTextMax = 64;
        SendMessageW(header, HDM_GETITEMW, i, (LPARAM)&info);
        RECT textRect = {item.left + SCALE(8), item.top, item.right - SCALE(8), item.bottom};
        DrawTextW(dc, text, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        Skin_ColorRect(dc, (RECT){item.right - 1, item.top + SCALE(6), item.right, item.bottom - SCALE(6)},
                       s->pop ? s->separator : s->border);
    }
    int line = s->pop ? SCALE(2) : 1;
    Skin_ColorRect(dc, (RECT){client.left, client.bottom - line, client.right, client.bottom}, s->border);
    SelectObject(dc, old);
}

static LRESULT CALLBACK SkinUi_HeaderProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp,
                                          UINT_PTR id, DWORD_PTR data)
{
    (void)data;
    switch (msg) {
    case WM_PAINT:
        SkinUi_PaintBuffered(hWnd, SkinUi_PaintHeader);
        return 0;
    case WM_PRINTCLIENT:
        SkinUi_PaintHeader(hWnd, (HDC)wp);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_NCDESTROY:
        RemoveWindowSubclass(hWnd, SkinUi_HeaderProc, id);
        break;
    }
    return DefSubclassProc(hWnd, msg, wp, lp);
}

/* Applies list colours and repaints every control. */
static void SkinUi_Refresh(HWND window)
{
    const UiSkin *s = UI_Skin();
    for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        if (!SkinUi_ClassIs(child, WC_LISTVIEWW)) continue;
        SendMessageW(child, LVM_SETBKCOLOR, 0, s->card);
        SendMessageW(child, LVM_SETTEXTBKCOLOR, 0, s->card);
        SendMessageW(child, LVM_SETTEXTCOLOR, 0, s->text);
    }
    RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME |
                 RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static LRESULT CALLBACK SkinUi_TrackbarProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

/* Prepares every child of a window once, after its controls exist. */
static void SkinUi_Attach(HWND window)
{
    for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        if (SkinUi_IsGroup(child)) {
            SetWindowSubclass(child, SkinUi_GroupProc, 1, 0);
        } else if (SkinUi_IsEdit(child) || SkinUi_IsList(child)) {
            LONG_PTR style = GetWindowLongPtrW(child, GWL_STYLE);
            LONG_PTR exStyle = GetWindowLongPtrW(child, GWL_EXSTYLE);
            SetWindowLongPtrW(child, GWL_STYLE, style & ~WS_BORDER);
            SetWindowLongPtrW(child, GWL_EXSTYLE, exStyle & ~(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
            SetWindowPos(child, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_FRAMECHANGED);
            HWND header = SkinUi_ClassIs(child, WC_LISTVIEWW) ? (HWND)SendMessageW(child, LVM_GETHEADER, 0, 0) : NULL;
            if (header) SetWindowSubclass(header, SkinUi_HeaderProc, 1, 0);
        } else if (SkinUi_ClassIs(child, L"ComboBox")) {
            SetWindowSubclass(child, SkinUi_ComboProc, 1, 0);
        } else if (SkinUi_ClassIs(child, TRACKBAR_CLASSW)) {
            SetWindowSubclass(child, SkinUi_TrackbarProc, 1, 0);
        }
    }
    SkinUi_Refresh(window);
}

/* Dialogs were laid out around bordered native fields. Each edit, list or
   panel keeps its rectangle as its rounded box and moves inside it; the
   OK button (ID 101) becomes the primary button. */
static void SkinUi_AttachDialog(HWND window)
{
    for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        if (SkinUi_ClassIs(child, L"ComboBox")) {
            SkinUi_SetComboHeight(child);
            /* Resizing selects an editable combo's text; start unselected. */
            if ((GetWindowLongPtrW(child, GWL_STYLE) & 3) == CBS_DROPDOWN)
                SendMessageW(child, CB_SETEDITSEL, 0, MAKELPARAM(0xFFFF, 0));
            continue;
        }
        int list = SkinUi_IsList(child);
        if (!list && !SkinUi_IsEdit(child)) continue;
        RECT rect = SkinUi_RectIn(child, window);
        int height = MulDiv(rect.bottom - rect.top, 96, g_dpiScale);
        int padX = list ? SKIN_LIST_PAD : 6;
        int padY = list ? SKIN_LIST_PAD : height >= 40 ? 4 : height >= 24 ? 3 : 2;
        SetPropW(child, L"SC_SkinPadX", (HANDLE)(INT_PTR)padX);
        SetPropW(child, L"SC_SkinPadY", (HANDLE)(INT_PTR)padY);
        MoveWindow(child, rect.left + SCALE(padX), rect.top + SCALE(padY),
                   rect.right - rect.left - 2 * SCALE(padX), rect.bottom - rect.top - 2 * SCALE(padY), FALSE);
    }
    HWND ok = GetDlgItem(window, 101);
    if (ok && SkinUi_ClassIs(ok, L"Button")) SetPropW(ok, L"SC_SkinPrimary", (HANDLE)1);
    SkinUi_Attach(window);
}

/* WM_CTLCOLOR*: text and surface colours for statics, edits and lists. */
static LRESULT SkinUi_CtlColor(UINT msg, HDC dc, HWND control, int secondary)
{
    const UiSkin *s = UI_Skin();
    int enabled = IsWindowEnabled(control);
    COLORREF background;
    if (SkinUi_IsEdit(control)) background = SkinUi_FieldFill(GetFocus() == control, enabled, 0);
    else if (msg == WM_CTLCOLORLISTBOX) background = s->card;
    else background = SkinUi_SurfaceOf(control);
    SetTextColor(dc, !enabled ? s->disabled : secondary ? s->secondary : s->text);
    SetBkColor(dc, background);
    if (msg == WM_CTLCOLORSTATIC && !SkinUi_IsEdit(control)) SetBkMode(dc, TRANSPARENT);
    return (LRESULT)SkinUi_Brush(background);
}

static UINT SkinUi_PrefixFlags(HWND control)
{
    return (SendMessageW(control, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL) ? DT_HIDEPREFIX : 0;
}

static int SkinUi_ShowsFocus(HWND control)
{
    return !(SendMessageW(control, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
}

static void SkinUi_FocusRing(HDC dc, const RECT *body, COLORREF color)
{
    RECT ring = *body;
    InflateRect(&ring, -SCALE(3), -SCALE(3));
    Skin_RoundStroke(dc, &ring, SkinUi_FieldDiameter() - SCALE(6), 1, color);
}

static void SkinUi_DrawPush(HDC dc, HWND button, RECT rect, int primary, int disabled,
                            int pressed, int hot, int focus)
{
    const UiSkin *s = UI_Skin();
    int diameter = SkinUi_FieldDiameter();
    int shadow = s->pop ? SCALE(2) : 0;
    RECT body = rect;
    if (shadow) {
        body.right -= shadow;
        body.bottom -= shadow;
        if (pressed) OffsetRect(&body, shadow, shadow);
        else if (!disabled) {
            RECT under = body;
            OffsetRect(&under, shadow, shadow);
            Skin_RoundFill(dc, &under, diameter, s->shadow);
        }
    }
    COLORREF face = primary ? s->accent : s->buttonFace;
    if (disabled) face = s->buttonDisabled;
    else if (pressed) face = primary ? s->accentPressed : s->buttonPressed;
    else if (hot) face = primary ? s->accentHot : s->buttonHot;
    Skin_RoundFill(dc, &body, diameter, face);
    if (s->pop || !primary)
        Skin_RoundStroke(dc, &body, diameter, s->pop ? SCALE(2) : SCALE(1),
                         disabled ? s->buttonDisabledEdge : s->controlBorder);
    wchar_t text[128] = L"";
    GetWindowTextW(button, text, 128);
    HFONT font = (HFONT)SendMessageW(button, WM_GETFONT, 0, 0);
    HFONT old = SelectObject(dc, primary || s->pop ? SkinUi_BoldFont(font) : font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, disabled ? s->disabled : primary ? s->onAccent : s->text);
    DrawTextW(dc, text, -1, &body, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS |
              SkinUi_PrefixFlags(button));
    SelectObject(dc, old);
    if (focus) SkinUi_FocusRing(dc, &body, s->pop ? s->text : primary ? s->onAccent : s->accent);
}

/* A key-binding button reads like a field holding the shortcut. While it
   waits for a key press (SC_SkinKeyActive) it is filled like a selection. */
static void SkinUi_DrawKey(HDC dc, HWND button, RECT rect, int disabled, int focus)
{
    const UiSkin *s = UI_Skin();
    int waiting = !disabled && GetPropW(button, L"SC_SkinKeyActive") != NULL;
    if (waiting) {
        Skin_RoundFill(dc, &rect, SkinUi_FieldDiameter(), s->pop ? s->accent : s->tint);
        Skin_RoundStroke(dc, &rect, SkinUi_FieldDiameter(), SCALE(2), s->pop ? s->border : s->accent);
    } else {
        SkinUi_DrawField(dc, &rect, focus, !disabled, 0);
    }
    wchar_t text[128] = L"";
    GetWindowTextW(button, text, 128);
    HFONT font = (HFONT)SendMessageW(button, WM_GETFONT, 0, 0);
    HFONT old = SelectObject(dc, s->pop ? SkinUi_BoldFont(font) : font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, disabled ? s->disabled : waiting ? (s->pop ? s->onAccent : s->accent) : s->text);
    DrawTextW(dc, text, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, old);
}

/* Check boxes are drawn as switches; their label follows the track. */
static void SkinUi_DrawSwitch(HDC dc, HWND button, RECT rect, int checked, int disabled,
                              int hot, int focus)
{
    const UiSkin *s = UI_Skin();
    int width = SCALE(s->pop ? 40 : 36), height = SCALE(s->pop ? 22 : 20);
    int y = (rect.top + rect.bottom - height) / 2;
    RECT track = {rect.left, y, rect.left + width, y + height};
    if (s->pop) {
        if (!disabled) {
            RECT under = track;
            OffsetRect(&under, SCALE(2), SCALE(2));
            Skin_RoundFill(dc, &under, height, s->shadow);
        }
        Skin_RoundFill(dc, &track, height, disabled ? s->buttonDisabled :
                       checked ? s->stripDock : hot ? s->hover : s->card);
        Skin_RoundStroke(dc, &track, height, SCALE(2), disabled ? s->buttonDisabledEdge : s->border);
        int knob = height - SCALE(10);
        int x = checked ? track.right - SCALE(5) - knob : track.left + SCALE(5);
        RECT dot = {x, y + SCALE(5), x + knob, y + SCALE(5) + knob};
        Skin_RoundFill(dc, &dot, knob, disabled ? s->buttonDisabledEdge : s->text);
    } else {
        Skin_RoundFill(dc, &track, height, disabled ? s->buttonDisabled : checked ? s->accent :
                       hot ? RGB(209,209,214) : RGB(225,225,230));
        int knob = height - SCALE(4);
        int x = checked ? track.right - SCALE(2) - knob : track.left + SCALE(2);
        RECT dot = {x, y + SCALE(2), x + knob, y + SCALE(2) + knob};
        RECT lip = dot;
        OffsetRect(&lip, 0, 1);
        if (!disabled) Skin_RoundFill(dc, &lip, knob, RGB(190,190,196));
        Skin_RoundFill(dc, &dot, knob, disabled ? RGB(250,250,250) : RGB(255,255,255));
    }
    wchar_t text[128] = L"";
    GetWindowTextW(button, text, 128);
    HFONT old = SelectObject(dc, (HFONT)SendMessageW(button, WM_GETFONT, 0, 0));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, disabled ? s->disabled : s->text);
    RECT label = {track.right + SCALE(10), rect.top, rect.right, rect.bottom};
    DrawTextW(dc, text, -1, &label, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS |
              SkinUi_PrefixFlags(button));
    SelectObject(dc, old);
    if (focus) {
        RECT ring = track;
        InflateRect(&ring, SCALE(3), SCALE(3));
        if (ring.left < rect.left) ring.left = rect.left;
        Skin_RoundStroke(dc, &ring, height + SCALE(6), 1, s->pop ? s->text : s->accent);
    }
}

/* Push-like radio buttons marked SC_SkinSegment form one two-part switch:
   1 = first part, 2 = last part. */
static void SkinUi_DrawSegment(HDC dc, HWND button, RECT rect, int part, int checked,
                               int disabled, int hot, int focus)
{
    const UiSkin *s = UI_Skin();
    int diameter = SkinUi_FieldDiameter();
    RECT shape = rect;
    if (part == 1) shape.right += diameter;
    else shape.left -= diameter;
    int saved = SaveDC(dc);
    IntersectClipRect(dc, rect.left, rect.top, rect.right, rect.bottom);
    HFONT font = (HFONT)SendMessageW(button, WM_GETFONT, 0, 0);
    COLORREF ink;
    if (s->pop) {
        Skin_RoundFill(dc, &shape, diameter, disabled ? s->buttonDisabled : checked ? s->text :
                       hot ? s->hover : s->card);
        Skin_RoundStroke(dc, &shape, diameter, SCALE(2), disabled ? s->buttonDisabledEdge : s->border);
        if (part == 1)
            Skin_ColorRect(dc, (RECT){rect.right - SCALE(2), rect.top, rect.right, rect.bottom},
                           disabled ? s->buttonDisabledEdge : s->border);
        ink = disabled ? s->disabled : checked ? s->window : s->text;
        SelectObject(dc, SkinUi_BoldFont(font));
    } else {
        Skin_RoundFill(dc, &shape, diameter, RGB(232,232,237));
        if (checked) {
            RECT pill = rect;
            InflateRect(&pill, -SCALE(2), -SCALE(2));
            Skin_RoundFill(dc, &pill, diameter - SCALE(4), disabled ? s->buttonDisabled : s->card);
            Skin_RoundStroke(dc, &pill, diameter - SCALE(4), 1, RGB(214,214,220));
        } else if (hot && !disabled) {
            RECT pill = rect;
            InflateRect(&pill, -SCALE(2), -SCALE(2));
            Skin_RoundFill(dc, &pill, diameter - SCALE(4), RGB(222,222,228));
        }
        ink = disabled ? s->disabled : s->text;
        SelectObject(dc, checked ? SkinUi_BoldFont(font) : font);
    }
    wchar_t text[64] = L"";
    GetWindowTextW(button, text, 64);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ink);
    DrawTextW(dc, text, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS |
              SkinUi_PrefixFlags(button));
    if (focus) {
        RECT ring = rect;
        InflateRect(&ring, -SCALE(4), -SCALE(4));
        Skin_RoundStroke(dc, &ring, diameter - SCALE(6), 1, s->pop && checked ? s->window :
                         s->pop ? s->text : s->accent);
    }
    RestoreDC(dc, saved);
}

static LRESULT SkinUi_DrawButton(NMCUSTOMDRAW *draw)
{
    /* Everything is drawn at prepaint; skipping the erase stage would skip
       the whole paint. */
    if (draw->dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
    HWND button = draw->hdr.hwndFrom;
    LONG_PTR style = GetWindowLongPtrW(button, GWL_STYLE);
    int type = (int)(style & BS_TYPEMASK);
    int disabled = (draw->uItemState & CDIS_DISABLED) || !IsWindowEnabled(button);
    int pressed = (draw->uItemState & CDIS_SELECTED) != 0;
    int hot = (draw->uItemState & CDIS_HOT) != 0;
    int focus = (draw->uItemState & CDIS_FOCUS) && SkinUi_ShowsFocus(button);
    int checked = SendMessageW(button, BM_GETCHECK, 0, 0) == BST_CHECKED;
    int segment = (int)(INT_PTR)GetPropW(button, L"SC_SkinSegment");
    RECT rect = draw->rc;
    if (type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON) {
        Skin_ColorRect(draw->hdc, rect, SkinUi_SurfaceOf(button));
        if (GetPropW(button, L"SC_SkinKey")) SkinUi_DrawKey(draw->hdc, button, rect, disabled, focus);
        else SkinUi_DrawPush(draw->hdc, button, rect, GetPropW(button, L"SC_SkinPrimary") != NULL,
                             disabled, pressed, hot, focus);
    } else if (type == BS_AUTOCHECKBOX) {
        Skin_ColorRect(draw->hdc, rect, SkinUi_SurfaceOf(button));
        SkinUi_DrawSwitch(draw->hdc, button, rect, checked, disabled, hot, focus);
    } else if (type == BS_RADIOBUTTON && segment) {
        Skin_ColorRect(draw->hdc, rect, SkinUi_SurfaceOf(button));
        SkinUi_DrawSegment(draw->hdc, button, rect, segment, checked, disabled, hot, focus);
    } else {
        return CDRF_DODEFAULT;
    }
    return CDRF_SKIPDEFAULT;
}

/* The trackbar paints itself here: the native one caches its last image,
   which would keep the old style after a switch. */
static void SkinUi_PaintTrackbar(HWND bar, HDC dc)
{
    const UiSkin *s = UI_Skin();
    RECT client, channel, thumb;
    GetClientRect(bar, &client);
    Skin_ColorRect(dc, client, SkinUi_SurfaceOf(bar));
    SendMessageW(bar, TBM_GETCHANNELRECT, 0, (LPARAM)&channel);
    SendMessageW(bar, TBM_GETTHUMBRECT, 0, (LPARAM)&thumb);
    int enabled = IsWindowEnabled(bar);
    int centerX = (thumb.left + thumb.right) / 2, centerY = (thumb.top + thumb.bottom) / 2;
    int height = SCALE(s->pop ? 10 : 4);
    RECT track = {channel.left, centerY - height / 2, channel.right, centerY - height / 2 + height};
    Skin_RoundFill(dc, &track, height, s->pop ? s->card : RGB(225,225,230));
    RECT done = track;
    done.right = centerX;
    if (done.right - done.left > height)
        Skin_RoundFill(dc, &done, height, enabled ? s->accent : s->buttonDisabledEdge);
    if (s->pop) Skin_RoundStroke(dc, &track, height, SCALE(2), s->border);
    int size = SCALE(18);
    RECT knob = {centerX - size / 2, centerY - size / 2, centerX - size / 2 + size, centerY - size / 2 + size};
    if (s->pop) {
        RECT under = knob;
        OffsetRect(&under, SCALE(2), SCALE(2));
        Skin_RoundFill(dc, &under, SCALE(10), s->shadow);
        Skin_RoundFill(dc, &knob, SCALE(10), enabled ? s->card : s->buttonDisabled);
        Skin_RoundStroke(dc, &knob, SCALE(10), SCALE(2), s->border);
    } else {
        RECT ring = knob;
        InflateRect(&ring, 1, 1);
        Skin_RoundFill(dc, &ring, size + 2, RGB(200,200,206));
        Skin_RoundFill(dc, &knob, size, RGB(255,255,255));
    }
    if (GetFocus() == bar && SkinUi_ShowsFocus(bar)) {
        RECT ring = knob;
        InflateRect(&ring, SCALE(4), SCALE(4));
        Skin_RoundStroke(dc, &ring, s->pop ? SCALE(18) : size + SCALE(8), 1, s->pop ? s->text : s->accent);
    }
}

static LRESULT CALLBACK SkinUi_TrackbarProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp,
                                            UINT_PTR id, DWORD_PTR data)
{
    (void)data;
    switch (msg) {
    case WM_PAINT:
        SkinUi_PaintBuffered(hWnd, SkinUi_PaintTrackbar);
        return 0;
    case WM_PRINTCLIENT:
        SkinUi_PaintTrackbar(hWnd, (HDC)wp);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SETFOCUS: case WM_KILLFOCUS: case WM_ENABLE: case WM_UPDATEUISTATE:
    case TBM_SETPOS: case TBM_SETRANGE: case WM_KEYDOWN: case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_MOUSEWHEEL: {
        LRESULT result = DefSubclassProc(hWnd, msg, wp, lp);
        InvalidateRect(hWnd, NULL, FALSE);
        return result;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(hWnd, SkinUi_TrackbarProc, id);
        break;
    }
    return DefSubclassProc(hWnd, msg, wp, lp);
}

static LRESULT SkinUi_DrawListRow(NMLVCUSTOMDRAW *draw)
{
    const UiSkin *s = UI_Skin();
    if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if (draw->nmcd.dwDrawStage != CDDS_ITEMPREPAINT) return CDRF_DODEFAULT;
    int row = (int)draw->nmcd.dwItemSpec;
    int selected = (SendMessageW(draw->nmcd.hdr.hwndFrom, LVM_GETITEMSTATE, row, LVIS_SELECTED) & LVIS_SELECTED) != 0;
    draw->clrText = selected ? s->onAccent : s->text;
    draw->clrTextBk = selected ? s->accent : s->card;
    draw->nmcd.uItemState &= ~(CDIS_SELECTED | CDIS_FOCUS);
    return CDRF_NEWFONT;
}

/* Returns 1 and the custom-draw answer for controls this kit draws. */
static int SkinUi_CustomDraw(NMHDR *notification, LRESULT *result)
{
    if (notification->code != (UINT)NM_CUSTOMDRAW) return 0;
    HWND control = notification->hwndFrom;
    if (SkinUi_ClassIs(control, L"Button")) *result = SkinUi_DrawButton((NMCUSTOMDRAW*)notification);
    else if (SkinUi_ClassIs(control, WC_LISTVIEWW)) *result = SkinUi_DrawListRow((NMLVCUSTOMDRAW*)notification);
    else return 0;
    return 1;
}

/* Focus moves change field outlines. */
static void SkinUi_OnCommand(WPARAM wp, LPARAM lp)
{
    HWND control = (HWND)lp;
    WORD code = HIWORD(wp);
    if (control && (code == EN_SETFOCUS || code == EN_KILLFOCUS) && SkinUi_IsEdit(control))
        SkinUi_InvalidateField(control);
    else if (control && (code == CBN_SETFOCUS || code == CBN_KILLFOCUS) && SkinUi_ClassIs(control, L"ComboBox"))
        InvalidateRect(control, NULL, FALSE);
    else if (control && (code == LBN_SETFOCUS || code == LBN_KILLFOCUS) && SkinUi_ClassIs(control, L"ListBox"))
        SkinUi_InvalidateField(control);
}

static void SkinUi_OnNotify(const NMHDR *notification)
{
    if ((notification->code == (UINT)NM_SETFOCUS || notification->code == (UINT)NM_KILLFOCUS) &&
        SkinUi_ClassIs(notification->hwndFrom, WC_LISTVIEWW))
        SkinUi_InvalidateField(notification->hwndFrom);
}

/* Read-only edits ignore EM_SETCUEBANNER; SkinUi_SetHint stands in for it.
   The hint (a string that outlives the edit) shows while the edit is empty. */
static LRESULT CALLBACK SkinUi_HintProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp,
                                        UINT_PTR id, DWORD_PTR data)
{
    (void)data;
    const wchar_t *hint = (const wchar_t*)GetPropW(hWnd, L"SC_SkinHint");
    if ((msg == WM_PAINT || msg == WM_PRINTCLIENT) && hint && !GetWindowTextLengthW(hWnd)) {
        PAINTSTRUCT ps;
        HDC dc = msg == WM_PAINT ? BeginPaint(hWnd, &ps) : (HDC)wp;
        const UiSkin *s = UI_Skin();
        RECT client;
        GetClientRect(hWnd, &client);
        Skin_ColorRect(dc, client, SkinUi_FieldFill(GetFocus() == hWnd, IsWindowEnabled(hWnd), 0));
        HFONT old = SelectObject(dc, (HFONT)SendMessageW(hWnd, WM_GETFONT, 0, 0));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, s->secondary);
        RECT text = client;
        text.left += SCALE(2);
        DrawTextW(dc, hint, -1, &text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, old);
        if (msg == WM_PAINT) EndPaint(hWnd, &ps);
        return 0;
    }
    if (msg == WM_SETTEXT) {
        LRESULT result = DefSubclassProc(hWnd, msg, wp, lp);
        InvalidateRect(hWnd, NULL, TRUE);
        return result;
    }
    if (msg == WM_NCDESTROY) {
        RemovePropW(hWnd, L"SC_SkinHint");
        RemoveWindowSubclass(hWnd, SkinUi_HintProc, id);
    }
    return DefSubclassProc(hWnd, msg, wp, lp);
}

static void SkinUi_SetHint(HWND edit, const wchar_t *text)
{
    if (!edit) return;
    SetPropW(edit, L"SC_SkinHint", (HANDLE)text);
    SetWindowSubclass(edit, SkinUi_HintProc, 1, 0);
    InvalidateRect(edit, NULL, TRUE);
}

/* Owner-drawn combo box list rows. */
static void SkinUi_DrawComboItem(const DRAWITEMSTRUCT *draw)
{
    const UiSkin *s = UI_Skin();
    if (draw->itemID == (UINT)-1) {
        Skin_ColorRect(draw->hDC, draw->rcItem, s->card);
        return;
    }
    int selected = (draw->itemState & ODS_SELECTED) && !(draw->itemState & ODS_COMBOBOXEDIT);
    Skin_ColorRect(draw->hDC, draw->rcItem, selected ? s->accent : s->card);
    wchar_t text[256] = L"";
    if (SendMessageW(draw->hwndItem, CB_GETLBTEXTLEN, draw->itemID, 0) < 256)
        SendMessageW(draw->hwndItem, CB_GETLBTEXT, draw->itemID, (LPARAM)text);
    SetBkMode(draw->hDC, TRANSPARENT);
    SetTextColor(draw->hDC, selected ? s->onAccent : s->text);
    RECT textRect = draw->rcItem;
    textRect.left += SCALE(10);
    textRect.right -= SCALE(6);
    DrawTextW(draw->hDC, text, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE |
              DT_END_ELLIPSIS | DT_NOPREFIX);
}

/* Owner-drawn list box rows. */
static void SkinUi_DrawListItem(const DRAWITEMSTRUCT *draw)
{
    const UiSkin *s = UI_Skin();
    if (draw->itemID == (UINT)-1) {
        Skin_ColorRect(draw->hDC, draw->rcItem, s->card);
        return;
    }
    int selected = (draw->itemState & ODS_SELECTED) != 0;
    Skin_ColorRect(draw->hDC, draw->rcItem, s->card);
    if (selected) {
        RECT row = draw->rcItem;
        InflateRect(&row, -SCALE(2), -1);
        Skin_RoundFill(draw->hDC, &row, SCALE(12), s->accent);
        if (s->pop) Skin_RoundStroke(draw->hDC, &row, SCALE(12), SCALE(2), s->border);
    }
    wchar_t text[256] = L"";
    if (SendMessageW(draw->hwndItem, LB_GETTEXTLEN, draw->itemID, 0) < 256)
        SendMessageW(draw->hwndItem, LB_GETTEXT, draw->itemID, (LPARAM)text);
    SetBkMode(draw->hDC, TRANSPARENT);
    SetTextColor(draw->hDC, selected ? s->onAccent : s->text);
    RECT textRect = draw->rcItem;
    textRect.left += SCALE(10);
    textRect.right -= SCALE(6);
    DrawTextW(draw->hDC, text, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE |
              DT_END_ELLIPSIS | DT_NOPREFIX);
}

/* Colour-picker buttons: a field with a colour chip and its hex value. */
static void SkinUi_DrawSwatch(const DRAWITEMSTRUCT *draw, COLORREF color)
{
    const UiSkin *s = UI_Skin();
    int disabled = (draw->itemState & ODS_DISABLED) != 0;
    int pressed = (draw->itemState & ODS_SELECTED) != 0;
    int focus = (draw->itemState & ODS_FOCUS) && !(draw->itemState & ODS_NOFOCUSRECT);
    RECT rect = draw->rcItem;
    Skin_ColorRect(draw->hDC, rect, SkinUi_SurfaceOf(draw->hwndItem));
    int diameter = SkinUi_FieldDiameter(), shadow = s->pop ? SCALE(2) : 0;
    RECT body = rect;
    if (shadow) {
        body.right -= shadow;
        body.bottom -= shadow;
        if (pressed) OffsetRect(&body, shadow, shadow);
        else if (!disabled) {
            RECT under = body;
            OffsetRect(&under, shadow, shadow);
            Skin_RoundFill(draw->hDC, &under, diameter, s->shadow);
        }
    }
    Skin_RoundFill(draw->hDC, &body, diameter, disabled ? s->buttonDisabled :
                   pressed && !s->pop ? s->buttonPressed : s->buttonFace);
    Skin_RoundStroke(draw->hDC, &body, diameter, s->pop ? SCALE(2) : SCALE(1),
                     disabled ? s->buttonDisabledEdge : s->controlBorder);
    int chip = SCALE(16);
    RECT swatch = {body.left + SCALE(8), (body.top + body.bottom - chip) / 2, 0, 0};
    swatch.right = swatch.left + chip;
    swatch.bottom = swatch.top + chip;
    Skin_RoundFill(draw->hDC, &swatch, SCALE(6), disabled ? s->buttonDisabledEdge : color);
    Skin_RoundStroke(draw->hDC, &swatch, SCALE(6), s->pop ? SCALE(2) : 1,
                     s->pop ? s->border : RGB(196,196,202));
    wchar_t text[16] = L"";
    GetWindowTextW(draw->hwndItem, text, 16);
    SetBkMode(draw->hDC, TRANSPARENT);
    SetTextColor(draw->hDC, disabled ? s->disabled : s->text);
    RECT textRect = {swatch.right + SCALE(8), body.top, body.right - SCALE(6), body.bottom};
    DrawTextW(draw->hDC, text, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (focus) SkinUi_FocusRing(draw->hDC, &body, s->pop ? s->text : s->accent);
}

#endif
