/* Gesture trail repainting: drawing only the segments that touch a repaint area
   must produce the same pixels as drawing the whole trail. Off-screen bitmaps
   only; no hooks, windows or input. */
#include "../src/main.h"
#include <stdlib.h>

AppConfig g_cfg;
int g_enabled = 1, g_dpiScale = 96;
HINSTANCE g_hInst; HWND g_hWnd; HMENU g_hTrayMenu;
wchar_t g_exeDir[SC_PATH_CAP];
void Action_ExecuteCustom(const GestureDef *gesture) { (void)gesture; }
void Action_NoteUserInput(void) {}
int Dashboard_HandleOutsideClick(POINT point) { (void)point; return 0; }
void SC_ReportError(const wchar_t *operation, DWORD error) { (void)operation; (void)error; }
#include "../src/gesture.c"

enum { WIDTH = 640, HEIGHT = 480, OFFSET_X = -300, OFFSET_Y = 120 };

static HBITMAP Surface(HDC dc, DWORD **pixels)
{
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = WIDTH;
    info.bmiHeader.biHeight = -HEIGHT;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void**)pixels, NULL, 0);
    SelectObject(dc, bitmap);
    return bitmap;
}

/* Mirrors the trail window's paint: clip to the repaint area, map screen
   coordinates, then glow and core pens. */
static void Paint(HDC dc, const RECT *client, int partial)
{
    RECT all = {0, 0, WIDTH, HEIGHT};
    FillRect(dc, &all, GetStockObject(BLACK_BRUSH));
    SaveDC(dc);
    IntersectClipRect(dc, client->left, client->top, client->right, client->bottom);
    RECT area = *client;
    OffsetRect(&area, OFFSET_X, OFFSET_Y);
    int pad = Trail_Padding();
    SetViewportOrgEx(dc, -OFFSET_X, -OFFSET_Y, NULL);
    COLORREF colors[] = {RGB(0, 120, 220), RGB(180, 220, 255)};
    int widths[] = {g_cfg.trailInnerWidth + g_cfg.trailGlowWidth, g_cfg.trailInnerWidth};
    for (int pass = 0; pass < 2; pass++) {
        HPEN pen = CreatePen(PS_SOLID, widths[pass], colors[pass]), old = SelectObject(dc, pen);
        if (partial) Trail_DrawVisible(dc, &area, pad);
        else Polyline(dc, g_trailPts, g_trailCount);
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    RestoreDC(dc, -1);
}

int main(void)
{
    g_cfg.trailInnerWidth = 3;
    g_cfg.trailGlowWidth = 5;
    srand(7);
    /* A wandering, self-crossing trail like a real gesture. */
    g_trailCount = 1;
    g_trailPts[0] = (POINT){OFFSET_X + WIDTH / 2, OFFSET_Y + HEIGHT / 2};
    for (int i = 1; i < 900; i++) {
        POINT p = g_trailPts[i - 1];
        p.x += rand() % 41 - 20;
        p.y += rand() % 41 - 20;
        if (p.x < OFFSET_X + 10) p.x = OFFSET_X + 10;
        if (p.y < OFFSET_Y + 10) p.y = OFFSET_Y + 10;
        if (p.x > OFFSET_X + WIDTH - 10) p.x = OFFSET_X + WIDTH - 10;
        if (p.y > OFFSET_Y + HEIGHT - 10) p.y = OFFSET_Y + HEIGHT - 10;
        g_trailPts[g_trailCount++] = p;
    }
    HDC full = CreateCompatibleDC(NULL), partial = CreateCompatibleDC(NULL);
    DWORD *a = NULL, *b = NULL;
    HBITMAP bitmapA = Surface(full, &a), bitmapB = Surface(partial, &b);
    int mismatchedAreas = 0, cases = 0;
    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    double wholeTime = 0, partialTime = 0;
    for (int n = 0; n < 400; n++) {
        RECT area;
        if (n < 300) {
            /* Like Trail_Update: the padded box of one segment. */
            int i = 1 + rand() % (g_trailCount - 1), pad = Trail_Padding();
            POINT p = g_trailPts[i - 1], q = g_trailPts[i];
            SetRect(&area, (p.x < q.x ? p.x : q.x) - pad, (p.y < q.y ? p.y : q.y) - pad,
                    (p.x > q.x ? p.x : q.x) + pad + 1, (p.y > q.y ? p.y : q.y) + pad + 1);
            OffsetRect(&area, -OFFSET_X, -OFFSET_Y);
        } else {
            int x = rand() % WIDTH, y = rand() % HEIGHT;
            SetRect(&area, x, y, x + 1 + rand() % 200, y + 1 + rand() % 160);
        }
        QueryPerformanceCounter(&start); Paint(full, &area, 0); GdiFlush(); QueryPerformanceCounter(&end);
        wholeTime += (double)(end.QuadPart - start.QuadPart);
        QueryPerformanceCounter(&start); Paint(partial, &area, 1); GdiFlush(); QueryPerformanceCounter(&end);
        partialTime += (double)(end.QuadPart - start.QuadPart);
        cases++;
        if (memcmp(a, b, (size_t)WIDTH * HEIGHT * 4)) mismatchedAreas++;
    }
    RECT everything = {0, 0, WIDTH, HEIGHT};
    Paint(full, &everything, 0); Paint(partial, &everything, 1); GdiFlush();
    int fullMatch = !memcmp(a, b, (size_t)WIDTH * HEIGHT * 4);
    printf("%s: %d repaint areas, %d differ from drawing the whole trail\n", mismatchedAreas ? "FAIL" : "PASS", cases, mismatchedAreas);
    printf("%s: a full-window repaint draws the same trail\n", fullMatch ? "PASS" : "FAIL");
    printf("Time per repaint: whole trail %.3f ms, visible segments %.3f ms\n",
        wholeTime * 1000.0 / frequency.QuadPart / cases, partialTime * 1000.0 / frequency.QuadPart / cases);
    DeleteDC(full); DeleteDC(partial); DeleteObject(bitmapA); DeleteObject(bitmapB);
    return mismatchedAreas || !fullMatch ? 1 : 0;
}
