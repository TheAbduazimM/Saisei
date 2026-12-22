#ifndef SAISEI_UI_OVERLAYS_H
#define SAISEI_UI_OVERLAYS_H

#include "common.h"
#include "win11_dwm.h"

/* Floating translucent OSD toast pill (floats cleanly over Direct3D11 video) */
typedef struct SaiseiOSD {
    HWND hwnd;
    HWND owner;
    wchar_t text[256];
    BYTE alpha;
    bool fading;
    UINT_PTR hold_timer;
    UINT_PTR fade_timer;
} SaiseiOSD;

/* Floating rounded timestamp preview pill above seek bar */
typedef struct SaiseiTimeTip {
    HWND hwnd;
    wchar_t text[32];
    bool visible;
} SaiseiTimeTip;

/* Floating Fullscreen Auto-Hiding Glass HUD */
typedef enum HudAction {
    HUD_NONE = 0,
    HUD_PLAY_PAUSE,
    HUD_PREV,
    HUD_NEXT,
    HUD_SKIP_BACK,
    HUD_SKIP_FWD,
    HUD_MUTE,
    HUD_EXIT_FS,
    HUD_SEEK,
    HUD_VOLUME
} HudAction;

typedef void (*HudCallback)(HudAction action, float ratio, void *ctx);

typedef struct SaiseiFsHud {
    HWND hwnd;
    HWND owner;
    HudCallback cb;
    void *cb_ctx;

    ARGB accent;
    ARGB on_accent;
    wchar_t title[128];
    int64_t pos_ms;
    int64_t dur_ms;
    int volume;
    bool muted;
    bool playing;

    int hover_btn;
    bool dragging_seek;
    bool dragging_vol;
    bool pointer_inside;
    bool visible;
} SaiseiFsHud;

bool osd_create(SaiseiOSD *osd, HINSTANCE hinst, HWND owner);
void osd_destroy(SaiseiOSD *osd);
void osd_show(SaiseiOSD *osd, const wchar_t *text, UINT hold_ms);
void osd_reposition(SaiseiOSD *osd);

bool timetip_create(SaiseiTimeTip *tip, HINSTANCE hinst, HWND owner);
void timetip_destroy(SaiseiTimeTip *tip);
void timetip_show(SaiseiTimeTip *tip, int screen_x, int screen_y, const wchar_t *text);
void timetip_hide(SaiseiTimeTip *tip);

bool fshud_create(SaiseiFsHud *hud, HINSTANCE hinst, HWND owner, HudCallback cb, void *ctx);
void fshud_destroy(SaiseiFsHud *hud);
void fshud_set_palette(SaiseiFsHud *hud, const SaiseiPalette *pal);
void fshud_update_state(SaiseiFsHud *hud, const wchar_t *title, bool playing, int64_t pos_ms, int64_t dur_ms, int volume, bool muted);
void fshud_show(SaiseiFsHud *hud);
void fshud_hide(SaiseiFsHud *hud);
void fshud_reposition(SaiseiFsHud *hud);

#endif /* SAISEI_UI_OVERLAYS_H */
