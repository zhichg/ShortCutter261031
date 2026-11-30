/* Both interface styles keep text readable (WCAG AA, 4.5:1) on every surface
   it is drawn on, and the Pop icon plates fit their shortcut rows. */
#include "../src/main.h"
#include "../src/skin.h"
#include <math.h>
#include <stdio.h>

static int failures;

static double Channel(int value)
{
    double c = value / 255.0;
    return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double Luminance(COLORREF color)
{
    return 0.2126 * Channel(GetRValue(color)) + 0.7152 * Channel(GetGValue(color)) +
           0.0722 * Channel(GetBValue(color));
}

static double Contrast(COLORREF a, COLORREF b)
{
    double x = Luminance(a), y = Luminance(b);
    if (x < y) { double t = x; x = y; y = t; }
    return (x + 0.05) / (y + 0.05);
}

static void Readable(const char *style, const char *pair, COLORREF text, COLORREF surface)
{
    double ratio = Contrast(text, surface);
    if (ratio < 4.5) {
        printf("FAIL: %s %s contrast %.2f:1 is below 4.5:1\n", style, pair, ratio);
        failures++;
    }
}

static void Check(int condition, const char *message)
{
    if (!condition) {
        printf("FAIL: %s\n", message);
        failures++;
    }
}

int main(void)
{
    const char *names[UI_STYLE_COUNT] = {"Sky", "Pop"};
    for (int i = 0; i < UI_STYLE_COUNT; i++) {
        const UiSkin *s = Skin_Get(i);
        const char *n = names[i];
        Readable(n, "text on card", s->text, s->card);
        Readable(n, "text on window", s->text, s->window);
        Readable(n, "text on hover", s->text, s->hover);
        Readable(n, "text on field", s->text, s->field);
        Readable(n, "text on focused field", s->text, s->fieldFocus);
        Readable(n, "text on tint", s->text, s->tint);
        Readable(n, "selected search text", s->text, s->textSelection);
        Readable(n, "secondary on card", s->secondary, s->card);
        Readable(n, "secondary on window", s->secondary, s->window);
        Readable(n, "secondary on field", s->secondary, s->field);
        Readable(n, "on-accent on accent", s->onAccent, s->accent);
        Readable(n, "on-accent on hot accent", s->onAccent, s->accentHot);
        Readable(n, "on-accent on pressed accent", s->onAccent, s->accentPressed);
        Readable(n, "button text", s->text, s->buttonFace);
        Readable(n, "button text when hot", s->text, s->buttonHot);
        Readable(n, "button text when pressed", s->text, s->buttonPressed);
        Readable(n, "notice text", s->onNotice, s->notice);
        Readable(n, "error on card", s->error, s->card);
        if (s->pop) {
            Readable(n, "title on Most Used strip", s->text, s->stripMost);
            Readable(n, "title on shortcut strip", s->text, s->stripDock);
            Readable(n, "page number on accent", s->text, s->accent);
            for (int p = 0; p < 6; p++) Readable(n, "text on plate", s->text, s->plates[p]);
        } else {
            Readable(n, "page number on tint", s->accent, s->tint);
        }
        /* Rows are tileStep tall less 6 px of spacing; label text is 18 px. */
        int figure = s->plate ? s->plate + s->plateShadow : s->icon;
        int gap = s->plate ? 4 : 5;
        Check(figure + gap + 18 <= s->tileStep - 6, "icon, plate and label fit one shortcut row");
        if (s->plate) Check(s->plate - s->icon >= 2 * (s->controlLine + 4), "icons keep clear of the plate outline");
    }
    Check(!Skin_Get(UI_STYLE_SKY)->pop && Skin_Get(UI_STYLE_POP)->pop, "Sky and Pop map to their own skins");
    Check(Skin_Get(-1) == Skin_Get(UI_STYLE_SKY) && Skin_Get(99) == Skin_Get(UI_STYLE_SKY),
          "unknown style values fall back to Sky");
    printf(failures ? "%d skin checks failed\n" : "All skin checks passed\n", failures);
    return failures ? 1 : 0;
}
