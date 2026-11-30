/* Antialiased rounded rectangles and lines for GDI surfaces, shared by the
   Dashboard and Settings. UI-thread only; text and icons stay native.
   Corners are composited with GDI's own GdiAlphaBlend; no bundled runtime. */
#ifndef SC_SKIN_DRAW_H
#define SC_SKIN_DRAW_H

static HDC g_skinShapeDC;
static HBITMAP g_skinShapeBitmap, g_skinShapeOldBitmap;
static DWORD *g_skinShapePixels;
static int g_skinShapeSize;

static inline int Skin_ShapeSurface(int size)
{
    if (size <= g_skinShapeSize) return 1;
    if (!g_skinShapeDC) g_skinShapeDC = CreateCompatibleDC(NULL);
    if (!g_skinShapeDC) return 0;
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    DWORD *pixels = NULL;
    HBITMAP bitmap = CreateDIBSection(g_skinShapeDC, &info, DIB_RGB_COLORS, (void**)&pixels, NULL, 0);
    if (!bitmap) return 0;
    HBITMAP previous = SelectObject(g_skinShapeDC, bitmap);
    if (g_skinShapeBitmap) DeleteObject(previous);
    else g_skinShapeOldBitmap = previous;
    g_skinShapeBitmap = bitmap;
    g_skinShapePixels = pixels;
    g_skinShapeSize = size;
    return 1;
}

static inline DWORD Skin_Premultiplied(COLORREF color, int alpha)
{
    return ((DWORD)alpha << 24) | ((GetRValue(color) * alpha / 255) << 16) |
           ((GetGValue(color) * alpha / 255) << 8) | (GetBValue(color) * alpha / 255);
}

static inline BYTE Skin_CornerAlpha(int x, int y, int radius, int stroke)
{
    int covered = 0;
    float outer = (float)radius * radius;
    float inner = (float)(radius - stroke) * (radius - stroke);
    for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
        float dx = radius - (x + (sx + .5f) / 4);
        float dy = radius - (y + (sy + .5f) / 4);
        float distance = dx * dx + dy * dy;
        if (distance <= outer && (!stroke || distance >= inner)) covered++;
    }
    return (BYTE)((covered * 255 + 8) / 16);
}

static inline void Skin_ColorRect(HDC hdc, RECT rect, COLORREF color)
{
    SetDCBrushColor(hdc, color);
    FillRect(hdc, &rect, GetStockObject(DC_BRUSH));
}

static inline int Skin_RoundAA(HDC hdc, const RECT *rc, int diameter, int stroke, COLORREF color)
{
    int width = rc->right - rc->left, height = rc->bottom - rc->top;
    int radius = diameter / 2;
    if (radius > width / 2) radius = width / 2;
    if (radius > height / 2) radius = height / 2;
    if (radius < 1 || !Skin_ShapeSurface(radius * 2)) return 0;
    if (stroke > radius) stroke = radius;
    if (!stroke) {
        Skin_ColorRect(hdc, (RECT){rc->left + radius, rc->top, rc->right - radius, rc->bottom}, color);
        Skin_ColorRect(hdc, (RECT){rc->left, rc->top + radius, rc->right, rc->bottom - radius}, color);
    } else {
        Skin_ColorRect(hdc, (RECT){rc->left + radius, rc->top, rc->right - radius, rc->top + stroke}, color);
        Skin_ColorRect(hdc, (RECT){rc->left + radius, rc->bottom - stroke, rc->right - radius, rc->bottom}, color);
        Skin_ColorRect(hdc, (RECT){rc->left, rc->top + radius, rc->left + stroke, rc->bottom - radius}, color);
        Skin_ColorRect(hdc, (RECT){rc->right - stroke, rc->top + radius, rc->right, rc->bottom - radius}, color);
    }
    GdiFlush();
    for (int y = 0; y < radius; y++) for (int x = 0; x < radius; x++) {
        DWORD pixel = Skin_Premultiplied(color, Skin_CornerAlpha(x, y, radius, stroke));
        g_skinShapePixels[y * g_skinShapeSize + x] = pixel;
        g_skinShapePixels[y * g_skinShapeSize + radius * 2 - 1 - x] = pixel;
        g_skinShapePixels[(radius * 2 - 1 - y) * g_skinShapeSize + x] = pixel;
        g_skinShapePixels[(radius * 2 - 1 - y) * g_skinShapeSize + radius * 2 - 1 - x] = pixel;
    }
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    for (int n = 0; n < 4; n++) {
        int right = n & 1, bottom = n >> 1;
        GdiAlphaBlend(hdc, right ? rc->right - radius : rc->left,
            bottom ? rc->bottom - radius : rc->top, radius, radius,
            g_skinShapeDC, right * radius, bottom * radius, radius, radius, blend);
    }
    return 1;
}

static inline void Skin_LineAA(HDC hdc, int x1, int y1, int x2, int y2, int width, COLORREF color)
{
    int pad = width / 2 + 1;
    int left = (x1 < x2 ? x1 : x2) - pad, top = (y1 < y2 ? y1 : y2) - pad;
    int w = abs(x2 - x1) + pad * 2 + 1, h = abs(y2 - y1) + pad * 2 + 1;
    if (!Skin_ShapeSurface(w > h ? w : h)) {
        HPEN pen = CreatePen(PS_SOLID, width, color), old = SelectObject(hdc, pen);
        MoveToEx(hdc, x1, y1, NULL); LineTo(hdc, x2, y2);
        SelectObject(hdc, old); DeleteObject(pen); return;
    }
    float dx = (float)x2 - x1, dy = (float)y2 - y1, length = dx * dx + dy * dy;
    float half = width / 2.0f;
    GdiFlush();
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int covered = 0;
        for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
            float px = left + x + (sx + .5f) / 4 - x1;
            float py = top + y + (sy + .5f) / 4 - y1;
            float t = length ? (px * dx + py * dy) / length : 0;
            if (t < 0) t = 0;
            if (t > 1) t = 1;
            float ex = px - t * dx, ey = py - t * dy;
            if (ex * ex + ey * ey <= half * half) covered++;
        }
        g_skinShapePixels[y * g_skinShapeSize + x] = Skin_Premultiplied(color, (covered * 255 + 8) / 16);
    }
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    GdiAlphaBlend(hdc, left, top, w, h, g_skinShapeDC, 0, 0, w, h, blend);
}

static inline void Skin_DeleteShapeSurface(void)
{
    if (g_skinShapeDC) {
        SelectObject(g_skinShapeDC, g_skinShapeOldBitmap);
        DeleteObject(g_skinShapeBitmap); DeleteDC(g_skinShapeDC);
    }
    g_skinShapeDC = NULL; g_skinShapeBitmap = NULL; g_skinShapePixels = NULL;
    g_skinShapeOldBitmap = NULL; g_skinShapeSize = 0;
}

/* Filled and outlined rounded rectangles with a plain GDI fallback. The size
   argument is the corner diameter. */
static inline void Skin_RoundFill(HDC hdc, const RECT *rc, int diameter, COLORREF color)
{
    if (Skin_RoundAA(hdc, rc, diameter, 0, color)) return;
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HBRUSH oldBrush = SelectObject(hdc, brush);
    HPEN oldPen = SelectObject(hdc, pen);
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, diameter, diameter);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);
}

static inline void Skin_RoundStroke(HDC hdc, const RECT *rc, int diameter, int width, COLORREF color)
{
    if (width <= 0) return;
    if (Skin_RoundAA(hdc, rc, diameter, width, color)) return;
    HPEN pen = CreatePen(PS_INSIDEFRAME, width, color);
    HPEN oldPen = SelectObject(hdc, pen);
    HBRUSH oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, diameter, diameter);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

#endif
