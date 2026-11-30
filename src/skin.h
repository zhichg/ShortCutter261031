/* Interface styles. One layout, two skins:
   Sky (晴空) is light and quiet; Pop (波普) uses cream surfaces, ink outlines,
   hard shadows and bright fills. Sizes are 96-DPI pixels.
   Header-only so every source file and test fixture can include it without
   another link input. Include after main.h. */
#ifndef SC_SKIN_H
#define SC_SKIN_H

typedef struct {
    int pop;                           /* ink outlines, hard shadows, plates */
    COLORREF window, windowEdge;       /* window background and outline */
    COLORREF card;                     /* raised surfaces */
    COLORREF field, fieldFocus;        /* text field fill: idle, focused */
    COLORREF text, secondary, disabled;
    COLORREF border, controlBorder, separator;
    COLORREF accent, onAccent, accentHot, accentPressed;
    COLORREF tint;                     /* accent-tinted surface */
    COLORREF hover;                    /* row and tile hover */
    COLORREF textSelection;            /* behind selected search text */
    COLORREF shadow;
    COLORREF buttonFace, buttonHot, buttonPressed, buttonDisabled, buttonDisabledEdge;
    COLORREF error;
    COLORREF notice, onNotice;         /* "command not found" banner */
    COLORREF stripMost, stripDock;     /* card header strips (Pop) */
    COLORREF plates[6];                /* icon plates (Pop) */
    int windowRadius, windowBorder;
    int cardRadius, cardBorder, cardShadow;
    int controlRadius, controlLine, controlShadow;
    int rowRadius, tileRadius, plateRadius;
    int titleWeight, bodyWeight, searchWeight, smallWeight;
    int tileStep;                      /* shortcut grid row pitch */
    int plate, plateShadow;            /* 0 = icons without plates */
    int icon;
} UiSkin;

static const UiSkin g_uiSkins[UI_STYLE_COUNT] = {
    /* Sky: white cards on a soft gray window, one blue accent. */
    {0,
     RGB(245,245,247), RGB(220,220,225),
     RGB(255,255,255),
     RGB(242,242,247), RGB(255,255,255),
     RGB(29,29,31), RGB(110,110,115), RGB(161,161,166),
     RGB(230,230,235), RGB(220,220,225), RGB(240,240,243),
     RGB(0,102,214), RGB(255,255,255), RGB(20,115,226), RGB(0,86,180),
     RGB(232,240,252),
     RGB(242,242,247),
     RGB(204,224,250),
     RGB(226,226,231),
     RGB(255,255,255), RGB(242,242,247), RGB(229,229,234), RGB(245,245,247), RGB(230,230,235),
     RGB(196,0,26),
     RGB(242,242,247), RGB(110,110,115),
     RGB(255,255,255), RGB(255,255,255),
     {RGB(255,255,255), RGB(255,255,255), RGB(255,255,255),
      RGB(255,255,255), RGB(255,255,255), RGB(255,255,255)},
     14, 1,
     12, 1, 0,
     14, 1, 0,
     10, 12, 0,
     FW_SEMIBOLD, FW_NORMAL, FW_NORMAL, FW_NORMAL,
     76,
     0, 0,
     42},
    /* Pop: cream window, ink outlines, hard shadows, yellow accent. */
    {1,
     RGB(255,251,240), RGB(20,20,20),
     RGB(255,255,255),
     RGB(255,248,231), RGB(255,255,255),
     RGB(20,20,20), RGB(90,84,70), RGB(107,100,85),
     RGB(20,20,20), RGB(20,20,20), RGB(233,223,196),
     RGB(255,212,59), RGB(20,20,20), RGB(255,221,102), RGB(245,197,24),
     RGB(255,234,160),
     RGB(255,241,208),
     RGB(255,212,59),
     RGB(20,20,20),
     RGB(255,255,255), RGB(255,241,208), RGB(255,212,59), RGB(239,230,207), RGB(156,148,128),
     RGB(179,38,30),
     RGB(255,143,184), RGB(20,20,20),
     RGB(142,197,255), RGB(110,231,183),
     {RGB(142,197,255), RGB(201,182,255), RGB(110,231,183),
      RGB(255,169,77), RGB(255,255,255), RGB(255,143,184)},
     18, 3,
     14, 2, 4,
     10, 2, 2,
     10, 14, 12,
     FW_BOLD, FW_SEMIBOLD, FW_SEMIBOLD, FW_SEMIBOLD,
     88,
     52, 3,
     36}
};

static inline const UiSkin *Skin_Get(int style)
{
    return &g_uiSkins[style == UI_STYLE_POP ? UI_STYLE_POP : UI_STYLE_SKY];
}

#endif
