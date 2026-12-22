/* Saisei — Native C11 Windows 11 Fluent Design Media Player (libVLC)
 *
 * Pure Win32 + GDI+ Flat API + DWM Mica/Acrylic + dynamic libVLC C API.
 * Zero Python/Qt runtime overhead: sub-100ms startup, ~180 KB executable.
 */

#include "common.h"
#include "gdiplus_c.h"
#include "win11_dwm.h"
#include "vlc_loader.h"
#include "playlist.h"
#include "settings.h"
#include "file_assoc.h"
#include "ui_icons.h"
#include "ui_overlays.h"
#include "ui_dialogs.h"

#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define WM_SAISEI_MEDIA_ENDED (WM_APP + 1)
#define WM_SAISEI_MEDIA_ERROR (WM_APP + 2)

#define TIMER_POLL_VLC    101
#define TIMER_FS_IDLE     102
#define TIMER_SINGLECLICK 103
#define TIMER_HWND_GUARD  104

/* Interactive hit-target IDs */
typedef enum HitId {
    HIT_NONE = 0,
    HIT_TB_LOGO,
    HIT_TB_OPEN,
    HIT_TB_STREAM,
    HIT_TB_PIN,
    HIT_TB_THEME,
    HIT_TB_MIN,
    HIT_TB_MAX,
    HIT_TB_CLOSE,
    HIT_CARD_FILE,
    HIT_CARD_FOLDER,
    HIT_CARD_STREAM,
    HIT_SEEK,
    HIT_DURATION_BTN,
    HIT_MUTE,
    HIT_VOLUME,
    HIT_SHUFFLE,
    HIT_PREV,
    HIT_SKIP_BACK,
    HIT_PLAY_PAUSE,
    HIT_SKIP_FWD,
    HIT_NEXT,
    HIT_REPEAT,
    HIT_SPEED,
    HIT_SUBTITLES,
    HIT_AUDIO,
    HIT_PLAYLIST,
    HIT_MINI,
    HIT_MORE,
    HIT_FULLSCREEN,
    HIT_DRW_ADD,
    HIT_DRW_FOLDER,
    HIT_DRW_STREAM,
    HIT_DRW_CLEAR,
    HIT_VIDEO_STAGE,
    HIT_DRAWER_ITEM_BASE = 1000
} HitId;

/* Dynamic popup menu command ranges */
enum {
    CMD_PLAY_PAUSE = 2001,
    CMD_FULLSCREEN,
    CMD_OPEN_FILE,
    CMD_OPEN_FOLDER,
    CMD_OPEN_STREAM,
    CMD_LOAD_SUBTITLE,
    CMD_SNAPSHOT,
    CMD_MEDIA_INFO,
    CMD_SET_DEFAULT,
    CMD_SHORTCUTS,
    CMD_BD_MICA,
    CMD_BD_MICA_ALT,
    CMD_BD_ACRYLIC,
    CMD_BD_SOLID,
    CMD_TH_SYSTEM,
    CMD_TH_DARK,
    CMD_TH_LIGHT,
    CMD_SPEED_BASE  = 2100,
    CMD_ASPECT_BASE = 2200,
    CMD_EQ_OFF      = 2299,
    CMD_EQ_BASE     = 2300,
    CMD_AUDIO_BASE  = 2400,
    CMD_SUB_BASE    = 2500
};

typedef struct MainLayout {
    RECT title_bar;
    RECT stage_rc;
    RECT video_rc;
    RECT drawer_rc;
    RECT drawer_list_rc;
    RECT transport_rc;

    RECT tb_logo, tb_open, tb_stream, tb_pin, tb_theme, tb_min, tb_max, tb_close;
    RECT card_file, card_folder, card_stream;

    RECT seek_rc, dur_btn_rc;
    RECT mute_rc, vol_rc;
    RECT shuffle_rc, prev_rc, back_rc, play_rc, fwd_rc, next_rc, repeat_rc;
    RECT speed_rc, sub_rc, audio_rc, playlist_rc, mini_rc, more_rc, fs_rc;

    RECT drw_add, drw_folder, drw_stream, drw_clear;
} MainLayout;

typedef struct SaiseiApp {
    HINSTANCE hinst;
    HWND hwnd;
    HWND video_hwnd;

    SaiseiSettings cfg;
    SaiseiPalette pal;
    SaiseiVlc vlc;
    SaiseiPlaylist pl;
    SaiseiOSD osd;
    SaiseiTimeTip tip;
    SaiseiFsHud fshud;

    MainLayout L;
    int width;
    int height;

    /* Reusable 32-bit ARGB backbuffer DIB */
    HDC mem_dc;
    HBITMAP mem_bmp;
    void *mem_bits;
    int buf_w;
    int buf_h;

    /* Cached GDI+ fonts */
    GpFontFamily *font_fam;
    GpFont *f_title;
    GpFont *f_sub;
    GpFont *f_hero;
    GpFont *f_card_title;
    GpFont *f_small;
    GpFont *f_pill;

    /* State */
    bool is_playing;
    int64_t pos_ms;
    int64_t dur_ms;
    bool is_fullscreen;
    bool is_mini;
    bool always_on_top;
    bool pre_fs_maximized;
    bool pre_fs_drawer;
    RECT pre_fs_rect;
    RECT pre_mini_rect;

    /* Interaction */
    int hover_id;
    int pressed_id;
    bool tracking_mouse;
    bool dragging_seek;
    bool dragging_vol;
    float seek_hover_ratio;
    bool seek_hovered;
    float scrub_ratio;
    int drawer_scroll;
    bool cursor_hidden;

    /* Cached tracks for popup menus */
    SaiseiTrackItem menu_audio[32];
    int menu_audio_count;
    SaiseiTrackItem menu_subs[32];
    int menu_sub_count;
} SaiseiApp;

static SaiseiApp g_app;

/* Forward declarations */
static void app_recompute_layout(SaiseiApp *a);
static void app_redraw(SaiseiApp *a);
static void app_apply_theme(SaiseiApp *a);
static void app_open_targets(SaiseiApp *a, const wchar_t *const *targets, int count, bool replace_queue);
static void app_play_index(SaiseiApp *a, int idx);
static void app_toggle_fullscreen(SaiseiApp *a);

/* ========================== Layout & Drawing ========================== */

static RECT make_rc(int x, int y, int w, int h) {
    RECT r = {x, y, x + w, y + h};
    return r;
}

static void app_recompute_layout(SaiseiApp *a) {
    int w = a->width;
    int h = a->height;
    MainLayout *L = &a->L;
    ZeroMemory(L, sizeof(*L));

    if (a->is_fullscreen) {
        L->stage_rc = make_rc(0, 0, w, h);
        L->video_rc = L->stage_rc;
        if (a->video_hwnd) {
            SetWindowPos(a->video_hwnd, NULL, 0, 0, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
            ShowWindow(a->video_hwnd, (a->vlc.has_media && !a->vlc.audio_only) ? SW_SHOWNOACTIVATE : SW_HIDE);
        }
        return;
    }

    int tb_h = 40;
    int tr_h = 96;
    int drw_w = a->cfg.drawer_visible ? 304 : 0;

    L->title_bar = make_rc(0, 0, w, tb_h);
    L->transport_rc = make_rc(0, h - tr_h, w, tr_h);
    L->drawer_rc = make_rc(w - drw_w, tb_h, drw_w, h - tb_h - tr_h);
    L->stage_rc = make_rc(0, tb_h, w - drw_w, h - tb_h - tr_h);
    L->video_rc = make_rc(L->stage_rc.left + 10, L->stage_rc.top + 4,
                          (L->stage_rc.right - L->stage_rc.left) - 20,
                          (L->stage_rc.bottom - L->stage_rc.top) - 12);
    if (L->video_rc.right < L->video_rc.left) L->video_rc.right = L->video_rc.left;
    if (L->video_rc.bottom < L->video_rc.top) L->video_rc.bottom = L->video_rc.top;

    /* Title bar controls */
    L->tb_logo   = make_rc(14, 8, 24, 24);
    L->tb_close  = make_rc(w - 46, 0, 46, 36);
    L->tb_max    = make_rc(w - 92, 0, 46, 36);
    L->tb_min    = make_rc(w - 138, 0, 46, 36);
    L->tb_theme  = make_rc(w - 180, 6, 32, 28);
    L->tb_pin    = make_rc(w - 216, 6, 32, 28);
    L->tb_stream = make_rc(w - 252, 6, 32, 28);
    L->tb_open   = make_rc(w - 288, 6, 32, 28);

    /* Welcome action cards (centered inside stage_rc) */
    int scx = (L->stage_rc.left + L->stage_rc.right) / 2;
    int scy = (L->stage_rc.top + L->stage_rc.bottom) / 2;
    int cw = 192, ch = 102, gap = 14;
    int cy = scy + 24;
    L->card_file   = make_rc(scx - cw - gap - cw / 2, cy, cw, ch);
    L->card_folder = make_rc(scx - cw / 2, cy, cw, ch);
    L->card_stream = make_rc(scx + cw / 2 + gap, cy, cw, ch);

    /* Transport bar controls */
    int ty = L->transport_rc.top;
    L->seek_rc    = make_rc(76, ty + 8, w - 156, 24);
    L->dur_btn_rc = make_rc(w - 74, ty + 8, 60, 24);

    int row2 = ty + 44;
    L->mute_rc = make_rc(16, row2 + 4, 34, 34);
    L->vol_rc  = make_rc(54, row2 + 9, 102, 24);

    int cx = w / 2;
    L->play_rc    = make_rc(cx - 21, row2, 42, 42);
    L->back_rc    = make_rc(cx - 63, row2 + 4, 34, 34);
    L->prev_rc    = make_rc(cx - 103, row2 + 4, 34, 34);
    L->shuffle_rc = make_rc(cx - 143, row2 + 4, 34, 34);
    L->fwd_rc     = make_rc(cx + 29, row2 + 4, 34, 34);
    L->next_rc    = make_rc(cx + 69, row2 + 4, 34, 34);
    L->repeat_rc  = make_rc(cx + 109, row2 + 4, 34, 34);

    int rx = w - 16;
    L->fs_rc       = make_rc(rx - 34, row2 + 4, 34, 34); rx -= 39;
    L->more_rc     = make_rc(rx - 34, row2 + 4, 34, 34); rx -= 39;
    L->mini_rc     = make_rc(rx - 34, row2 + 4, 34, 34); rx -= 39;
    L->playlist_rc = make_rc(rx - 34, row2 + 4, 34, 34); rx -= 39;
    L->audio_rc    = make_rc(rx - 34, row2 + 4, 34, 34); rx -= 39;
    L->sub_rc      = make_rc(rx - 34, row2 + 4, 34, 34); rx -= 41;
    L->speed_rc    = make_rc(rx - 44, row2 + 6, 44, 30);

    /* Drawer controls */
    if (drw_w > 0) {
        int dx = L->drawer_rc.left;
        int dy = L->drawer_rc.top;
        L->drw_clear  = make_rc(dx + drw_w - 42, dy + 10, 30, 30);
        L->drw_stream = make_rc(dx + drw_w - 76, dy + 10, 30, 30);
        L->drw_folder = make_rc(dx + drw_w - 110, dy + 10, 30, 30);
        L->drw_add    = make_rc(dx + drw_w - 144, dy + 10, 30, 30);
        L->drawer_list_rc = make_rc(dx + 12, dy + 50, drw_w - 24, (L->drawer_rc.bottom - dy) - 62);
    }

    /* Position child native video HWND */
    if (a->video_hwnd) {
        SetWindowPos(a->video_hwnd, NULL,
                     L->video_rc.left, L->video_rc.top,
                     L->video_rc.right - L->video_rc.left,
                     L->video_rc.bottom - L->video_rc.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        ShowWindow(a->video_hwnd, (a->vlc.has_media && !a->vlc.audio_only) ? SW_SHOWNOACTIVATE : SW_HIDE);
    }
}

static void draw_text(GpGraphics *g, const wchar_t *txt, GpFont *font, ARGB color,
                      REAL x, REAL y, REAL w, REAL h, int halign, int valign) {
    if (!txt || !txt[0] || !font) return;
    GpStringFormat *fmt = NULL;
    GpSolidFill *br = NULL;
    GdipCreateStringFormat(StringFormatFlagsNoWrap, 0, &fmt);
    GdipSetStringFormatAlign(fmt, halign);
    GdipSetStringFormatLineAlign(fmt, valign);
    GdipSetStringFormatTrimming(fmt, StringTrimmingEllipsisCharacter);
    GdipCreateSolidFill(color, &br);
    GpRectF rc = {x, y, w, h};
    GdipDrawString(g, txt, -1, font, &rc, fmt, (GpBrush *)br);
    if (br) GdipDeleteBrush((GpBrush *)br);
    if (fmt) GdipDeleteStringFormat(fmt);
}

static void draw_fluent_btn(GpGraphics *g, const SaiseiPalette *p, RECT rc, SaiseiIconId icon,
                            int id, int hover_id, int pressed_id, bool checked, bool muted_icon, REAL icon_sz) {
    bool is_hov = (hover_id == id);
    bool is_prs = (pressed_id == id);
    REAL x = (REAL)rc.left, y = (REAL)rc.top;
    REAL w = (REAL)(rc.right - rc.left), h = (REAL)(rc.bottom - rc.top);

    if (checked) {
        gdip_fill_round_rect(g, p->accent_subtle, x, y, w, h, 6.0f);
        gdip_draw_round_rect(g, p->accent, 1.0f, x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f, 6.0f);
    } else if (is_prs) {
        gdip_fill_round_rect(g, p->btn_pressed, x, y, w, h, 6.0f);
    } else if (is_hov) {
        gdip_fill_round_rect(g, p->btn_hover, x, y, w, h, 6.0f);
        gdip_draw_round_rect(g, p->border, 1.0f, x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f, 6.0f);
    }

    ARGB ic = checked ? p->accent : (muted_icon ? p->icon_muted : p->icon_primary);
    ui_draw_icon(g, icon, x + w * 0.5f, y + h * 0.5f, icon_sz, ic, p->on_accent);
}

static void draw_fluent_slider(GpGraphics *g, const SaiseiPalette *p, RECT rc, float ratio,
                               bool hovered, bool dragging, bool is_seek, float hover_ratio) {
    REAL pad = 9.0f;
    REAL x = (REAL)rc.left + pad;
    REAL w = (REAL)(rc.right - rc.left) - pad * 2.0f;
    if (w < 4.0f) w = 4.0f;
    REAL cy = (REAL)(rc.top + rc.bottom) * 0.5f;
    REAL th = (hovered || dragging) ? 5.0f : 4.0f;

    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    REAL fx = x + w * ratio;

    /* Background rail */
    gdip_fill_round_rect(g, p->slider_rail, x, cy - th * 0.5f, w, th, th * 0.5f);

    /* Subtle hover preview segment */
    if (is_seek && hovered && hover_ratio > ratio) {
        REAL hx = x + w * hover_ratio;
        ARGB hcol = (p->accent & 0x00FFFFFFu) | (60u << 24);
        gdip_fill_round_rect(g, hcol, fx, cy - th * 0.5f, hx - fx, th, th * 0.5f);
    }

    /* Active accent fill */
    if (fx > x) {
        REAL fw = fx - x;
        if (fw < th) fw = th;
        gdip_fill_round_rect(g, p->accent, x, cy - th * 0.5f, fw, th, th * 0.5f);
    }

    /* Signature Windows 11 dual-ring thumb */
    if (hovered || dragging || !is_seek) {
        REAL orad = (hovered || dragging) ? 8.0f : 6.8f;
        REAL irad = dragging ? 4.6f : (hovered ? 5.0f : 3.8f);
        GpSolidFill *b0 = NULL, *b1 = NULL, *b2 = NULL;
        GdipCreateSolidFill(p->slider_thumb_border, &b0);
        GdipCreateSolidFill(p->slider_thumb_outer, &b1);
        GdipCreateSolidFill(p->accent, &b2);
        if (b0) {
            GdipFillEllipse(g, (GpBrush *)b0, fx - orad - 0.8f, cy - orad - 0.8f, (orad + 0.8f) * 2.0f, (orad + 0.8f) * 2.0f);
            GdipDeleteBrush((GpBrush *)b0);
        }
        if (b1) {
            GdipFillEllipse(g, (GpBrush *)b1, fx - orad, cy - orad, orad * 2.0f, orad * 2.0f);
            GdipDeleteBrush((GpBrush *)b1);
        }
        if (b2) {
            GdipFillEllipse(g, (GpBrush *)b2, fx - irad, cy - irad, irad * 2.0f, irad * 2.0f);
            GdipDeleteBrush((GpBrush *)b2);
        }
    }
}

static void draw_action_card(SaiseiApp *a, GpGraphics *g, RECT rc, int id, SaiseiIconId ic,
                             const wchar_t *title, const wchar_t *sub) {
    const SaiseiPalette *p = &a->pal;
    bool hov = (a->hover_id == id);
    REAL x = (REAL)rc.left, y = (REAL)rc.top;
    REAL w = (REAL)(rc.right - rc.left), h = (REAL)(rc.bottom - rc.top);

    gdip_fill_round_rect(g, hov ? p->card_hover : p->card_bg, x, y, w, h, 10.0f);
    gdip_draw_round_rect(g, hov ? p->border_strong : p->border, 1.0f, x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f, 10.0f);
    ui_draw_icon(g, ic, x + 28.0f, y + 28.0f, 22.0f, p->accent, p->on_accent);
    draw_text(g, title, a->f_card_title, p->text_primary, x + 16.0f, y + 48.0f, w - 32.0f, 22.0f, StringAlignmentNear, StringAlignmentCenter);
    draw_text(g, sub, a->f_small, p->text_secondary, x + 16.0f, y + 70.0f, w - 32.0f, 20.0f, StringAlignmentNear, StringAlignmentCenter);
}

static void app_paint(SaiseiApp *a, GpGraphics *g) {
    const SaiseiPalette *p = &a->pal;
    const MainLayout *L = &a->L;
    int w = a->width, h = a->height;

    if (a->is_fullscreen) {
        GdipGraphicsClear(g, gdip_argb(255, 0, 0, 0));
        if (a->vlc.has_media && a->vlc.audio_only) {
            REAL cx = (REAL)w * 0.5f, cy = (REAL)h * 0.5f;
            gdip_fill_round_rect(g, gdip_argb(22, 255, 255, 255), cx - 68.0f, cy - 104.0f, 136.0f, 136.0f, 68.0f);
            ui_draw_icon(g, ICON_AUDIO, cx, cy - 36.0f, 48.0f, p->accent, p->on_accent);
            draw_text(g, a->vlc.current_title, a->f_hero, gdip_argb(255, 255, 255, 255),
                      40.0f, cy + 50.0f, (REAL)w - 80.0f, 36.0f, StringAlignmentCenter, StringAlignmentCenter);
        }
        return;
    }

    GdipGraphicsClear(g, p->window_clear);

    /* 1. Custom Windows 11 Title Bar */
    ui_draw_icon(g, ICON_APP_LOGO, (REAL)(L->tb_logo.left + L->tb_logo.right) * 0.5f,
                 (REAL)(L->tb_logo.top + L->tb_logo.bottom) * 0.5f, 20.0f, p->accent, p->on_accent);

    draw_text(g, SAISEI_APP_NAME, a->f_title, p->text_primary, 46.0f, 0.0f, 70.0f, 40.0f, StringAlignmentNear, StringAlignmentCenter);
    if (a->vlc.has_media && a->vlc.current_title[0]) {
        wchar_t sub[300];
        _snwprintf_s(sub, 300, _TRUNCATE, L"—  %s", a->vlc.current_title);
        REAL max_w = (REAL)(L->tb_open.left - 118);
        if (max_w > 60.0f) {
            draw_text(g, sub, a->f_sub, p->text_secondary, 108.0f, 0.0f, max_w, 40.0f, StringAlignmentNear, StringAlignmentCenter);
        }
    }

    draw_fluent_btn(g, p, L->tb_open,   ICON_OPEN_FILE, HIT_TB_OPEN,   a->hover_id, a->pressed_id, false, false, 15.0f);
    draw_fluent_btn(g, p, L->tb_stream, ICON_STREAM,    HIT_TB_STREAM, a->hover_id, a->pressed_id, false, false, 15.0f);
    draw_fluent_btn(g, p, L->tb_pin,    ICON_PIN,       HIT_TB_PIN,    a->hover_id, a->pressed_id, a->always_on_top, false, 15.0f);
    draw_fluent_btn(g, p, L->tb_theme,  p->is_dark ? ICON_SUN : ICON_MOON, HIT_TB_THEME, a->hover_id, a->pressed_id, false, false, 15.0f);

    /* Native-style Minimize / Maximize / Close buttons */
    GpSolidFill *wbg = NULL;
    if (a->hover_id == HIT_TB_MIN || a->hover_id == HIT_TB_MAX) {
        RECT r = (a->hover_id == HIT_TB_MIN) ? L->tb_min : L->tb_max;
        GdipCreateSolidFill(a->pressed_id == a->hover_id ? p->btn_pressed : p->btn_hover, &wbg);
        if (wbg) {
            GdipFillRectangle(g, (GpBrush *)wbg, (REAL)r.left, (REAL)r.top, (REAL)(r.right - r.left), (REAL)(r.bottom - r.top));
            GdipDeleteBrush((GpBrush *)wbg);
        }
    }
    if (a->hover_id == HIT_TB_CLOSE) {
        GdipCreateSolidFill(a->pressed_id == HIT_TB_CLOSE ? p->danger_pressed : p->danger_hover, &wbg);
        if (wbg) {
            GdipFillRectangle(g, (GpBrush *)wbg, (REAL)L->tb_close.left, (REAL)L->tb_close.top,
                              (REAL)(L->tb_close.right - L->tb_close.left), (REAL)(L->tb_close.bottom - L->tb_close.top));
            GdipDeleteBrush((GpBrush *)wbg);
        }
    }
    ui_draw_icon(g, ICON_WIN_MIN, (REAL)(L->tb_min.left + L->tb_min.right) * 0.5f, 18.0f, 14.0f, p->icon_primary, 0);
    ui_draw_icon(g, IsZoomed(a->hwnd) ? ICON_WIN_RESTORE : ICON_WIN_MAX,
                 (REAL)(L->tb_max.left + L->tb_max.right) * 0.5f, 18.0f, 14.0f, p->icon_primary, 0);
    ui_draw_icon(g, ICON_WIN_CLOSE, (REAL)(L->tb_close.left + L->tb_close.right) * 0.5f, 18.0f, 14.0f,
                 a->hover_id == HIT_TB_CLOSE ? gdip_argb(255, 255, 255, 255) : p->icon_primary, 0);

    /* 2. Center Stage (Welcome View, Audio Cover, or Black frame under libVLC) */
    if (!a->vlc.has_media) {
        REAL scx = (REAL)(L->stage_rc.left + L->stage_rc.right) * 0.5f;
        REAL scy = (REAL)(L->stage_rc.top + L->stage_rc.bottom) * 0.5f;
        ui_draw_icon(g, ICON_APP_LOGO, scx, scy - 120.0f, 56.0f, p->accent, p->on_accent);
        draw_text(g, SAISEI_APP_NAME, a->f_hero, p->text_primary,
                  (REAL)L->stage_rc.left + 20.0f, scy - 82.0f, (REAL)(L->stage_rc.right - L->stage_rc.left) - 40.0f, 40.0f,
                  StringAlignmentCenter, StringAlignmentCenter);
        draw_text(g, L"Drop any video, audio file, folder, or subtitle here  •  Powered by libVLC (Native C)",
                  a->f_sub, p->text_secondary,
                  (REAL)L->stage_rc.left + 20.0f, scy - 38.0f, (REAL)(L->stage_rc.right - L->stage_rc.left) - 40.0f, 24.0f,
                  StringAlignmentCenter, StringAlignmentCenter);
        draw_text(g, L"MKV  •  MP4  •  AVI  •  MOV  •  WEBM  •  HEVC / AV1  •  FLAC / OPUS  •  RTSP / HLS  •  100+ Formats",
                  a->f_small, p->text_tertiary,
                  (REAL)L->stage_rc.left + 20.0f, scy - 14.0f, (REAL)(L->stage_rc.right - L->stage_rc.left) - 40.0f, 20.0f,
                  StringAlignmentCenter, StringAlignmentCenter);

        draw_action_card(a, g, L->card_file,   HIT_CARD_FILE,   ICON_OPEN_FILE, L"Open File",      L"Browse local videos & audio");
        draw_action_card(a, g, L->card_folder, HIT_CARD_FOLDER, ICON_PLAYLIST,  L"Open Folder",    L"Queue all media in a folder");
        draw_action_card(a, g, L->card_stream, HIT_CARD_STREAM, ICON_STREAM,    L"Network Stream", L"Play HTTP, HLS, RTSP, UDP");
    } else if (a->vlc.audio_only) {
        gdip_fill_round_rect(g, gdip_argb(255, 14, 14, 18), (REAL)L->video_rc.left, (REAL)L->video_rc.top,
                             (REAL)(L->video_rc.right - L->video_rc.left), (REAL)(L->video_rc.bottom - L->video_rc.top), 10.0f);
        REAL cx = (REAL)(L->video_rc.left + L->video_rc.right) * 0.5f;
        REAL cy = (REAL)(L->video_rc.top + L->video_rc.bottom) * 0.5f;
        gdip_fill_round_rect(g, gdip_argb(22, 255, 255, 255), cx - 64.0f, cy - 96.0f, 128.0f, 128.0f, 64.0f);
        ui_draw_icon(g, ICON_AUDIO, cx, cy - 32.0f, 44.0f, p->accent, p->on_accent);
        draw_text(g, a->vlc.current_title, a->f_card_title, gdip_argb(255, 245, 245, 247),
                  (REAL)L->video_rc.left + 24.0f, cy + 44.0f, (REAL)(L->video_rc.right - L->video_rc.left) - 48.0f, 28.0f,
                  StringAlignmentCenter, StringAlignmentCenter);
        draw_text(g, L"Audio Track  •  Saisei + libVLC", a->f_small, gdip_argb(170, 255, 255, 255),
                  (REAL)L->video_rc.left + 24.0f, cy + 72.0f, (REAL)(L->video_rc.right - L->video_rc.left) - 48.0f, 20.0f,
                  StringAlignmentCenter, StringAlignmentCenter);
    }

    /* 3. Collapsible Play Queue Side Drawer */
    if (a->cfg.drawer_visible && L->drawer_rc.right > L->drawer_rc.left) {
        GpSolidFill *dbr = NULL;
        GdipCreateSolidFill(p->drawer_bg, &dbr);
        if (dbr) {
            GdipFillRectangle(g, (GpBrush *)dbr, (REAL)L->drawer_rc.left, (REAL)L->drawer_rc.top,
                              (REAL)(L->drawer_rc.right - L->drawer_rc.left),
                              (REAL)(L->drawer_rc.bottom - L->drawer_rc.top));
            GdipDeleteBrush((GpBrush *)dbr);
        }
        GpPen *dpen = NULL;
        if (GdipCreatePen1(p->divider, 1.0f, UnitPixel, &dpen) == 0 && dpen) {
            GdipDrawLine(g, dpen, (REAL)L->drawer_rc.left + 0.5f, (REAL)L->drawer_rc.top,
                         (REAL)L->drawer_rc.left + 0.5f, (REAL)L->drawer_rc.bottom);
            GdipDeletePen(dpen);
        }

        wchar_t qhdr[64];
        _snwprintf_s(qhdr, 64, _TRUNCATE, L"Play Queue  (%d)", a->pl.count);
        draw_text(g, qhdr, a->f_card_title, p->text_primary,
                  (REAL)L->drawer_rc.left + 16.0f, (REAL)L->drawer_rc.top + 12.0f, 150.0f, 26.0f,
                  StringAlignmentNear, StringAlignmentCenter);

        draw_fluent_btn(g, p, L->drw_add,    ICON_ADD,       HIT_DRW_ADD,    a->hover_id, a->pressed_id, false, false, 15.0f);
        draw_fluent_btn(g, p, L->drw_folder, ICON_OPEN_FILE, HIT_DRW_FOLDER, a->hover_id, a->pressed_id, false, false, 15.0f);
        draw_fluent_btn(g, p, L->drw_stream, ICON_STREAM,    HIT_DRW_STREAM, a->hover_id, a->pressed_id, false, false, 15.0f);
        draw_fluent_btn(g, p, L->drw_clear,  ICON_TRASH,     HIT_DRW_CLEAR,  a->hover_id, a->pressed_id, false, false, 15.0f);

        if (a->pl.count == 0) {
            draw_text(g, L"Queue is empty.\nDrop files here or click + to add media.", a->f_small, p->text_tertiary,
                      (REAL)L->drawer_list_rc.left + 10.0f, (REAL)L->drawer_list_rc.top + 40.0f,
                      (REAL)(L->drawer_list_rc.right - L->drawer_list_rc.left) - 20.0f, 60.0f,
                      StringAlignmentCenter, StringAlignmentCenter);
        } else {
            int row_h = 38;
            int list_h = L->drawer_list_rc.bottom - L->drawer_list_rc.top;
            GdipSetClipRect(g, (REAL)L->drawer_list_rc.left, (REAL)L->drawer_list_rc.top,
                            (REAL)(L->drawer_list_rc.right - L->drawer_list_rc.left), (REAL)list_h, 0);
            for (int i = 0; i < a->pl.count; ++i) {
                int ry = L->drawer_list_rc.top + i * row_h - a->drawer_scroll;
                if (ry + row_h < L->drawer_list_rc.top || ry > L->drawer_list_rc.bottom) continue;
                bool active = (i == a->pl.current_index);
                bool hov = (a->hover_id == HIT_DRAWER_ITEM_BASE + i);
                REAL rx = (REAL)L->drawer_list_rc.left;
                REAL rw = (REAL)(L->drawer_list_rc.right - L->drawer_list_rc.left);

                if (active) {
                    gdip_fill_round_rect(g, p->accent_subtle, rx, (REAL)ry + 2.0f, rw, (REAL)row_h - 4.0f, 6.0f);
                    gdip_fill_round_rect(g, p->accent, rx, (REAL)ry + 8.0f, 3.0f, (REAL)row_h - 16.0f, 1.5f);
                } else if (hov) {
                    gdip_fill_round_rect(g, p->btn_hover, rx, (REAL)ry + 2.0f, rw, (REAL)row_h - 4.0f, 6.0f);
                }

                wchar_t row_txt[300];
                _snwprintf_s(row_txt, 300, _TRUNCATE, L"%s%s", active ? L"▶  " : L"", a->pl.items[i].title);
                draw_text(g, row_txt, a->f_sub, active ? p->text_primary : p->text_secondary,
                          rx + 12.0f, (REAL)ry, rw - 20.0f, (REAL)row_h, StringAlignmentNear, StringAlignmentCenter);
            }
            GdipResetClip(g);
        }
    }

    /* 4. Bottom Fluent Transport Bar */
    GpSolidFill *tbr = NULL;
    GdipCreateSolidFill(p->transport_bg, &tbr);
    if (tbr) {
        GdipFillRectangle(g, (GpBrush *)tbr, (REAL)L->transport_rc.left, (REAL)L->transport_rc.top,
                          (REAL)(L->transport_rc.right - L->transport_rc.left),
                          (REAL)(L->transport_rc.bottom - L->transport_rc.top));
        GdipDeleteBrush((GpBrush *)tbr);
    }
    GpPen *tpen = NULL;
    if (GdipCreatePen1(p->divider, 1.0f, UnitPixel, &tpen) == 0 && tpen) {
        GdipDrawLine(g, tpen, 0.0f, (REAL)L->transport_rc.top + 0.5f, (REAL)w, (REAL)L->transport_rc.top + 0.5f);
        GdipDeletePen(tpen);
    }

    /* Timestamps & Seek Slider */
    int64_t shown_pos = a->dragging_seek && a->dur_ms > 0 ? (int64_t)(a->scrub_ratio * (double)a->dur_ms) : a->pos_ms;
    wchar_t t_pos[32], t_dur[32];
    saisei_format_duration(shown_pos, t_pos, 32);
    if (a->cfg.show_remaining && a->dur_ms > 0) {
        wchar_t rem[32];
        int64_t diff = a->dur_ms - shown_pos;
        saisei_format_duration(diff > 0 ? diff : 0, rem, 32);
        _snwprintf_s(t_dur, 32, _TRUNCATE, L"-%s", rem);
    } else {
        saisei_format_duration(a->dur_ms, t_dur, 32);
    }

    draw_text(g, t_pos, a->f_small, p->text_secondary, 16.0f, (REAL)L->seek_rc.top, 56.0f, 24.0f, StringAlignmentNear, StringAlignmentCenter);
    if (a->hover_id == HIT_DURATION_BTN) {
        gdip_fill_round_rect(g, p->btn_hover, (REAL)L->dur_btn_rc.left, (REAL)L->dur_btn_rc.top,
                             (REAL)(L->dur_btn_rc.right - L->dur_btn_rc.left), 24.0f, 5.0f);
    }
    draw_text(g, t_dur, a->f_small, a->hover_id == HIT_DURATION_BTN ? p->text_primary : p->text_secondary,
              (REAL)L->dur_btn_rc.left, (REAL)L->dur_btn_rc.top, (REAL)(L->dur_btn_rc.right - L->dur_btn_rc.left), 24.0f,
              StringAlignmentFar, StringAlignmentCenter);

    float seek_ratio = a->dragging_seek ? a->scrub_ratio : (a->dur_ms > 0 ? (float)((double)a->pos_ms / (double)a->dur_ms) : 0.0f);
    draw_fluent_slider(g, p, L->seek_rc, seek_ratio, a->seek_hovered, a->dragging_seek, true, a->seek_hover_ratio);

    /* Volume Zone */
    SaiseiIconId vol_ic = (a->vlc.muted || a->vlc.volume == 0) ? ICON_VOL_MUTE : (a->vlc.volume < 50 ? ICON_VOL_LOW : ICON_VOL_HIGH);
    draw_fluent_btn(g, p, L->mute_rc, vol_ic, HIT_MUTE, a->hover_id, a->pressed_id, false, false, 16.0f);
    float vol_ratio = a->vlc.muted ? 0.0f : (float)a->vlc.volume / 150.0f;
    draw_fluent_slider(g, p, L->vol_rc, vol_ratio, a->hover_id == HIT_VOLUME, a->dragging_vol, false, 0.0f);

    wchar_t vol_txt[16];
    if (a->vlc.muted) wcsncpy_s(vol_txt, 16, L"Muted", _TRUNCATE);
    else _snwprintf_s(vol_txt, 16, _TRUNCATE, L"%d%%", a->vlc.volume);
    draw_text(g, vol_txt, a->f_small, p->text_tertiary, (REAL)L->vol_rc.right + 6.0f, (REAL)L->vol_rc.top, 42.0f, 24.0f,
              StringAlignmentNear, StringAlignmentCenter);

    /* Center Transport Buttons */
    draw_fluent_btn(g, p, L->shuffle_rc, ICON_SHUFFLE,   HIT_SHUFFLE,   a->hover_id, a->pressed_id, a->pl.shuffle, !a->pl.shuffle, 16.0f);
    draw_fluent_btn(g, p, L->prev_rc,    ICON_PREV,      HIT_PREV,      a->hover_id, a->pressed_id, false, false, 16.0f);
    draw_fluent_btn(g, p, L->back_rc,    ICON_SKIP_BACK, HIT_SKIP_BACK, a->hover_id, a->pressed_id, false, false, 16.0f);

    /* Primary Circular Accent Play/Pause Button */
    ARGB play_bg = (a->pressed_id == HIT_PLAY_PAUSE) ? p->accent_pressed
                 : (a->hover_id == HIT_PLAY_PAUSE ? p->accent_hover : p->accent);
    GpSolidFill *pbr = NULL;
    GdipCreateSolidFill(play_bg, &pbr);
    if (pbr) {
        GdipFillEllipse(g, (GpBrush *)pbr, (REAL)L->play_rc.left, (REAL)L->play_rc.top, 42.0f, 42.0f);
        GdipDeleteBrush((GpBrush *)pbr);
    }
    ui_draw_icon(g, a->is_playing ? ICON_PAUSE : ICON_PLAY,
                 (REAL)(L->play_rc.left + L->play_rc.right) * 0.5f,
                 (REAL)(L->play_rc.top + L->play_rc.bottom) * 0.5f,
                 19.0f, p->on_accent, 0);

    draw_fluent_btn(g, p, L->fwd_rc,  ICON_SKIP_FWD, HIT_SKIP_FWD, a->hover_id, a->pressed_id, false, false, 16.0f);
    draw_fluent_btn(g, p, L->next_rc, ICON_NEXT,     HIT_NEXT,     a->hover_id, a->pressed_id, false, false, 16.0f);

    SaiseiIconId rep_ic = (a->pl.repeat_mode == REPEAT_ONE) ? ICON_REPEAT_ONE : ICON_REPEAT;
    bool rep_on = (a->pl.repeat_mode != REPEAT_NONE);
    draw_fluent_btn(g, p, L->repeat_rc, rep_ic, HIT_REPEAT, a->hover_id, a->pressed_id, rep_on, !rep_on, 16.0f);

    /* Right Controls Zone */
    bool sp_hov = (a->hover_id == HIT_SPEED);
    gdip_fill_round_rect(g, sp_hov ? p->card_hover : p->card_bg,
                         (REAL)L->speed_rc.left, (REAL)L->speed_rc.top, 44.0f, 30.0f, 6.0f);
    gdip_draw_round_rect(g, sp_hov ? p->border_strong : p->border, 1.0f,
                         (REAL)L->speed_rc.left + 0.5f, (REAL)L->speed_rc.top + 0.5f, 43.0f, 29.0f, 6.0f);
    wchar_t sp_txt[16];
    _snwprintf_s(sp_txt, 16, _TRUNCATE, L"%gx", a->vlc.rate);
    draw_text(g, sp_txt, a->f_pill, p->text_primary,
              (REAL)L->speed_rc.left, (REAL)L->speed_rc.top, 44.0f, 30.0f, StringAlignmentCenter, StringAlignmentCenter);

    draw_fluent_btn(g, p, L->sub_rc,      ICON_SUBTITLES,  HIT_SUBTITLES,  a->hover_id, a->pressed_id, false, false, 16.0f);
    draw_fluent_btn(g, p, L->audio_rc,    ICON_AUDIO,      HIT_AUDIO,      a->hover_id, a->pressed_id, false, false, 16.0f);
    draw_fluent_btn(g, p, L->playlist_rc, ICON_PLAYLIST,   HIT_PLAYLIST,   a->hover_id, a->pressed_id, a->cfg.drawer_visible, false, 16.0f);
    draw_fluent_btn(g, p, L->mini_rc,     ICON_MINI,       HIT_MINI,       a->hover_id, a->pressed_id, a->is_mini, false, 16.0f);
    draw_fluent_btn(g, p, L->more_rc,     ICON_MORE,       HIT_MORE,       a->hover_id, a->pressed_id, false, false, 16.0f);
    draw_fluent_btn(g, p, L->fs_rc,       ICON_FULLSCREEN, HIT_FULLSCREEN, a->hover_id, a->pressed_id, false, false, 16.0f);
}

static void ensure_backbuffer(SaiseiApp *a, HDC hdc, int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (a->mem_dc && a->buf_w == w && a->buf_h == h) return;

    if (a->mem_bmp) { DeleteObject(a->mem_bmp); a->mem_bmp = NULL; }
    if (!a->mem_dc) a->mem_dc = CreateCompatibleDC(hdc);

    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    a->mem_bmp = CreateDIBSection(a->mem_dc, &bmi, DIB_RGB_COLORS, &a->mem_bits, NULL, 0);
    if (a->mem_bmp) {
        SelectObject(a->mem_dc, a->mem_bmp);
        a->buf_w = w;
        a->buf_h = h;
    }
}

static void app_redraw(SaiseiApp *a) {
    if (a->hwnd) InvalidateRect(a->hwnd, NULL, FALSE);
}

/* ========================== Hit Testing ========================== */

static int app_hit_test(const SaiseiApp *a, POINT pt) {
    const MainLayout *L = &a->L;
    if (a->is_fullscreen) return HIT_VIDEO_STAGE;

    if (PtInRect(&L->tb_close, pt))  return HIT_TB_CLOSE;
    if (PtInRect(&L->tb_max, pt))    return HIT_TB_MAX;
    if (PtInRect(&L->tb_min, pt))    return HIT_TB_MIN;
    if (PtInRect(&L->tb_theme, pt))  return HIT_TB_THEME;
    if (PtInRect(&L->tb_pin, pt))    return HIT_TB_PIN;
    if (PtInRect(&L->tb_stream, pt)) return HIT_TB_STREAM;
    if (PtInRect(&L->tb_open, pt))   return HIT_TB_OPEN;
    if (PtInRect(&L->tb_logo, pt))   return HIT_TB_LOGO;

    if (PtInRect(&L->seek_rc, pt))     return HIT_SEEK;
    if (PtInRect(&L->dur_btn_rc, pt))  return HIT_DURATION_BTN;
    if (PtInRect(&L->mute_rc, pt))     return HIT_MUTE;
    if (PtInRect(&L->vol_rc, pt))      return HIT_VOLUME;
    if (PtInRect(&L->shuffle_rc, pt))  return HIT_SHUFFLE;
    if (PtInRect(&L->prev_rc, pt))     return HIT_PREV;
    if (PtInRect(&L->back_rc, pt))     return HIT_SKIP_BACK;
    if (PtInRect(&L->play_rc, pt))     return HIT_PLAY_PAUSE;
    if (PtInRect(&L->fwd_rc, pt))      return HIT_SKIP_FWD;
    if (PtInRect(&L->next_rc, pt))     return HIT_NEXT;
    if (PtInRect(&L->repeat_rc, pt))   return HIT_REPEAT;
    if (PtInRect(&L->speed_rc, pt))    return HIT_SPEED;
    if (PtInRect(&L->sub_rc, pt))      return HIT_SUBTITLES;
    if (PtInRect(&L->audio_rc, pt))    return HIT_AUDIO;
    if (PtInRect(&L->playlist_rc, pt)) return HIT_PLAYLIST;
    if (PtInRect(&L->mini_rc, pt))     return HIT_MINI;
    if (PtInRect(&L->more_rc, pt))     return HIT_MORE;
    if (PtInRect(&L->fs_rc, pt))       return HIT_FULLSCREEN;

    if (a->cfg.drawer_visible) {
        if (PtInRect(&L->drw_add, pt))    return HIT_DRW_ADD;
        if (PtInRect(&L->drw_folder, pt)) return HIT_DRW_FOLDER;
        if (PtInRect(&L->drw_stream, pt)) return HIT_DRW_STREAM;
        if (PtInRect(&L->drw_clear, pt))  return HIT_DRW_CLEAR;
        if (PtInRect(&L->drawer_list_rc, pt) && a->pl.count > 0) {
            int idx = (pt.y - L->drawer_list_rc.top + a->drawer_scroll) / 38;
            if (idx >= 0 && idx < a->pl.count) return HIT_DRAWER_ITEM_BASE + idx;
        }
    }

    if (!a->vlc.has_media) {
        if (PtInRect(&L->card_file, pt))   return HIT_CARD_FILE;
        if (PtInRect(&L->card_folder, pt)) return HIT_CARD_FOLDER;
        if (PtInRect(&L->card_stream, pt)) return HIT_CARD_STREAM;
    } else if (PtInRect(&L->stage_rc, pt)) {
        return HIT_VIDEO_STAGE;
    }

    return HIT_NONE;
}

static float slider_ratio_from_x(RECT rc, int x) {
    float pad = 9.0f;
    float usable = (float)(rc.right - rc.left) - pad * 2.0f;
    if (usable < 1.0f) usable = 1.0f;
    float r = ((float)x - ((float)rc.left + pad)) / usable;
    if (r < 0.0f) r = 0.0f;
    if (r > 1.0f) r = 1.0f;
    return r;
}

/* ========================== Actions & Dialogs ========================== */

static void app_show_osd(SaiseiApp *a, const wchar_t *fmt, ...) {
    wchar_t buf[256];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf_s(buf, 256, _TRUNCATE, fmt, ap);
    va_end(ap);
    osd_show(&a->osd, buf, 1200);
}

static void app_apply_theme(SaiseiApp *a) {
    win11_build_palette(a->cfg.theme_mode, a->cfg.backdrop_mode, &a->pal);
    win11_apply_effects(a->hwnd, a->pal.is_dark, a->cfg.backdrop_mode,
                        !a->is_fullscreen && !IsZoomed(a->hwnd));
    fshud_set_palette(&a->fshud, &a->pal);
    app_redraw(a);
}

static void app_open_files_dialog(SaiseiApp *a, bool append) {
    wchar_t *buf = (wchar_t *)calloc(32768, sizeof(wchar_t));
    if (!buf) return;

    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = a->hwnd;
    ofn.lpstrFilter =
        L"All Media Files\0*.mp4;*.mkv;*.avi;*.mov;*.webm;*.wmv;*.flv;*.m4v;*.ts;*.m2ts;*.mpg;*.mpeg;*.vob;*.ogv;*.3gp;*.y4m;*.mp3;*.flac;*.wav;*.aac;*.m4a;*.opus;*.ogg;*.m3u;*.m3u8\0"
        L"Video Files\0*.mp4;*.mkv;*.avi;*.mov;*.webm;*.wmv;*.flv;*.m4v;*.ts;*.m2ts;*.mpg;*.mpeg;*.vob;*.y4m\0"
        L"Audio Files\0*.mp3;*.flac;*.wav;*.aac;*.m4a;*.opus;*.ogg;*.wma\0"
        L"All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 32768;
    ofn.lpstrInitialDir = a->cfg.last_dir[0] ? a->cfg.last_dir : NULL;
    ofn.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    if (GetOpenFileNameW(&ofn)) {
        const wchar_t *p = buf;
        size_t first_len = wcslen(p);
        if (p[first_len + 1] == L'\0') {
            /* Single file selected */
            wcsncpy_s(a->cfg.last_dir, SAISEI_MAX_PATH, p, _TRUNCATE);
            wchar_t *sl = wcsrchr(a->cfg.last_dir, L'\\');
            if (sl) *sl = L'\0';
            const wchar_t *arr[1] = {p};
            app_open_targets(a, arr, 1, !append);
        } else {
            /* Multiple files: first string is directory, followed by filenames */
            const wchar_t *dir = p;
            wcsncpy_s(a->cfg.last_dir, SAISEI_MAX_PATH, dir, _TRUNCATE);
            const wchar_t *cur = p + first_len + 1;
            const wchar_t *paths[512];
            wchar_t *allocs[512];
            int count = 0;
            while (*cur && count < 512) {
                wchar_t *full = (wchar_t *)malloc(SAISEI_MAX_PATH * sizeof(wchar_t));
                if (!full) break;
                _snwprintf_s(full, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", dir, cur);
                allocs[count] = full;
                paths[count] = full;
                count++;
                cur += wcslen(cur) + 1;
            }
            if (count > 0) app_open_targets(a, paths, count, !append);
            for (int i = 0; i < count; ++i) free(allocs[i]);
        }
    }
    free(buf);
}

static void app_open_folder_dialog(SaiseiApp *a, bool append) {
    IFileOpenDialog *dlg = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_ALL, &IID_IFileOpenDialog, (void **)&dlg)) && dlg) {
        DWORD opts = 0;
        dlg->lpVtbl->GetOptions(dlg, &opts);
        dlg->lpVtbl->SetOptions(dlg, opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        dlg->lpVtbl->SetTitle(dlg, L"Open Media Folder — Saisei");
        if (SUCCEEDED(dlg->lpVtbl->Show(dlg, a->hwnd))) {
            IShellItem *item = NULL;
            if (SUCCEEDED(dlg->lpVtbl->GetResult(dlg, &item)) && item) {
                wchar_t *path = NULL;
                if (SUCCEEDED(item->lpVtbl->GetDisplayName(item, SIGDN_FILESYSPATH, &path)) && path) {
                    wcsncpy_s(a->cfg.last_dir, SAISEI_MAX_PATH, path, _TRUNCATE);
                    const wchar_t *arr[1] = {path};
                    app_open_targets(a, arr, 1, !append);
                    CoTaskMemFree(path);
                }
                item->lpVtbl->Release(item);
            }
        }
        dlg->lpVtbl->Release(dlg);
    }
}

static void app_open_stream_dialog(SaiseiApp *a, bool append) {
    wchar_t url[SAISEI_MAX_PATH];
    if (dialog_prompt_stream_url(a->hwnd, a->pal.is_dark, url, SAISEI_MAX_PATH)) {
        const wchar_t *arr[1] = {url};
        app_open_targets(a, arr, 1, !append);
    }
}

static void app_open_subtitle_dialog(SaiseiApp *a) {
    if (!a->vlc.has_media) {
        app_show_osd(a, L"Start playing a video first");
        return;
    }
    wchar_t file[SAISEI_MAX_PATH] = {0};
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = a->hwnd;
    ofn.lpstrFilter = L"Subtitle Files\0*.srt;*.ass;*.ssa;*.vtt;*.sub;*.idx;*.smi\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = SAISEI_MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        if (vlc_engine_load_external_subtitle(&a->vlc, file)) {
            const wchar_t *name = wcsrchr(file, L'\\');
            app_show_osd(a, L"Subtitle loaded: %s", name ? name + 1 : file);
        } else {
            app_show_osd(a, L"Could not load subtitle");
        }
    }
}

static void app_play_index(SaiseiApp *a, int idx) {
    if (idx < 0 || idx >= a->pl.count) return;
    a->pl.current_index = idx;
    const SaiseiPlaylistItem *it = &a->pl.items[idx];
    if (vlc_engine_play_target(&a->vlc, it->target)) {
        wchar_t win_title[320];
        _snwprintf_s(win_title, 320, _TRUNCATE, L"%s — %s", a->vlc.current_title, SAISEI_APP_NAME);
        SetWindowTextW(a->hwnd, win_title);
        app_recompute_layout(a);
        app_redraw(a);
    }
}

static void app_open_targets(SaiseiApp *a, const wchar_t *const *targets, int count, bool replace_queue) {
    if (!targets || count <= 0) return;

    if (count == 1 && saisei_is_subtitle_ext(targets[0]) && a->vlc.has_media) {
        if (vlc_engine_load_external_subtitle(&a->vlc, targets[0])) {
            const wchar_t *name = wcsrchr(targets[0], L'\\');
            app_show_osd(a, L"Subtitle loaded: %s", name ? name + 1 : targets[0]);
        }
        return;
    }

    if (replace_queue) {
        playlist_clear(&a->pl);
        a->drawer_scroll = 0;
    }

    int first_added = -1;
    int added_count = 0;
    for (int i = 0; i < count; ++i) {
        int before = a->pl.count;
        int idx = playlist_add_target(&a->pl, targets[i]);
        if (idx >= 0) {
            if (first_added < 0) first_added = idx;
            added_count += (a->pl.count - before);
        }
    }

    if (first_added >= 0) {
        if (replace_queue || !a->vlc.has_media) {
            app_play_index(a, first_added);
        } else {
            app_show_osd(a, L"Added %d item(s) to Play Queue", added_count);
            app_redraw(a);
        }
    } else {
        app_show_osd(a, L"No supported media files found");
    }
}

static void app_toggle_play_pause(SaiseiApp *a) {
    if (!a->vlc.has_media) {
        if (a->pl.count > 0) {
            app_play_index(a, a->pl.current_index >= 0 ? a->pl.current_index : 0);
        } else {
            app_open_files_dialog(a, false);
        }
        return;
    }
    bool was_playing = vlc_engine_is_playing(&a->vlc);
    vlc_engine_toggle_pause(&a->vlc);
    a->is_playing = !was_playing;
    app_show_osd(a, a->is_playing ? L"Playing" : L"Paused");
    app_redraw(a);
}

static void app_play_next(SaiseiApp *a, bool auto_advance) {
    int nxt = playlist_next_index(&a->pl, auto_advance);
    if (nxt >= 0) {
        app_play_index(a, nxt);
    } else if (auto_advance) {
        a->is_playing = false;
        app_redraw(a);
    }
}

static void app_play_prev(SaiseiApp *a) {
    if (vlc_engine_get_time(&a->vlc) > 3500) {
        vlc_engine_seek_ms(&a->vlc, 0);
        app_show_osd(a, L"Restarted Track");
        return;
    }
    int prv = playlist_prev_index(&a->pl);
    if (prv >= 0) app_play_index(a, prv);
}

static void app_set_volume(SaiseiApp *a, int vol) {
    int nv = vlc_engine_set_volume(&a->vlc, vol);
    a->cfg.volume = nv;
    a->cfg.muted = a->vlc.muted;
    app_show_osd(a, L"Volume  %d%%", nv);
    fshud_update_state(&a->fshud, a->vlc.current_title, a->is_playing, a->pos_ms, a->dur_ms, a->vlc.volume, a->vlc.muted);
    app_redraw(a);
}

static void app_toggle_mute(SaiseiApp *a) {
    bool m = vlc_engine_set_mute(&a->vlc, !a->vlc.muted);
    a->cfg.muted = m;
    if (m) app_show_osd(a, L"Muted");
    else app_show_osd(a, L"Volume  %d%%", a->vlc.volume);
    fshud_update_state(&a->fshud, a->vlc.current_title, a->is_playing, a->pos_ms, a->dur_ms, a->vlc.volume, a->vlc.muted);
    app_redraw(a);
}

static void app_set_rate(SaiseiApp *a, float rate) {
    float r = vlc_engine_set_rate(&a->vlc, rate);
    a->cfg.rate = r;
    app_show_osd(a, L"Playback Speed  %gx", r);
    app_redraw(a);
}

static void app_step_rate(SaiseiApp *a, int dir) {
    int best = 3;
    float best_d = 999.0f;
    for (int i = 0; i < SAISEI_SPEED_COUNT; ++i) {
        float d = a->vlc.rate - SAISEI_SPEEDS[i];
        if (d < 0) d = -d;
        if (d < best_d) { best_d = d; best = i; }
    }
    int nxt = best + dir;
    if (nxt < 0) nxt = 0;
    if (nxt >= SAISEI_SPEED_COUNT) nxt = SAISEI_SPEED_COUNT - 1;
    app_set_rate(a, SAISEI_SPEEDS[nxt]);
}

static void app_set_always_on_top(SaiseiApp *a, bool on) {
    a->always_on_top = on;
    SetWindowPos(a->hwnd, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    app_show_osd(a, on ? L"Always on Top: On" : L"Always on Top: Off");
    app_redraw(a);
}

static void app_toggle_mini_player(SaiseiApp *a) {
    a->is_mini = !a->is_mini;
    if (a->is_mini) {
        if (a->is_fullscreen) app_toggle_fullscreen(a);
        GetWindowRect(a->hwnd, &a->pre_mini_rect);
        a->cfg.drawer_visible = false;
        ShowWindow(a->hwnd, SW_RESTORE);
        SetWindowPos(a->hwnd, HWND_TOPMOST, a->pre_mini_rect.left, a->pre_mini_rect.top, 540, 360, SWP_SHOWWINDOW);
        a->always_on_top = true;
        app_show_osd(a, L"Mini Player");
    } else {
        a->always_on_top = false;
        SetWindowPos(a->hwnd, HWND_NOTOPMOST,
                     a->pre_mini_rect.left, a->pre_mini_rect.top,
                     a->pre_mini_rect.right - a->pre_mini_rect.left,
                     a->pre_mini_rect.bottom - a->pre_mini_rect.top, SWP_SHOWWINDOW);
        app_show_osd(a, L"Standard View");
    }
    app_recompute_layout(a);
    app_redraw(a);
}

static void app_toggle_fullscreen(SaiseiApp *a) {
    if (a->is_mini) app_toggle_mini_player(a);

    if (!a->is_fullscreen) {
        a->is_fullscreen = true;
        a->pre_fs_maximized = IsZoomed(a->hwnd) != FALSE;
        a->pre_fs_drawer = a->cfg.drawer_visible;
        GetWindowRect(a->hwnd, &a->pre_fs_rect);

        HMONITOR mon = MonitorFromWindow(a->hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {sizeof(mi)};
        GetMonitorInfoW(mon, &mi);

        LONG_PTR style = GetWindowLongPtrW(a->hwnd, GWL_STYLE);
        SetWindowLongPtrW(a->hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(a->hwnd, HWND_TOP,
                     mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        win11_set_corners(a->hwnd, false);

        fshud_update_state(&a->fshud, a->vlc.current_title, a->is_playing, a->pos_ms, a->dur_ms, a->vlc.volume, a->vlc.muted);
        fshud_show(&a->fshud);
        SetTimer(a->hwnd, TIMER_FS_IDLE, 2600, NULL);
    } else {
        a->is_fullscreen = false;
        KillTimer(a->hwnd, TIMER_FS_IDLE);
        fshud_hide(&a->fshud);
        if (a->cursor_hidden) { ShowCursor(TRUE); a->cursor_hidden = false; }

        LONG_PTR style = GetWindowLongPtrW(a->hwnd, GWL_STYLE);
        SetWindowLongPtrW(a->hwnd, GWL_STYLE, style | (WS_OVERLAPPEDWINDOW & ~WS_CAPTION));
        SetWindowPos(a->hwnd, a->always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST,
                     a->pre_fs_rect.left, a->pre_fs_rect.top,
                     a->pre_fs_rect.right - a->pre_fs_rect.left,
                     a->pre_fs_rect.bottom - a->pre_fs_rect.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        if (a->pre_fs_maximized) ShowWindow(a->hwnd, SW_MAXIMIZE);
        a->cfg.drawer_visible = a->pre_fs_drawer;
        app_apply_theme(a);
    }
    app_recompute_layout(a);
    app_redraw(a);
}

static void on_hud_action(HudAction act, float ratio, void *ctx) {
    SaiseiApp *a = (SaiseiApp *)ctx;
    switch (act) {
        case HUD_PLAY_PAUSE: app_toggle_play_pause(a); break;
        case HUD_PREV:       app_play_prev(a); break;
        case HUD_NEXT:       app_play_next(a, false); break;
        case HUD_SKIP_BACK: {
            int64_t ms = vlc_engine_skip_seconds(&a->vlc, -10);
            wchar_t t[32]; saisei_format_duration(ms, t, 32);
            app_show_osd(a, L"Seek -10s  •  %s", t);
            break;
        }
        case HUD_SKIP_FWD: {
            int64_t ms = vlc_engine_skip_seconds(&a->vlc, 10);
            wchar_t t[32]; saisei_format_duration(ms, t, 32);
            app_show_osd(a, L"Seek +10s  •  %s", t);
            break;
        }
        case HUD_MUTE:       app_toggle_mute(a); break;
        case HUD_EXIT_FS:    app_toggle_fullscreen(a); break;
        case HUD_SEEK:       vlc_engine_seek_ratio(&a->vlc, ratio); break;
        case HUD_VOLUME:     app_set_volume(a, (int)(ratio * 150.0f + 0.5f)); break;
        default: break;
    }
    if (a->is_fullscreen) SetTimer(a->hwnd, TIMER_FS_IDLE, 2600, NULL);
}

/* ========================== Popup Menus ========================== */

static void popup_menu_at_rect(SaiseiApp *a, HMENU menu, RECT anchor) {
    POINT pt = {anchor.left, anchor.top - 4};
    ClientToScreen(a->hwnd, &pt);
    SetForegroundWindow(a->hwnd);
    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_BOTTOMALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, a->hwnd, NULL);
    DestroyMenu(menu);
}

static void show_speed_menu(SaiseiApp *a) {
    HMENU m = CreatePopupMenu();
    for (int i = 0; i < SAISEI_SPEED_COUNT; ++i) {
        wchar_t lbl[32];
        _snwprintf_s(lbl, 32, _TRUNCATE, SAISEI_SPEEDS[i] == 1.0f ? L"%gx (Normal)" : L"%gx", SAISEI_SPEEDS[i]);
        UINT flags = MF_STRING | (fabsf(a->vlc.rate - SAISEI_SPEEDS[i]) < 0.01f ? MF_CHECKED : 0);
        AppendMenuW(m, flags, CMD_SPEED_BASE + i, lbl);
    }
    popup_menu_at_rect(a, m, a->L.speed_rc);
}

static void show_audio_menu(SaiseiApp *a) {
    HMENU m = CreatePopupMenu();
    int cur = -1;
    a->menu_audio_count = vlc_engine_get_audio_tracks(&a->vlc, a->menu_audio, 32, &cur);
    if (a->menu_audio_count == 0) {
        AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"No audio tracks available");
    } else {
        for (int i = 0; i < a->menu_audio_count; ++i) {
            UINT fl = MF_STRING | (a->menu_audio[i].id == cur ? MF_CHECKED : 0);
            AppendMenuW(m, fl, CMD_AUDIO_BASE + i, a->menu_audio[i].name);
        }
    }
    popup_menu_at_rect(a, m, a->L.audio_rc);
}

static void show_subtitles_menu(SaiseiApp *a) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, CMD_LOAD_SUBTITLE, L"Load External Subtitle File...");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    int cur = -1;
    a->menu_sub_count = vlc_engine_get_subtitle_tracks(&a->vlc, a->menu_subs, 32, &cur);
    if (a->menu_sub_count == 0) {
        AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"No embedded subtitles");
    } else {
        for (int i = 0; i < a->menu_sub_count; ++i) {
            UINT fl = MF_STRING | (a->menu_subs[i].id == cur ? MF_CHECKED : 0);
            AppendMenuW(m, fl, CMD_SUB_BASE + i, a->menu_subs[i].name);
        }
    }
    popup_menu_at_rect(a, m, a->L.sub_rc);
}

static HMENU build_tools_menu(SaiseiApp *a, bool include_play_fs) {
    HMENU m = CreatePopupMenu();
    if (include_play_fs) {
        AppendMenuW(m, MF_STRING, CMD_PLAY_PAUSE, a->is_playing ? L"Pause\tSpace" : L"Play\tSpace");
        AppendMenuW(m, MF_STRING, CMD_FULLSCREEN, a->is_fullscreen ? L"Exit Fullscreen\tF" : L"Fullscreen\tF");
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    }

    AppendMenuW(m, MF_STRING, CMD_OPEN_FILE,   L"Open File...\tCtrl+O");
    AppendMenuW(m, MF_STRING, CMD_OPEN_FOLDER, L"Open Folder...");
    AppendMenuW(m, MF_STRING, CMD_OPEN_STREAM, L"Open Network Stream...\tCtrl+N");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);

    HMENU ar = CreatePopupMenu();
    for (int i = 0; i < SAISEI_ASPECT_COUNT; ++i) {
        AppendMenuW(ar, MF_STRING | (a->vlc.aspect_idx == i ? MF_CHECKED : 0), CMD_ASPECT_BASE + i, SAISEI_ASPECT_LABELS[i]);
    }
    AppendMenuW(m, MF_POPUP, (UINT_PTR)ar, L"Aspect Ratio");

    HMENU eq = CreatePopupMenu();
    AppendMenuW(eq, MF_STRING | (a->vlc.eq_preset_idx < 0 ? MF_CHECKED : 0), CMD_EQ_OFF, L"Off (Bypass)");
    AppendMenuW(eq, MF_SEPARATOR, 0, NULL);
    int eq_n = vlc_engine_get_eq_preset_count(&a->vlc);
    if (eq_n > 24) eq_n = 24;
    for (int i = 0; i < eq_n; ++i) {
        wchar_t nm[64];
        if (vlc_engine_get_eq_preset_name(&a->vlc, i, nm, 64)) {
            AppendMenuW(eq, MF_STRING | (a->vlc.eq_preset_idx == i ? MF_CHECKED : 0), CMD_EQ_BASE + i, nm);
        }
    }
    AppendMenuW(m, MF_POPUP, (UINT_PTR)eq, L"Audio Equalizer Presets");

    AppendMenuW(m, MF_STRING, CMD_SNAPSHOT,   L"Take Video Snapshot\tShift+S");
    AppendMenuW(m, MF_STRING, CMD_MEDIA_INFO, L"Media Information\tCtrl+I");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);

    HMENU vis = CreatePopupMenu();
    AppendMenuW(vis, MF_STRING | (a->cfg.backdrop_mode == BACKDROP_MICA     ? MF_CHECKED : 0), CMD_BD_MICA,     L"Backdrop: Mica");
    AppendMenuW(vis, MF_STRING | (a->cfg.backdrop_mode == BACKDROP_MICA_ALT ? MF_CHECKED : 0), CMD_BD_MICA_ALT, L"Backdrop: Mica Alt");
    AppendMenuW(vis, MF_STRING | (a->cfg.backdrop_mode == BACKDROP_ACRYLIC  ? MF_CHECKED : 0), CMD_BD_ACRYLIC,  L"Backdrop: Acrylic");
    AppendMenuW(vis, MF_STRING | (a->cfg.backdrop_mode == BACKDROP_SOLID    ? MF_CHECKED : 0), CMD_BD_SOLID,    L"Backdrop: Solid");
    AppendMenuW(vis, MF_SEPARATOR, 0, NULL);
    AppendMenuW(vis, MF_STRING | (a->cfg.theme_mode == THEME_SYSTEM ? MF_CHECKED : 0), CMD_TH_SYSTEM, L"Theme: Match Windows");
    AppendMenuW(vis, MF_STRING | (a->cfg.theme_mode == THEME_DARK   ? MF_CHECKED : 0), CMD_TH_DARK,   L"Theme: Dark");
    AppendMenuW(vis, MF_STRING | (a->cfg.theme_mode == THEME_LIGHT  ? MF_CHECKED : 0), CMD_TH_LIGHT,  L"Theme: Light");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)vis, L"Windows 11 Appearance");

    AppendMenuW(m, MF_STRING, CMD_SET_DEFAULT, L"Set Saisei as Default MP4 / Media Player...");
    AppendMenuW(m, MF_STRING, CMD_SHORTCUTS,   L"Keyboard Shortcuts...");
    return m;
}

static void handle_menu_command(SaiseiApp *a, UINT cmd) {
    if (cmd >= CMD_SPEED_BASE && cmd < (UINT)(CMD_SPEED_BASE + SAISEI_SPEED_COUNT)) {
        app_set_rate(a, SAISEI_SPEEDS[cmd - CMD_SPEED_BASE]);
        return;
    }
    if (cmd >= CMD_ASPECT_BASE && cmd < (UINT)(CMD_ASPECT_BASE + SAISEI_ASPECT_COUNT)) {
        int idx = (int)(cmd - CMD_ASPECT_BASE);
        vlc_engine_set_aspect(&a->vlc, idx);
        app_show_osd(a, L"Aspect Ratio: %s", SAISEI_ASPECT_LABELS[idx]);
        return;
    }
    if (cmd == CMD_EQ_OFF) {
        vlc_engine_set_eq_preset(&a->vlc, -1);
        app_show_osd(a, L"Equalizer: Off");
        return;
    }
    if (cmd >= CMD_EQ_BASE && cmd < CMD_EQ_BASE + 32) {
        int idx = (int)(cmd - CMD_EQ_BASE);
        vlc_engine_set_eq_preset(&a->vlc, idx);
        wchar_t nm[64] = L"";
        vlc_engine_get_eq_preset_name(&a->vlc, idx, nm, 64);
        app_show_osd(a, L"Equalizer: %s", nm);
        return;
    }
    if (cmd >= CMD_AUDIO_BASE && cmd < (UINT)(CMD_AUDIO_BASE + a->menu_audio_count)) {
        int idx = (int)(cmd - CMD_AUDIO_BASE);
        vlc_engine_set_audio_track(&a->vlc, a->menu_audio[idx].id);
        app_show_osd(a, L"Audio: %s", a->menu_audio[idx].name);
        return;
    }
    if (cmd >= CMD_SUB_BASE && cmd < (UINT)(CMD_SUB_BASE + a->menu_sub_count)) {
        int idx = (int)(cmd - CMD_SUB_BASE);
        vlc_engine_set_subtitle_track(&a->vlc, a->menu_subs[idx].id);
        app_show_osd(a, L"Subtitles: %s", a->menu_subs[idx].name);
        return;
    }

    switch (cmd) {
        case CMD_PLAY_PAUSE:    app_toggle_play_pause(a); break;
        case CMD_FULLSCREEN:    app_toggle_fullscreen(a); break;
        case CMD_OPEN_FILE:     app_open_files_dialog(a, false); break;
        case CMD_OPEN_FOLDER:   app_open_folder_dialog(a, false); break;
        case CMD_OPEN_STREAM:   app_open_stream_dialog(a, false); break;
        case CMD_LOAD_SUBTITLE: app_open_subtitle_dialog(a); break;
        case CMD_SNAPSHOT: {
            wchar_t saved[SAISEI_MAX_PATH];
            if (vlc_engine_take_snapshot(&a->vlc, saved, SAISEI_MAX_PATH)) {
                const wchar_t *nm = wcsrchr(saved, L'\\');
                app_show_osd(a, L"Snapshot saved: %s", nm ? nm + 1 : saved);
            } else {
                app_show_osd(a, L"No video playing");
            }
            break;
        }
        case CMD_MEDIA_INFO: dialog_show_media_info(a->hwnd, &a->vlc); break;
        case CMD_SHORTCUTS:  dialog_show_shortcuts(a->hwnd); break;
        case CMD_SET_DEFAULT: {
            bool adm = file_assoc_is_admin();
            if (file_assoc_register(NULL, adm)) {
                file_assoc_open_default_apps(adm);
                app_show_osd(a, L"Registered! Pick Saisei for .mp4 in Settings");
            }
            break;
        }
        case CMD_BD_MICA:     a->cfg.backdrop_mode = BACKDROP_MICA;     app_apply_theme(a); app_show_osd(a, L"Backdrop: Mica"); break;
        case CMD_BD_MICA_ALT: a->cfg.backdrop_mode = BACKDROP_MICA_ALT; app_apply_theme(a); app_show_osd(a, L"Backdrop: Mica Alt"); break;
        case CMD_BD_ACRYLIC:  a->cfg.backdrop_mode = BACKDROP_ACRYLIC;  app_apply_theme(a); app_show_osd(a, L"Backdrop: Acrylic"); break;
        case CMD_BD_SOLID:    a->cfg.backdrop_mode = BACKDROP_SOLID;    app_apply_theme(a); app_show_osd(a, L"Backdrop: Solid"); break;
        case CMD_TH_SYSTEM:   a->cfg.theme_mode = THEME_SYSTEM;         app_apply_theme(a); app_show_osd(a, L"Theme: Match Windows"); break;
        case CMD_TH_DARK:     a->cfg.theme_mode = THEME_DARK;           app_apply_theme(a); app_show_osd(a, L"Theme: Dark"); break;
        case CMD_TH_LIGHT:    a->cfg.theme_mode = THEME_LIGHT;          app_apply_theme(a); app_show_osd(a, L"Theme: Light"); break;
    }
}

/* ========================== Main Window Procedure ========================== */

static LRESULT CALLBACK main_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    SaiseiApp *a = &g_app;

    switch (msg) {
        case WM_NCACTIVATE:
            /* Prevent Windows from repainting the classic non-client caption bar on focus change */
            return TRUE;

        case WM_NCPAINT:
            return 0;

        case WM_NCCALCSIZE:
            if (wp) {
                if (IsZoomed(hwnd) && !a->is_fullscreen) {
                    NCCALCSIZE_PARAMS *np = (NCCALCSIZE_PARAMS *)lp;
                    int pad = GetSystemMetrics(SM_CXPADDEDBORDER);
                    int bx = GetSystemMetrics(SM_CXFRAME) + pad;
                    int by = GetSystemMetrics(SM_CYFRAME) + pad;
                    np->rgrc[0].left += bx;
                    np->rgrc[0].right -= bx;
                    np->rgrc[0].top += by;
                    np->rgrc[0].bottom -= by;
                }
                return 0;
            }
            break;

        case WM_NCHITTEST: {
            if (a->is_fullscreen) return HTCLIENT;
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            int bw = 6;
            if (!IsZoomed(hwnd)) {
                bool l = pt.x < bw, r = pt.x >= a->width - bw;
                bool t = pt.y < bw, b = pt.y >= a->height - bw;
                if (t && l) return HTTOPLEFT;
                if (t && r) return HTTOPRIGHT;
                if (b && l) return HTBOTTOMLEFT;
                if (b && r) return HTBOTTOMRIGHT;
                if (l) return HTLEFT;
                if (r) return HTRIGHT;
                if (t) return HTTOP;
                if (b) return HTBOTTOM;
            }
            if (pt.y < 40 && app_hit_test(a, pt) == HIT_NONE) {
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO *mm = (MINMAXINFO *)lp;
            mm->ptMinTrackSize.x = 540;
            mm->ptMinTrackSize.y = 350;
            return 0;
        }

        case WM_SIZE:
            a->width = LOWORD(lp);
            a->height = HIWORD(lp);
            if (!a->is_fullscreen) {
                win11_set_corners(hwnd, !IsZoomed(hwnd));
            }
            app_recompute_layout(a);
            osd_reposition(&a->osd);
            if (a->is_fullscreen) fshud_reposition(&a->fshud);
            app_redraw(a);
            return 0;

        case WM_MOVE:
            osd_reposition(&a->osd);
            if (a->is_fullscreen) fshud_reposition(&a->fshud);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (a->width > 0 && a->height > 0) {
                ensure_backbuffer(a, hdc, a->width, a->height);
                if (a->mem_dc && a->mem_bmp) {
                    GpGraphics *g = NULL;
                    if (GdipCreateFromHDC(a->mem_dc, &g) == 0 && g) {
                        GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
                        GdipSetTextRenderingHint(g, TextRenderingHintAntiAliasGridFit);
                        GdipSetPixelOffsetMode(g, PixelOffsetModeHighQuality);
                        app_paint(a, g);
                        GdipDeleteGraphics(g);
                    }
                    BitBlt(hdc, 0, 0, a->width, a->height, a->mem_dc, 0, 0, SRCCOPY);
                }
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (!a->tracking_mouse) {
                a->tracking_mouse = true;
                TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
            }
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};

            if (a->is_fullscreen) {
                if (a->cursor_hidden) { ShowCursor(TRUE); a->cursor_hidden = false; }
                fshud_update_state(&a->fshud, a->vlc.current_title, a->is_playing, a->pos_ms, a->dur_ms, a->vlc.volume, a->vlc.muted);
                fshud_show(&a->fshud);
                SetTimer(hwnd, TIMER_FS_IDLE, 2600, NULL);
                return 0;
            }

            if (a->dragging_seek) {
                a->scrub_ratio = slider_ratio_from_x(a->L.seek_rc, pt.x);
                a->seek_hover_ratio = a->scrub_ratio;
                if (a->dur_ms > 0) {
                    wchar_t t[32];
                    saisei_format_duration((int64_t)(a->scrub_ratio * (double)a->dur_ms), t, 32);
                    POINT scr = {pt.x, a->L.seek_rc.top};
                    ClientToScreen(hwnd, &scr);
                    timetip_show(&a->tip, scr.x, scr.y, t);
                }
                app_redraw(a);
                return 0;
            }
            if (a->dragging_vol) {
                float r = slider_ratio_from_x(a->L.vol_rc, pt.x);
                app_set_volume(a, (int)(r * 150.0f + 0.5f));
                return 0;
            }

            int h = app_hit_test(a, pt);
            bool seek_hov = (h == HIT_SEEK);
            if (seek_hov) {
                a->seek_hover_ratio = slider_ratio_from_x(a->L.seek_rc, pt.x);
                if (a->dur_ms > 0) {
                    wchar_t t[32];
                    saisei_format_duration((int64_t)(a->seek_hover_ratio * (double)a->dur_ms), t, 32);
                    POINT scr = {pt.x, a->L.seek_rc.top};
                    ClientToScreen(hwnd, &scr);
                    timetip_show(&a->tip, scr.x, scr.y, t);
                }
            } else {
                timetip_hide(&a->tip);
            }

            if (h != a->hover_id || seek_hov != a->seek_hovered || seek_hov) {
                a->hover_id = h;
                a->seek_hovered = seek_hov;
                app_redraw(a);
            }
            SetCursor(LoadCursorW(NULL, (h != HIT_NONE && h != HIT_VIDEO_STAGE) ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_MOUSELEAVE:
            a->tracking_mouse = false;
            a->hover_id = HIT_NONE;
            a->seek_hovered = false;
            timetip_hide(&a->tip);
            app_redraw(a);
            return 0;

        case WM_LBUTTONDOWN: {
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            int h = app_hit_test(a, pt);
            a->pressed_id = h;

            if (h == HIT_SEEK) {
                a->dragging_seek = true;
                a->scrub_ratio = slider_ratio_from_x(a->L.seek_rc, pt.x);
                SetCapture(hwnd);
                app_redraw(a);
                return 0;
            }
            if (h == HIT_VOLUME) {
                a->dragging_vol = true;
                SetCapture(hwnd);
                float r = slider_ratio_from_x(a->L.vol_rc, pt.x);
                app_set_volume(a, (int)(r * 150.0f + 0.5f));
                return 0;
            }
            if (h == HIT_VIDEO_STAGE) {
                SetTimer(hwnd, TIMER_SINGLECLICK, 210, NULL);
                return 0;
            }
            app_redraw(a);
            return 0;
        }

        case WM_LBUTTONUP: {
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (a->dragging_seek) {
                a->dragging_seek = false;
                ReleaseCapture();
                float r = slider_ratio_from_x(a->L.seek_rc, pt.x);
                vlc_engine_seek_ratio(&a->vlc, r);
                timetip_hide(&a->tip);
                app_redraw(a);
                return 0;
            }
            if (a->dragging_vol) {
                a->dragging_vol = false;
                ReleaseCapture();
                return 0;
            }

            int h = app_hit_test(a, pt);
            int pressed = a->pressed_id;
            a->pressed_id = HIT_NONE;

            if (h == pressed && h != HIT_NONE && h != HIT_VIDEO_STAGE) {
                switch (h) {
                    case HIT_TB_LOGO:
                    case HIT_TB_OPEN:
                    case HIT_CARD_FILE:   app_open_files_dialog(a, false); break;
                    case HIT_CARD_FOLDER: app_open_folder_dialog(a, false); break;
                    case HIT_TB_STREAM:
                    case HIT_CARD_STREAM: app_open_stream_dialog(a, false); break;
                    case HIT_TB_PIN:      app_set_always_on_top(a, !a->always_on_top); break;
                    case HIT_TB_THEME:
                        a->cfg.theme_mode = a->pal.is_dark ? THEME_LIGHT : THEME_DARK;
                        app_apply_theme(a);
                        app_show_osd(a, a->pal.is_dark ? L"Theme: Dark" : L"Theme: Light");
                        break;
                    case HIT_TB_MIN:      ShowWindow(hwnd, SW_MINIMIZE); break;
                    case HIT_TB_MAX:      ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE); break;
                    case HIT_TB_CLOSE:    PostMessageW(hwnd, WM_CLOSE, 0, 0); break;

                    case HIT_DURATION_BTN:
                        a->cfg.show_remaining = !a->cfg.show_remaining;
                        break;
                    case HIT_MUTE:       app_toggle_mute(a); break;
                    case HIT_SHUFFLE:
                        a->pl.shuffle = !a->pl.shuffle;
                        a->cfg.shuffle = a->pl.shuffle;
                        app_show_osd(a, a->pl.shuffle ? L"Shuffle On" : L"Shuffle Off");
                        break;
                    case HIT_PREV:       app_play_prev(a); break;
                    case HIT_SKIP_BACK: {
                        int64_t ms = vlc_engine_skip_seconds(&a->vlc, -10);
                        wchar_t t[32]; saisei_format_duration(ms, t, 32);
                        app_show_osd(a, L"Seek -10s  •  %s", t);
                        break;
                    }
                    case HIT_PLAY_PAUSE: app_toggle_play_pause(a); break;
                    case HIT_SKIP_FWD: {
                        int64_t ms = vlc_engine_skip_seconds(&a->vlc, 10);
                        wchar_t t[32]; saisei_format_duration(ms, t, 32);
                        app_show_osd(a, L"Seek +10s  •  %s", t);
                        break;
                    }
                    case HIT_NEXT:       app_play_next(a, false); break;
                    case HIT_REPEAT:
                        a->pl.repeat_mode = (SaiseiRepeatMode)(((int)a->pl.repeat_mode + 1) % 3);
                        a->cfg.repeat_mode = a->pl.repeat_mode;
                        app_show_osd(a, a->pl.repeat_mode == REPEAT_ALL ? L"Repeat All"
                                      : (a->pl.repeat_mode == REPEAT_ONE ? L"Repeat One" : L"Repeat Off"));
                        break;
                    case HIT_SPEED:      show_speed_menu(a); break;
                    case HIT_SUBTITLES:  show_subtitles_menu(a); break;
                    case HIT_AUDIO:      show_audio_menu(a); break;
                    case HIT_PLAYLIST:
                        a->cfg.drawer_visible = !a->cfg.drawer_visible;
                        app_recompute_layout(a);
                        break;
                    case HIT_MINI:       app_toggle_mini_player(a); break;
                    case HIT_MORE:       popup_menu_at_rect(a, build_tools_menu(a, false), a->L.more_rc); break;
                    case HIT_FULLSCREEN: app_toggle_fullscreen(a); break;

                    case HIT_DRW_ADD:    app_open_files_dialog(a, true); break;
                    case HIT_DRW_FOLDER: app_open_folder_dialog(a, true); break;
                    case HIT_DRW_STREAM: app_open_stream_dialog(a, true); break;
                    case HIT_DRW_CLEAR:
                        playlist_clear(&a->pl);
                        vlc_engine_stop(&a->vlc);
                        SetWindowTextW(hwnd, SAISEI_APP_NAME);
                        app_recompute_layout(a);
                        break;
                }
            }
            app_redraw(a);
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            int h = app_hit_test(a, pt);
            if (h == HIT_VIDEO_STAGE) {
                KillTimer(hwnd, TIMER_SINGLECLICK);
                app_toggle_fullscreen(a);
                return 0;
            }
            if (h >= HIT_DRAWER_ITEM_BASE) {
                app_play_index(a, h - HIT_DRAWER_ITEM_BASE);
                return 0;
            }
            break;
        }

        case WM_RBUTTONUP: {
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            int h = app_hit_test(a, pt);
            if (h == HIT_VIDEO_STAGE || a->is_fullscreen) {
                POINT scr = pt;
                ClientToScreen(hwnd, &scr);
                HMENU m = build_tools_menu(a, true);
                SetForegroundWindow(hwnd);
                TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, scr.x, scr.y, 0, hwnd, NULL);
                DestroyMenu(m);
                return 0;
            }
            break;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            if (!a->is_fullscreen && a->cfg.drawer_visible && PtInRect(&a->L.drawer_list_rc, pt)) {
                int max_scroll = a->pl.count * 38 - (a->L.drawer_list_rc.bottom - a->L.drawer_list_rc.top);
                if (max_scroll < 0) max_scroll = 0;
                a->drawer_scroll -= (delta > 0 ? 48 : -48);
                if (a->drawer_scroll < 0) a->drawer_scroll = 0;
                if (a->drawer_scroll > max_scroll) a->drawer_scroll = max_scroll;
                app_redraw(a);
            } else {
                app_set_volume(a, a->vlc.volume + (delta > 0 ? 5 : -5));
            }
            return 0;
        }

        case WM_COMMAND:
            handle_menu_command(a, LOWORD(wp));
            return 0;

        case WM_KEYDOWN: {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

            if (ctrl) {
                switch (wp) {
                    case 'O': app_open_files_dialog(a, false); return 0;
                    case 'N': app_open_stream_dialog(a, false); return 0;
                    case 'L':
                        if (!a->is_fullscreen) {
                            a->cfg.drawer_visible = !a->cfg.drawer_visible;
                            app_recompute_layout(a);
                            app_redraw(a);
                        }
                        return 0;
                    case 'I': dialog_show_media_info(hwnd, &a->vlc); return 0;
                    case 'T': app_set_always_on_top(a, !a->always_on_top); return 0;
                }
            }

            switch (wp) {
                case VK_SPACE:  app_toggle_play_pause(a); return 0;
                case 'F':
                case VK_F11:    app_toggle_fullscreen(a); return 0;
                case VK_ESCAPE: if (a->is_fullscreen) app_toggle_fullscreen(a); return 0;
                case VK_LEFT: {
                    int d = shift ? -30 : -5;
                    int64_t ms = vlc_engine_skip_seconds(&a->vlc, d);
                    wchar_t t[32]; saisei_format_duration(ms, t, 32);
                    app_show_osd(a, L"Seek %ds  •  %s", d, t);
                    return 0;
                }
                case VK_RIGHT: {
                    int d = shift ? 30 : 5;
                    int64_t ms = vlc_engine_skip_seconds(&a->vlc, d);
                    wchar_t t[32]; saisei_format_duration(ms, t, 32);
                    app_show_osd(a, L"Seek +%ds  •  %s", d, t);
                    return 0;
                }
                case 'J': {
                    int64_t ms = vlc_engine_skip_seconds(&a->vlc, -10);
                    wchar_t t[32]; saisei_format_duration(ms, t, 32);
                    app_show_osd(a, L"Seek -10s  •  %s", t);
                    return 0;
                }
                case 'L': {
                    int64_t ms = vlc_engine_skip_seconds(&a->vlc, 10);
                    wchar_t t[32]; saisei_format_duration(ms, t, 32);
                    app_show_osd(a, L"Seek +10s  •  %s", t);
                    return 0;
                }
                case VK_UP:     app_set_volume(a, a->vlc.volume + 5); return 0;
                case VK_DOWN:   app_set_volume(a, a->vlc.volume - 5); return 0;
                case 'M':       app_toggle_mute(a); return 0;
                case VK_OEM_4:  app_step_rate(a, -1); return 0; /* [ */
                case VK_OEM_6:  app_step_rate(a, 1);  return 0; /* ] */
                case VK_BACK:   app_set_rate(a, 1.0f); return 0;
                case 'N':       app_play_next(a, false); return 0;
                case 'P':       app_play_prev(a); return 0;
                case 'A': {
                    int nxt = (a->vlc.aspect_idx + 1) % SAISEI_ASPECT_COUNT;
                    vlc_engine_set_aspect(&a->vlc, nxt);
                    app_show_osd(a, L"Aspect Ratio: %s", SAISEI_ASPECT_LABELS[nxt]);
                    return 0;
                }
                case 'V': {
                    int cur = -1;
                    int cnt = vlc_engine_get_subtitle_tracks(&a->vlc, a->menu_subs, 32, &cur);
                    if (cnt > 0) {
                        int nxt = 0;
                        for (int i = 0; i < cnt; ++i) if (a->menu_subs[i].id == cur) { nxt = (i + 1) % cnt; break; }
                        vlc_engine_set_subtitle_track(&a->vlc, a->menu_subs[nxt].id);
                        app_show_osd(a, L"Subtitles: %s", a->menu_subs[nxt].name);
                    }
                    return 0;
                }
                case 'B': {
                    int cur = -1;
                    int cnt = vlc_engine_get_audio_tracks(&a->vlc, a->menu_audio, 32, &cur);
                    if (cnt > 1) {
                        int nxt = 0;
                        for (int i = 0; i < cnt; ++i) if (a->menu_audio[i].id == cur) { nxt = (i + 1) % cnt; break; }
                        vlc_engine_set_audio_track(&a->vlc, a->menu_audio[nxt].id);
                        app_show_osd(a, L"Audio: %s", a->menu_audio[nxt].name);
                    }
                    return 0;
                }
                case 'S':
                    if (shift) { handle_menu_command(a, CMD_SNAPSHOT); return 0; }
                    break;
            }
            break;
        }

        case WM_DROPFILES: {
            HDROP drop = (HDROP)wp;
            UINT count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
            if (count > 0) {
                UINT n = count > 256 ? 256 : count;
                wchar_t *allocs[256];
                const wchar_t *ptrs[256];
                UINT got = 0;
                for (UINT i = 0; i < n; ++i) {
                    wchar_t *buf = (wchar_t *)malloc(SAISEI_MAX_PATH * sizeof(wchar_t));
                    if (!buf) break;
                    if (DragQueryFileW(drop, i, buf, SAISEI_MAX_PATH) > 0) {
                        allocs[got] = buf;
                        ptrs[got] = buf;
                        got++;
                    } else {
                        free(buf);
                    }
                }
                if (got > 0) app_open_targets(a, ptrs, (int)got, true);
                for (UINT i = 0; i < got; ++i) free(allocs[i]);
            }
            DragFinish(drop);
            return 0;
        }

        case WM_COPYDATA: {
            COPYDATASTRUCT *cds = (COPYDATASTRUCT *)lp;
            if (cds && cds->dwData == SAISEI_IPC_MAGIC && cds->lpData && cds->cbData > 0) {
                const wchar_t *path = (const wchar_t *)cds->lpData;
                const wchar_t *arr[1] = {path};
                app_open_targets(a, arr, 1, true);
                if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
                return TRUE;
            }
            break;
        }

        case WM_TIMER:
            if (wp == TIMER_SINGLECLICK) {
                KillTimer(hwnd, TIMER_SINGLECLICK);
                app_toggle_play_pause(a);
                return 0;
            }
            if (wp == TIMER_HWND_GUARD) {
                if (a->video_hwnd && IsWindowVisible(a->video_hwnd)) {
                    win11_disable_child_hwnds_input(a->video_hwnd);
                }
                return 0;
            }
            if (wp == TIMER_FS_IDLE) {
                if (a->is_fullscreen) {
                    if (a->fshud.pointer_inside || a->fshud.dragging_seek || a->fshud.dragging_vol) {
                        SetTimer(hwnd, TIMER_FS_IDLE, 2000, NULL);
                    } else {
                        KillTimer(hwnd, TIMER_FS_IDLE);
                        fshud_hide(&a->fshud);
                        if (!a->cursor_hidden) { ShowCursor(FALSE); a->cursor_hidden = true; }
                    }
                }
                return 0;
            }
            if (wp == TIMER_POLL_VLC && a->vlc.has_media) {
                bool playing = vlc_engine_is_playing(&a->vlc);
                int64_t pos = vlc_engine_get_time(&a->vlc);
                int64_t dur = vlc_engine_get_length(&a->vlc);
                if (playing != a->is_playing || pos != a->pos_ms || dur != a->dur_ms) {
                    a->is_playing = playing;
                    a->pos_ms = pos;
                    a->dur_ms = dur;
                    if (a->is_fullscreen) {
                        fshud_update_state(&a->fshud, a->vlc.current_title, playing, pos, dur, a->vlc.volume, a->vlc.muted);
                    } else {
                        app_redraw(a);
                    }
                }
                return 0;
            }
            break;

        case WM_SAISEI_MEDIA_ENDED:
            app_play_next(a, true);
            return 0;

        case WM_SAISEI_MEDIA_ERROR:
            app_show_osd(a, L"Unable to play: %s", a->vlc.current_title);
            return 0;

        case WM_SETTINGCHANGE:
            if (a->cfg.theme_mode == THEME_SYSTEM) app_apply_theme(a);
            return 0;

        case WM_CLOSE:
            if (!a->is_fullscreen && !IsZoomed(hwnd) && !a->is_mini) {
                RECT rc;
                GetWindowRect(hwnd, &rc);
                a->cfg.window_w = rc.right - rc.left;
                a->cfg.window_h = rc.bottom - rc.top;
            }
            settings_save(&a->cfg);
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_POLL_VLC);
            KillTimer(hwnd, TIMER_HWND_GUARD);
            KillTimer(hwnd, TIMER_FS_IDLE);
            osd_destroy(&a->osd);
            timetip_destroy(&a->tip);
            fshud_destroy(&a->fshud);
            vlc_engine_destroy(&a->vlc);
            playlist_free(&a->pl);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ========================== Entry Point ========================== */

static void normalize_arg(const wchar_t *in, wchar_t *out, size_t out_len) {
    if (_wcsnicmp(in, L"file:///", 8) == 0) {
        const wchar_t *p = in + 8;
        size_t o = 0;
        while (*p && o + 1 < out_len) {
            if (*p == L'/' ) { out[o++] = L'\\'; p++; }
            else if (*p == L'%' && p[1] && p[2]) {
                wchar_t hex[3] = {p[1], p[2], 0};
                out[o++] = (wchar_t)wcstoul(hex, NULL, 16);
                p += 3;
            } else {
                out[o++] = *p++;
            }
        }
        out[o] = L'\0';
    } else {
        wcsncpy_s(out, out_len, in, _TRUNCATE);
    }
}

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE hprev, LPWSTR cmdline, int show) {
    (void)hprev; (void)cmdline;
    srand((unsigned)time(NULL));
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    SetCurrentProcessExplicitAppUserModelID(SAISEI_APP_USER_MODEL);

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    bool flag_register = false, flag_unregister = false, flag_no_settings = false, flag_new_window = false;
    wchar_t initial_files[64][SAISEI_MAX_PATH];
    const wchar_t *initial_ptrs[64];
    int initial_count = 0;

    for (int i = 1; i < argc; ++i) {
        if (_wcsicmp(argv[i], L"--register") == 0) flag_register = true;
        else if (_wcsicmp(argv[i], L"--unregister") == 0) flag_unregister = true;
        else if (_wcsicmp(argv[i], L"--no-settings") == 0) flag_no_settings = true;
        else if (_wcsicmp(argv[i], L"--new-window") == 0) flag_new_window = true;
        else if (argv[i][0] != L'-' && initial_count < 64) {
            normalize_arg(argv[i], initial_files[initial_count], SAISEI_MAX_PATH);
            initial_ptrs[initial_count] = initial_files[initial_count];
            initial_count++;
        }
    }
    if (argv) LocalFree(argv);

    if (flag_register) {
        bool adm = file_assoc_is_admin();
        bool ok = file_assoc_register(NULL, adm);
        if (ok && !flag_no_settings) file_assoc_open_default_apps(adm);
        CoUninitialize();
        return ok ? 0 : 1;
    }
    if (flag_unregister) {
        bool ok = file_assoc_unregister(file_assoc_is_admin());
        CoUninitialize();
        return ok ? 0 : 1;
    }

    /* Native Win32 WM_COPYDATA single-instance handoff (<1ms) */
    if (!flag_new_window && initial_count > 0) {
        HWND existing = FindWindowW(SAISEI_WND_CLASS, NULL);
        if (existing) {
            COPYDATASTRUCT cds;
            cds.dwData = SAISEI_IPC_MAGIC;
            cds.cbData = (DWORD)((wcslen(initial_files[0]) + 1) * sizeof(wchar_t));
            cds.lpData = initial_files[0];
            SendMessageW(existing, WM_COPYDATA, 0, (LPARAM)&cds);
            CoUninitialize();
            return 0;
        }
    }

    /* Start GDI+ */
    ULONG_PTR gdip_token = 0;
    GdiplusStartupInputC gsi = {1, NULL, FALSE, FALSE};
    GdiplusStartup(&gdip_token, &gsi, NULL);

    ZeroMemory(&g_app, sizeof(g_app));
    g_app.hinst = hinst;
    settings_load(&g_app.cfg);
    playlist_init(&g_app.pl);
    g_app.pl.repeat_mode = g_app.cfg.repeat_mode;
    g_app.pl.shuffle = g_app.cfg.shuffle;

    /* Cache Fluent fonts */
    if (GdipCreateFontFamilyFromName(L"Segoe UI Variable Text", NULL, &g_app.font_fam) != 0 || !g_app.font_fam) {
        GdipCreateFontFamilyFromName(L"Segoe UI", NULL, &g_app.font_fam);
    }
    if (g_app.font_fam) {
        GdipCreateFont(g_app.font_fam, 13.0f, FontStyleBold,    UnitPixel, &g_app.f_title);
        GdipCreateFont(g_app.font_fam, 12.5f, FontStyleRegular, UnitPixel, &g_app.f_sub);
        GdipCreateFont(g_app.font_fam, 26.0f, FontStyleBold,    UnitPixel, &g_app.f_hero);
        GdipCreateFont(g_app.font_fam, 13.5f, FontStyleBold,    UnitPixel, &g_app.f_card_title);
        GdipCreateFont(g_app.font_fam, 11.5f, FontStyleRegular, UnitPixel, &g_app.f_small);
        GdipCreateFont(g_app.font_fam, 12.0f, FontStyleBold,    UnitPixel, &g_app.f_pill);
    }

    WNDCLASSEXW wc = {sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = main_wnd_proc;
    wc.hInstance = hinst;
    wc.hIcon = LoadIconW(hinst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = SAISEI_WND_CLASS;
    RegisterClassExW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int wx = (sw - g_app.cfg.window_w) / 2;
    int wy = (sh - g_app.cfg.window_h) / 2;
    if (wx < 40) wx = 40;
    if (wy < 40) wy = 40;

    g_app.hwnd = CreateWindowExW(
        WS_EX_APPWINDOW,
        SAISEI_WND_CLASS, SAISEI_APP_NAME,
        (WS_OVERLAPPEDWINDOW & ~WS_CAPTION) | WS_CLIPCHILDREN,
        wx, wy, g_app.cfg.window_w, g_app.cfg.window_h,
        NULL, NULL, hinst, NULL);
    if (!g_app.hwnd) return 1;

    /* Native child HWND for hardware-accelerated Direct3D11 libVLC output */
    WNDCLASSEXW vwc = {sizeof(vwc)};
    vwc.lpfnWndProc = DefWindowProcW;
    vwc.hInstance = hinst;
    vwc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    vwc.lpszClassName = L"SaiseiVideoSurfaceClass";
    RegisterClassExW(&vwc);

    g_app.video_hwnd = CreateWindowExW(
        0, L"SaiseiVideoSurfaceClass", L"",
        WS_CHILD | WS_DISABLED,
        0, 0, 100, 100, g_app.hwnd, NULL, hinst, NULL);

    if (!vlc_engine_init(&g_app.vlc, g_app.hwnd, WM_SAISEI_MEDIA_ENDED, WM_SAISEI_MEDIA_ERROR, g_app.cfg.hw_decode)) {
        MessageBoxW(g_app.hwnd,
                    L"Could not load libvlc.dll.\n\nEnsure the libvlc\\ folder is located next to Saisei.exe.",
                    L"Saisei — libVLC Not Found", MB_OK | MB_ICONERROR);
        DestroyWindow(g_app.hwnd);
        GdiplusShutdown(gdip_token);
        CoUninitialize();
        return 1;
    }

    vlc_engine_set_hwnd(&g_app.vlc, g_app.video_hwnd);
    vlc_engine_set_volume(&g_app.vlc, g_app.cfg.volume);
    vlc_engine_set_mute(&g_app.vlc, g_app.cfg.muted);
    vlc_engine_set_rate(&g_app.vlc, g_app.cfg.rate);

    osd_create(&g_app.osd, hinst, g_app.hwnd);
    timetip_create(&g_app.tip, hinst, g_app.hwnd);
    fshud_create(&g_app.fshud, hinst, g_app.hwnd, on_hud_action, &g_app);

    DragAcceptFiles(g_app.hwnd, TRUE);
    app_apply_theme(&g_app);
    /* Force Windows to immediately recalculate non-client area (removes OS title bar completely) */
    SetWindowPos(g_app.hwnd, NULL, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
    SetTimer(g_app.hwnd, TIMER_POLL_VLC, 120, NULL);
    SetTimer(g_app.hwnd, TIMER_HWND_GUARD, 400, NULL);

    ShowWindow(g_app.hwnd, show);
    UpdateWindow(g_app.hwnd);

    if (initial_count > 0) {
        app_open_targets(&g_app, initial_ptrs, initial_count, true);
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_app.mem_bmp) DeleteObject(g_app.mem_bmp);
    if (g_app.mem_dc) DeleteDC(g_app.mem_dc);
    if (g_app.f_title) GdipDeleteFont(g_app.f_title);
    if (g_app.f_sub) GdipDeleteFont(g_app.f_sub);
    if (g_app.f_hero) GdipDeleteFont(g_app.f_hero);
    if (g_app.f_card_title) GdipDeleteFont(g_app.f_card_title);
    if (g_app.f_small) GdipDeleteFont(g_app.f_small);
    if (g_app.f_pill) GdipDeleteFont(g_app.f_pill);
    if (g_app.font_fam) GdipDeleteFontFamily(g_app.font_fam);
    GdiplusShutdown(gdip_token);
    CoUninitialize();
    return (int)msg.wParam;
}
