/* The Dashboard draws with the shared antialiasing helpers. */
#include "skin_draw.h"

/* A window region has binary coverage. Leave four small squares out of the
   host region and composite its actual painted corner pixels with coverage
   alpha. These owned, input-transparent surfaces never activate or take focus. */
typedef struct {
    HWND corner[4];
    HDC dc;
    HBITMAP bitmap, oldBitmap;
    DWORD *pixels;
    BYTE *coverage;
    int radius, ready;
} DashSmoothFrame;

static void Dash_DestroySmoothFrame(HWND window)
{
    DashSmoothFrame *frame = (DashSmoothFrame*)RemovePropW(window, L"SC_SmoothFrame");
    if (!frame) return;
    for (int n = 0; n < 4; n++) if (frame->corner[n]) DestroyWindow(frame->corner[n]);
    if (frame->dc) {
        SelectObject(frame->dc, frame->oldBitmap);
        DeleteDC(frame->dc);
    }
    if (frame->bitmap) DeleteObject(frame->bitmap);
    free(frame->coverage); free(frame);
}

static void Dash_SyncSmoothFrame(HWND window, int visible)
{
    DashSmoothFrame *frame = (DashSmoothFrame*)GetPropW(window, L"SC_SmoothFrame");
    if (!frame) return;
    RECT rect; GetWindowRect(window, &rect);
    for (int n = 0; n < 4; n++) {
        SetWindowPos(frame->corner[n], HWND_TOPMOST,
            (n & 1) ? rect.right - frame->radius : rect.left,
            (n & 2) ? rect.bottom - frame->radius : rect.top,
            frame->radius, frame->radius, SWP_NOACTIVATE |
            (visible && frame->ready ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    }
}

static int Dash_SetSmoothFrame(HWND window, int width, int height, int radius)
{
    DashSmoothFrame *frame = (DashSmoothFrame*)GetPropW(window, L"SC_SmoothFrame");
    if (frame && frame->radius != radius) { Dash_DestroySmoothFrame(window); frame = NULL; }
    if (!frame) {
        frame = calloc(1, sizeof(*frame));
        if (!frame || !SetPropW(window, L"SC_SmoothFrame", frame)) { free(frame); return 0; }
        frame->radius = radius;
        frame->coverage = malloc(radius * radius);
        frame->dc = CreateCompatibleDC(NULL);
        BITMAPINFO info = {0};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = radius; info.bmiHeader.biHeight = -radius;
        info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32;
        frame->bitmap = CreateDIBSection(frame->dc, &info, DIB_RGB_COLORS, (void**)&frame->pixels, NULL, 0);
        if (!frame->coverage || !frame->dc || !frame->bitmap) { Dash_DestroySmoothFrame(window); return 0; }
        frame->oldBitmap = SelectObject(frame->dc, frame->bitmap);
        for (int y = 0; y < radius; y++) for (int x = 0; x < radius; x++)
            frame->coverage[y * radius + x] = Skin_CornerAlpha(x, y, radius, 0);
        for (int n = 0; n < 4; n++) {
            frame->corner[n] = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT |
                WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP | WS_DISABLED,
                0, 0, radius, radius, window, NULL, g_hInst, NULL);
            if (!frame->corner[n]) { Dash_DestroySmoothFrame(window); return 0; }
        }
    }
    HRGN body = CreateRectRgn(radius, 0, width - radius, height);
    HRGN middle = CreateRectRgn(0, radius, width, height - radius);
    int result = body && middle && CombineRgn(body, body, middle, RGN_OR) != ERROR &&
                 SetWindowRgn(window, body, TRUE);
    if (!result && body) DeleteObject(body);
    if (middle) DeleteObject(middle);
    if (!result) { Dash_DestroySmoothFrame(window); return 0; }
    Dash_SyncSmoothFrame(window, IsWindowVisible(window));
    return 1;
}

static void Dash_PaintSmoothFrame(HWND window, HDC painted, BYTE opacity)
{
    DashSmoothFrame *frame = (DashSmoothFrame*)GetPropW(window, L"SC_SmoothFrame");
    if (!frame) return;
    RECT rect; GetWindowRect(window, &rect);
    int r = frame->radius;
    SIZE size = {r, r}; POINT source = {0, 0};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, opacity, AC_SRC_ALPHA};
    for (int n = 0; n < 4; n++) {
        int x = (n & 1) ? rect.right - rect.left - r : 0;
        int y = (n & 2) ? rect.bottom - rect.top - r : 0;
        BitBlt(frame->dc, 0, 0, r, r, painted, x, y, SRCCOPY);
        GdiFlush();
        for (int py = 0; py < r; py++) for (int px = 0; px < r; px++) {
            int cx = (n & 1) ? r - 1 - px : px, cy = (n & 2) ? r - 1 - py : py;
            int alpha = frame->coverage[cy * r + cx];
            DWORD rgb = frame->pixels[py * r + px];
            frame->pixels[py * r + px] = ((DWORD)alpha << 24) |
                ((((rgb >> 16) & 255) * alpha / 255) << 16) |
                ((((rgb >> 8) & 255) * alpha / 255) << 8) | ((rgb & 255) * alpha / 255);
        }
        POINT position = {rect.left + x, rect.top + y};
        UpdateLayeredWindow(frame->corner[n], NULL, &position, &size,
                            frame->dc, &source, 0, &blend, ULW_ALPHA);
    }
    frame->ready = 1;
    Dash_SyncSmoothFrame(window, IsWindowVisible(window));
}
