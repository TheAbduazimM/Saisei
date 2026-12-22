#include "win11_dwm.h"
#include <dwmapi.h>
#include <math.h>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

typedef LONG (WINAPI *RtlGetVersionFn)(OSVERSIONINFOW *);

static DWORD get_win_build(void) {
    static DWORD cached = 0;
    if (cached != 0) return cached;
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll) {
        RtlGetVersionFn fn = (RtlGetVersionFn)GetProcAddress(ntdll, "RtlGetVersion");
        if (fn) {
            OSVERSIONINFOW osvi;
            ZeroMemory(&osvi, sizeof(osvi));
            osvi.dwOSVersionInfoSize = sizeof(osvi);
            if (fn(&osvi) == 0) {
                cached = osvi.dwBuildNumber;
                return cached;
            }
        }
    }
    return 0;
}

bool win11_supports_backdrop(void) {
    return get_win_build() >= 22621;
}

bool win11_is_system_dark(void) {
    HKEY key = NULL;
    if (RegOpenKeyExW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            0, KEY_READ, &key) == ERROR_SUCCESS) {
        DWORD val = 0, sz = sizeof(val);
        LSTATUS st = RegQueryValueExW(key, L"AppsUseLightTheme", NULL, NULL, (BYTE *)&val, &sz);
        RegCloseKey(key);
        if (st == ERROR_SUCCESS) return val == 0;
    }
    return true;
}

COLORREF win11_get_system_accent(void) {
    HKEY key = NULL;
    if (RegOpenKeyExW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\DWM",
            0, KEY_READ, &key) == ERROR_SUCCESS) {
        DWORD abgr = 0, sz = sizeof(abgr);
        LSTATUS st = RegQueryValueExW(key, L"AccentColor", NULL, NULL, (BYTE *)&abgr, &sz);
        RegCloseKey(key);
        if (st == ERROR_SUCCESS && (abgr & 0x00FFFFFFu) != 0) {
            return RGB(abgr & 0xFF, (abgr >> 8) & 0xFF, (abgr >> 16) & 0xFF);
        }
    }
    return RGB(0, 120, 212);
}

static uint8_t clamp_u8(double v) {
    if (v < 0.0) return 0;
    if (v > 255.0) return 255;
    return (uint8_t)(v + 0.5);
}

static ARGB blend_rgb(uint8_t r, uint8_t g, uint8_t b, double mix_with_white, double factor) {
    double target = mix_with_white > 0.5 ? 255.0 : 0.0;
    uint8_t nr = clamp_u8(r + (target - r) * factor);
    uint8_t ng = clamp_u8(g + (target - g) * factor);
    uint8_t nb = clamp_u8(b + (target - b) * factor);
    return gdip_argb(255, nr, ng, nb);
}

void win11_build_palette(SaiseiThemeMode theme, SaiseiBackdropMode backdrop, SaiseiPalette *p) {
    ZeroMemory(p, sizeof(*p));
    bool dark = (theme == THEME_DARK) ? true : (theme == THEME_LIGHT ? false : win11_is_system_dark());
    bool bd = win11_supports_backdrop() && (backdrop != BACKDROP_SOLID);

    p->is_dark = dark;
    p->backdrop_active = bd;

    COLORREF raw = win11_get_system_accent();
    uint8_t ar = GetRValue(raw), ag = GetGValue(raw), ab = GetBValue(raw);

    ARGB accent_base;
    if (dark) {
        /* Luminous Win11 dark-mode accent */
        double lum = (0.299 * ar + 0.587 * ag + 0.114 * ab) / 255.0;
        double lift = lum < 0.55 ? 0.36 : 0.14;
        accent_base = blend_rgb(ar, ag, ab, 1.0, lift);
    } else {
        /* Rich Win11 light-mode accent */
        double lum = (0.299 * ar + 0.587 * ag + 0.114 * ab) / 255.0;
        double sink = lum > 0.48 ? 0.22 : 0.05;
        accent_base = blend_rgb(ar, ag, ab, 0.0, sink);
    }

    uint8_t br = (accent_base >> 16) & 0xFF;
    uint8_t bg = (accent_base >> 8) & 0xFF;
    uint8_t bb = accent_base & 0xFF;
    double accent_lum = (0.299 * br + 0.587 * bg + 0.114 * bb) / 255.0;

    p->accent = accent_base;
    p->accent_hover = blend_rgb(br, bg, bb, 1.0, dark ? 0.14 : 0.10);
    p->accent_pressed = blend_rgb(br, bg, bb, 0.0, 0.14);
    p->accent_subtle = gdip_argb(dark ? 48 : 34, br, bg, bb);
    p->on_accent = accent_lum > 0.58 ? gdip_argb(255, 12, 12, 14) : gdip_argb(255, 255, 255, 255);

    p->danger_hover = gdip_argb(255, 196, 43, 28);
    p->danger_pressed = gdip_argb(255, 165, 34, 22);

    if (dark) {
        p->solid_bg            = gdip_argb(255, 27, 27, 30);
        p->window_clear        = bd ? gdip_argb(0, 0, 0, 0) : p->solid_bg;
        p->titlebar_bg         = bd ? gdip_argb(0, 0, 0, 0) : p->solid_bg;
        p->transport_bg        = bd ? gdip_argb(205, 26, 26, 30) : gdip_argb(255, 32, 32, 36);
        p->drawer_bg           = bd ? gdip_argb(190, 24, 24, 28) : gdip_argb(255, 30, 30, 34);
        p->card_bg             = gdip_argb(18, 255, 255, 255);
        p->card_hover          = gdip_argb(30, 255, 255, 255);
        p->btn_hover           = gdip_argb(22, 255, 255, 255);
        p->btn_pressed         = gdip_argb(12, 255, 255, 255);
        p->border              = gdip_argb(24, 255, 255, 255);
        p->border_strong       = gdip_argb(44, 255, 255, 255);
        p->divider             = gdip_argb(22, 255, 255, 255);
        p->text_primary        = gdip_argb(255, 245, 245, 247);
        p->text_secondary      = gdip_argb(188, 255, 255, 255);
        p->text_tertiary       = gdip_argb(125, 255, 255, 255);
        p->icon_primary        = gdip_argb(255, 243, 243, 245);
        p->icon_muted          = gdip_argb(255, 154, 154, 163);
        p->slider_rail         = gdip_argb(56, 255, 255, 255);
        p->slider_thumb_outer  = gdip_argb(255, 50, 50, 56);
        p->slider_thumb_border = gdip_argb(54, 255, 255, 255);
    } else {
        p->solid_bg            = gdip_argb(255, 243, 243, 246);
        p->window_clear        = bd ? gdip_argb(0, 0, 0, 0) : p->solid_bg;
        p->titlebar_bg         = bd ? gdip_argb(0, 0, 0, 0) : p->solid_bg;
        p->transport_bg        = bd ? gdip_argb(215, 248, 249, 252) : gdip_argb(255, 247, 247, 250);
        p->drawer_bg           = bd ? gdip_argb(200, 245, 246, 250) : gdip_argb(255, 239, 239, 243);
        p->card_bg             = gdip_argb(232, 255, 255, 255);
        p->card_hover          = gdip_argb(250, 255, 255, 255);
        p->btn_hover           = gdip_argb(16, 0, 0, 0);
        p->btn_pressed         = gdip_argb(10, 0, 0, 0);
        p->border              = gdip_argb(22, 0, 0, 0);
        p->border_strong       = gdip_argb(38, 0, 0, 0);
        p->divider             = gdip_argb(18, 0, 0, 0);
        p->text_primary        = gdip_argb(255, 26, 26, 29);
        p->text_secondary      = gdip_argb(168, 0, 0, 0);
        p->text_tertiary       = gdip_argb(115, 0, 0, 0);
        p->icon_primary        = gdip_argb(255, 29, 29, 32);
        p->icon_muted          = gdip_argb(255, 107, 107, 115);
        p->slider_rail         = gdip_argb(42, 0, 0, 0);
        p->slider_thumb_outer  = gdip_argb(255, 255, 255, 255);
        p->slider_thumb_border = gdip_argb(44, 0, 0, 0);
    }
}

bool win11_apply_effects(HWND hwnd, bool is_dark, SaiseiBackdropMode backdrop, bool rounded) {
    if (!hwnd) return false;
    BOOL dark_val = is_dark ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark_val, sizeof(dark_val)))) {
        DwmSetWindowAttribute(hwnd, 19, &dark_val, sizeof(dark_val));
    }

    int corner = rounded ? 2 /* DWMWCP_ROUND */ : 1 /* DWMWCP_DONOTROUND */;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));

    if (win11_supports_backdrop()) {
        int sb_type = 1; /* DWMSBT_NONE */
        switch (backdrop) {
            case BACKDROP_MICA:     sb_type = 2; break;
            case BACKDROP_ACRYLIC:  sb_type = 3; break;
            case BACKDROP_MICA_ALT: sb_type = 4; break;
            default:                sb_type = 1; break;
        }
        MARGINS m = (sb_type != 1) ? (MARGINS){-1, -1, -1, -1} : (MARGINS){0, 0, 0, 1};
        DwmExtendFrameIntoClientArea(hwnd, &m);
        return SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &sb_type, sizeof(sb_type)));
    }
    return false;
}

void win11_set_corners(HWND hwnd, bool rounded) {
    if (!hwnd) return;
    int corner = rounded ? 2 : 1;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
}

static BOOL CALLBACK disable_child_proc(HWND child, LPARAM lparam) {
    (void)lparam;
    if (IsWindowEnabled(child)) {
        EnableWindow(child, FALSE);
    }
    return TRUE;
}

void win11_disable_child_hwnds_input(HWND parent_hwnd) {
    if (parent_hwnd && IsWindow(parent_hwnd)) {
        EnumChildWindows(parent_hwnd, disable_child_proc, 0);
    }
}
