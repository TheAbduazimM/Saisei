#ifndef SAISEI_WIN11_DWM_H
#define SAISEI_WIN11_DWM_H

#include "common.h"
#include "gdiplus_c.h"

typedef enum SaiseiThemeMode {
    THEME_SYSTEM = 0,
    THEME_DARK   = 1,
    THEME_LIGHT  = 2
} SaiseiThemeMode;

typedef enum SaiseiBackdropMode {
    BACKDROP_MICA     = 0,
    BACKDROP_MICA_ALT = 1,
    BACKDROP_ACRYLIC  = 2,
    BACKDROP_SOLID    = 3
} SaiseiBackdropMode;

typedef struct SaiseiPalette {
    bool is_dark;
    bool backdrop_active;

    ARGB window_clear;
    ARGB solid_bg;
    ARGB titlebar_bg;
    ARGB transport_bg;
    ARGB drawer_bg;
    ARGB card_bg;
    ARGB card_hover;
    ARGB btn_hover;
    ARGB btn_pressed;
    ARGB border;
    ARGB border_strong;
    ARGB divider;
    ARGB text_primary;
    ARGB text_secondary;
    ARGB text_tertiary;
    ARGB icon_primary;
    ARGB icon_muted;
    ARGB accent;
    ARGB accent_hover;
    ARGB accent_pressed;
    ARGB accent_subtle;
    ARGB on_accent;
    ARGB danger_hover;
    ARGB danger_pressed;
    ARGB slider_rail;
    ARGB slider_thumb_outer;
    ARGB slider_thumb_border;
} SaiseiPalette;

bool win11_supports_backdrop(void);
bool win11_is_system_dark(void);
COLORREF win11_get_system_accent(void);
void win11_build_palette(SaiseiThemeMode theme, SaiseiBackdropMode backdrop, SaiseiPalette *out);

bool win11_apply_effects(HWND hwnd, bool is_dark, SaiseiBackdropMode backdrop, bool rounded);
void win11_set_corners(HWND hwnd, bool rounded);
void win11_disable_child_hwnds_input(HWND parent_hwnd);

#endif /* SAISEI_WIN11_DWM_H */
