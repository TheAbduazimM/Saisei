#include "ui_overlays.h"
#include "gdiplus_c.h"
#include "ui_icons.h"
#include <windowsx.h>
#include <stdio.h>

static void present_layered_bitmap(HWND hwnd, int w, int h, BYTE master_alpha,
                                   void (*draw_fn)(GpGraphics *, int, int, void *), void *ctx) {
    if (!hwnd || w <= 0 || h <= 0) return;
    HDC screen_dc = GetDC(NULL);
    HDC mem_dc = CreateCompatibleDC(screen_dc);

    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h; /* top-down 32bpp */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void *bits = NULL;
    HBITMAP dib = CreateDIBSection(mem_dc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (dib) {
        HGDIOBJ old = SelectObject(mem_dc, dib);
        ZeroMemory(bits, (size_t)w * (size_t)h * 4);

        GpGraphics *g = NULL;
        if (GdipCreateFromHDC(mem_dc, &g) == 0 && g) {
            GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
            GdipSetTextRenderingHint(g, TextRenderingHintAntiAliasGridFit);
            GdipSetPixelOffsetMode(g, PixelOffsetModeHighQuality);
            draw_fn(g, w, h, ctx);
            GdipDeleteGraphics(g);
        }

        /* Premultiply RGB by A for UpdateLayeredWindow AC_SRC_ALPHA */
        uint8_t *px = (uint8_t *)bits;
        size_t total = (size_t)w * (size_t)h;
        for (size_t i = 0; i < total; ++i) {
            uint8_t a = px[3];
            if (a < 255) {
                px[0] = (uint8_t)((px[0] * a + 127) / 255);
                px[1] = (uint8_t)((px[1] * a + 127) / 255);
                px[2] = (uint8_t)((px[2] * a + 127) / 255);
            }
            px += 4;
        }

        POINT src = {0, 0};
        SIZE sz = {w, h};
        BLENDFUNCTION bf = {AC_SRC_OVER, 0, master_alpha, AC_SRC_ALPHA};
        UpdateLayeredWindow(hwnd, screen_dc, NULL, &sz, mem_dc, &src, 0, &bf, ULW_ALPHA);

        SelectObject(mem_dc, old);
        DeleteObject(dib);
    }
    DeleteDC(mem_dc);
    ReleaseDC(NULL, screen_dc);
}

static GpFontFamily *create_fluent_family(void) {
    GpFontFamily *fam = NULL;
    if (GdipCreateFontFamilyFromName(L"Segoe UI Variable Text", NULL, &fam) != 0 || !fam) {
        GdipCreateFontFamilyFromName(L"Segoe UI", NULL, &fam);
    }
    return fam;
}

/* ========================== Floating OSD Pill ========================== */

static void draw_osd(GpGraphics *g, int w, int h, void *ctx) {
    SaiseiOSD *osd = (SaiseiOSD *)ctx;
    gdip_fill_round_rect(g, gdip_argb(226, 22, 22, 26), 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 12.0f);
    gdip_draw_round_rect(g, gdip_argb(46, 255, 255, 255), 1.0f, 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 12.0f);

    GpFontFamily *fam = create_fluent_family();
    GpFont *font = NULL;
    GpStringFormat *fmt = NULL;
    GpSolidFill *br = NULL;
    if (fam && GdipCreateFont(fam, 14.0f, FontStyleBold, UnitPixel, &font) == 0 && font) {
        GdipCreateStringFormat(StringFormatFlagsNoWrap, 0, &fmt);
        GdipSetStringFormatAlign(fmt, StringAlignmentCenter);
        GdipSetStringFormatLineAlign(fmt, StringAlignmentCenter);
        GdipCreateSolidFill(gdip_argb(255, 255, 255, 255), &br);
        GpRectF rc = {14.0f, 0.0f, (REAL)w - 28.0f, (REAL)h};
        GdipDrawString(g, osd->text, -1, font, &rc, fmt, (GpBrush *)br);
    }
    if (br) GdipDeleteBrush((GpBrush *)br);
    if (fmt) GdipDeleteStringFormat(fmt);
    if (font) GdipDeleteFont(font);
    if (fam) GdipDeleteFontFamily(fam);
}

static LRESULT CALLBACK osd_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    SaiseiOSD *osd = (SaiseiOSD *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_TIMER && osd) {
        if (wp == 1) {
            KillTimer(hwnd, 1);
            osd->fading = true;
            SetTimer(hwnd, 2, 16, NULL);
        } else if (wp == 2) {
            if (osd->alpha <= 24) {
                KillTimer(hwnd, 2);
                osd->alpha = 0;
                osd->fading = false;
                ShowWindow(hwnd, SW_HIDE);
            } else {
                osd->alpha = (BYTE)(osd->alpha - 24);
                RECT rc;
                GetWindowRect(hwnd, &rc);
                present_layered_bitmap(hwnd, rc.right - rc.left, rc.bottom - rc.top, osd->alpha, draw_osd, osd);
            }
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool osd_create(SaiseiOSD *osd, HINSTANCE hinst, HWND owner) {
    ZeroMemory(osd, sizeof(*osd));
    osd->owner = owner;

    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = osd_wnd_proc;
        wc.hInstance = hinst;
        wc.lpszClassName = L"SaiseiOsdClass";
        RegisterClassExW(&wc);
        reg = true;
    }

    osd->hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        L"SaiseiOsdClass", L"", WS_POPUP,
        0, 0, 220, 42, owner, NULL, hinst, NULL);
    if (!osd->hwnd) return false;
    SetWindowLongPtrW(osd->hwnd, GWLP_USERDATA, (LONG_PTR)osd);
    return true;
}

void osd_destroy(SaiseiOSD *osd) {
    if (osd && osd->hwnd) {
        DestroyWindow(osd->hwnd);
        osd->hwnd = NULL;
    }
}

void osd_reposition(SaiseiOSD *osd) {
    if (!osd || !osd->hwnd || !osd->owner || !IsWindowVisible(osd->hwnd)) return;
    RECT orc, crc;
    GetWindowRect(osd->owner, &orc);
    GetWindowRect(osd->hwnd, &crc);
    int w = crc.right - crc.left;
    int h = crc.bottom - crc.top;
    int x = orc.left + ((orc.right - orc.left) - w) / 2;
    int y = orc.top + 66;
    SetWindowPos(osd->hwnd, HWND_TOP, x, y, w, h, SWP_NOACTIVATE);
}

void osd_show(SaiseiOSD *osd, const wchar_t *text, UINT hold_ms) {
    if (!osd || !osd->hwnd || !osd->owner || !IsWindowVisible(osd->owner) || !text) return;
    wcsncpy_s(osd->text, 256, text, _TRUNCATE);

    /* Measure text width cleanly */
    int len = (int)wcslen(osd->text);
    int w = 44 + len * 8;
    if (w < 120) w = 120;
    if (w > 520) w = 520;
    int h = 42;

    RECT orc;
    GetWindowRect(osd->owner, &orc);
    int x = orc.left + ((orc.right - orc.left) - w) / 2;
    int y = orc.top + 66;

    KillTimer(osd->hwnd, 1);
    KillTimer(osd->hwnd, 2);
    osd->alpha = 255;
    osd->fading = false;

    SetWindowPos(osd->hwnd, HWND_TOP, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    present_layered_bitmap(osd->hwnd, w, h, 255, draw_osd, osd);
    SetTimer(osd->hwnd, 1, hold_ms > 200 ? hold_ms : 1200, NULL);
}

/* ========================== Seek Timestamp Tooltip ========================== */

static void draw_timetip(GpGraphics *g, int w, int h, void *ctx) {
    SaiseiTimeTip *tip = (SaiseiTimeTip *)ctx;
    gdip_fill_round_rect(g, gdip_argb(236, 22, 22, 26), 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 6.0f);
    gdip_draw_round_rect(g, gdip_argb(46, 255, 255, 255), 1.0f, 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 6.0f);

    GpFontFamily *fam = create_fluent_family();
    GpFont *font = NULL;
    GpStringFormat *fmt = NULL;
    GpSolidFill *br = NULL;
    if (fam && GdipCreateFont(fam, 11.5f, FontStyleBold, UnitPixel, &font) == 0 && font) {
        GdipCreateStringFormat(StringFormatFlagsNoWrap, 0, &fmt);
        GdipSetStringFormatAlign(fmt, StringAlignmentCenter);
        GdipSetStringFormatLineAlign(fmt, StringAlignmentCenter);
        GdipCreateSolidFill(gdip_argb(255, 255, 255, 255), &br);
        GpRectF rc = {0.0f, 0.0f, (REAL)w, (REAL)h};
        GdipDrawString(g, tip->text, -1, font, &rc, fmt, (GpBrush *)br);
    }
    if (br) GdipDeleteBrush((GpBrush *)br);
    if (fmt) GdipDeleteStringFormat(fmt);
    if (font) GdipDeleteFont(font);
    if (fam) GdipDeleteFontFamily(fam);
}

bool timetip_create(SaiseiTimeTip *tip, HINSTANCE hinst, HWND owner) {
    ZeroMemory(tip, sizeof(*tip));
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = hinst;
        wc.lpszClassName = L"SaiseiTimeTipClass";
        RegisterClassExW(&wc);
        reg = true;
    }
    tip->hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        L"SaiseiTimeTipClass", L"", WS_POPUP,
        0, 0, 68, 26, owner, NULL, hinst, NULL);
    return tip->hwnd != NULL;
}

void timetip_destroy(SaiseiTimeTip *tip) {
    if (tip && tip->hwnd) {
        DestroyWindow(tip->hwnd);
        tip->hwnd = NULL;
    }
}

void timetip_show(SaiseiTimeTip *tip, int screen_x, int screen_y, const wchar_t *text) {
    if (!tip || !tip->hwnd || !text) return;
    wcsncpy_s(tip->text, 32, text, _TRUNCATE);
    int w = (int)wcslen(text) > 5 ? 74 : 58;
    int h = 26;
    SetWindowPos(tip->hwnd, HWND_TOPMOST, screen_x - w / 2, screen_y - h - 8, w, h,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    present_layered_bitmap(tip->hwnd, w, h, 255, draw_timetip, tip);
    tip->visible = true;
}

void timetip_hide(SaiseiTimeTip *tip) {
    if (tip && tip->hwnd && tip->visible) {
        ShowWindow(tip->hwnd, SW_HIDE);
        tip->visible = false;
    }
}

/* ========================== Fullscreen Glass HUD ========================== */

typedef struct HudLayout {
    RECT seek_rc;
    RECT vol_rc;
    RECT btn_prev, btn_back, btn_play, btn_fwd, btn_next;
    RECT btn_mute, btn_exit;
} HudLayout;

static void compute_hud_layout(int w, int h, HudLayout *L) {
    (void)h;
    L->seek_rc = (RECT){76, 14, w - 76, 36};
    int cy = 66;
    int cx = w / 2;
    L->btn_play = (RECT){cx - 21, cy - 21, cx + 21, cy + 21};
    L->btn_back = (RECT){cx - 62, cy - 17, cx - 28, cy + 17};
    L->btn_prev = (RECT){cx - 102, cy - 17, cx - 68, cy + 17};
    L->btn_fwd  = (RECT){cx + 28, cy - 17, cx + 62, cy + 17};
    L->btn_next = (RECT){cx + 68, cy - 17, cx + 102, cy + 17};

    L->btn_exit = (RECT){w - 52, cy - 17, w - 18, cy + 17};
    L->vol_rc   = (RECT){w - 160, cy - 12, w - 64, cy + 12};
    L->btn_mute = (RECT){w - 198, cy - 17, w - 164, cy + 17};
}

static void draw_hud_slider(GpGraphics *g, RECT rc, float ratio, ARGB accent, bool hovered) {
    REAL x = (REAL)rc.left + 8.0f;
    REAL w = (REAL)(rc.right - rc.left) - 16.0f;
    if (w < 4.0f) w = 4.0f;
    REAL cy = (REAL)(rc.top + rc.bottom) * 0.5f;
    REAL th = hovered ? 5.0f : 4.0f;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    REAL fx = x + w * ratio;

    gdip_fill_round_rect(g, gdip_argb(60, 255, 255, 255), x, cy - th * 0.5f, w, th, th * 0.5f);
    if (fx > x) {
        gdip_fill_round_rect(g, accent, x, cy - th * 0.5f, fx - x > th ? fx - x : th, th, th * 0.5f);
    }
    REAL orad = hovered ? 8.0f : 6.5f;
    REAL irad = hovered ? 4.8f : 3.6f;
    GpSolidFill *b1 = NULL, *b2 = NULL;
    GdipCreateSolidFill(gdip_argb(255, 48, 48, 54), &b1);
    GdipCreateSolidFill(accent, &b2);
    if (b1) {
        GdipFillEllipse(g, (GpBrush *)b1, fx - orad, cy - orad, orad * 2.0f, orad * 2.0f);
        GdipDeleteBrush((GpBrush *)b1);
    }
    if (b2) {
        GdipFillEllipse(g, (GpBrush *)b2, fx - irad, cy - irad, irad * 2.0f, irad * 2.0f);
        GdipDeleteBrush((GpBrush *)b2);
    }
}

static void draw_fshud(GpGraphics *g, int w, int h, void *ctx) {
    SaiseiFsHud *hud = (SaiseiFsHud *)ctx;
    HudLayout L;
    compute_hud_layout(w, h, &L);

    gdip_fill_round_rect(g, gdip_argb(226, 20, 20, 24), 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 14.0f);
    gdip_draw_round_rect(g, gdip_argb(42, 255, 255, 255), 1.0f, 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 14.0f);

    float seek_ratio = hud->dur_ms > 0 ? (float)((double)hud->pos_ms / (double)hud->dur_ms) : 0.0f;
    draw_hud_slider(g, L.seek_rc, seek_ratio, hud->accent, hud->dragging_seek || hud->hover_btn == HUD_SEEK);

    float vol_ratio = hud->muted ? 0.0f : (float)hud->volume / 150.0f;
    draw_hud_slider(g, L.vol_rc, vol_ratio, hud->accent, hud->dragging_vol || hud->hover_btn == HUD_VOLUME);

    /* Timestamps & title */
    GpFontFamily *fam = create_fluent_family();
    GpFont *f_time = NULL, *f_title = NULL;
    GpStringFormat *fmt_l = NULL, *fmt_r = NULL;
    GpSolidFill *br_txt = NULL, *br_mut = NULL;

    if (fam) {
        GdipCreateFont(fam, 12.0f, FontStyleRegular, UnitPixel, &f_time);
        GdipCreateFont(fam, 13.0f, FontStyleBold, UnitPixel, &f_title);
        GdipCreateStringFormat(StringFormatFlagsNoWrap, 0, &fmt_l);
        GdipSetStringFormatAlign(fmt_l, StringAlignmentNear);
        GdipSetStringFormatLineAlign(fmt_l, StringAlignmentCenter);
        GdipSetStringFormatTrimming(fmt_l, StringTrimmingEllipsisCharacter);
        GdipCreateStringFormat(StringFormatFlagsNoWrap, 0, &fmt_r);
        GdipSetStringFormatAlign(fmt_r, StringAlignmentFar);
        GdipSetStringFormatLineAlign(fmt_r, StringAlignmentCenter);
        GdipCreateSolidFill(gdip_argb(242, 255, 255, 255), &br_txt);
        GdipCreateSolidFill(gdip_argb(200, 255, 255, 255), &br_mut);

        wchar_t tpos[32], tdur[32];
        saisei_format_duration(hud->pos_ms, tpos, 32);
        saisei_format_duration(hud->dur_ms, tdur, 32);
        GpRectF r_pos = {18.0f, 12.0f, 54.0f, 26.0f};
        GpRectF r_dur = {(REAL)w - 72.0f, 12.0f, 54.0f, 26.0f};
        GpRectF r_tit = {20.0f, 50.0f, (REAL)(L.btn_prev.left - 34), 32.0f};
        GdipDrawString(g, tpos, -1, f_time, &r_pos, fmt_l, (GpBrush *)br_mut);
        GdipDrawString(g, tdur, -1, f_time, &r_dur, fmt_r, (GpBrush *)br_mut);
        if (r_tit.Width > 40.0f) {
            GdipDrawString(g, hud->title, -1, f_title, &r_tit, fmt_l, (GpBrush *)br_txt);
        }
    }
    if (br_txt) GdipDeleteBrush((GpBrush *)br_txt);
    if (br_mut) GdipDeleteBrush((GpBrush *)br_mut);
    if (fmt_l) GdipDeleteStringFormat(fmt_l);
    if (fmt_r) GdipDeleteStringFormat(fmt_r);
    if (f_time) GdipDeleteFont(f_time);
    if (f_title) GdipDeleteFont(f_title);
    if (fam) GdipDeleteFontFamily(fam);

    /* Buttons */
    ARGB white = gdip_argb(255, 245, 245, 247);
    struct { int id; RECT rc; SaiseiIconId ic; } btns[] = {
        {HUD_PREV,      L.btn_prev, ICON_PREV},
        {HUD_SKIP_BACK, L.btn_back, ICON_SKIP_BACK},
        {HUD_SKIP_FWD,  L.btn_fwd,  ICON_SKIP_FWD},
        {HUD_NEXT,      L.btn_next, ICON_NEXT},
        {HUD_MUTE,      L.btn_mute, (hud->muted || hud->volume == 0) ? ICON_VOL_MUTE : (hud->volume < 50 ? ICON_VOL_LOW : ICON_VOL_HIGH)},
        {HUD_EXIT_FS,   L.btn_exit, ICON_FULLSCREEN_EXIT}
    };
    for (int i = 0; i < 6; ++i) {
        RECT r = btns[i].rc;
        if (hud->hover_btn == btns[i].id) {
            gdip_fill_round_rect(g, gdip_argb(34, 255, 255, 255), (REAL)r.left, (REAL)r.top,
                                 (REAL)(r.right - r.left), (REAL)(r.bottom - r.top), 7.0f);
        }
        ui_draw_icon(g, btns[i].ic, (REAL)(r.left + r.right) * 0.5f, (REAL)(r.top + r.bottom) * 0.5f, 16.0f, white, 0);
    }

    /* Primary circular Play/Pause button */
    GpSolidFill *pbr = NULL;
    GdipCreateSolidFill(hud->accent, &pbr);
    if (pbr) {
        GdipFillEllipse(g, (GpBrush *)pbr, (REAL)L.btn_play.left, (REAL)L.btn_play.top, 42.0f, 42.0f);
        GdipDeleteBrush((GpBrush *)pbr);
    }
    ui_draw_icon(g, hud->playing ? ICON_PAUSE : ICON_PLAY,
                 (REAL)(L.btn_play.left + L.btn_play.right) * 0.5f,
                 (REAL)(L.btn_play.top + L.btn_play.bottom) * 0.5f,
                 19.0f, hud->on_accent, 0);
}

static void fshud_render(SaiseiFsHud *hud) {
    if (!hud || !hud->hwnd || !hud->visible) return;
    RECT rc;
    GetWindowRect(hud->hwnd, &rc);
    present_layered_bitmap(hud->hwnd, rc.right - rc.left, rc.bottom - rc.top, 255, draw_fshud, hud);
}

static int fshud_hit(SaiseiFsHud *hud, POINT pt, float *out_ratio) {
    RECT rc;
    GetClientRect(hud->hwnd, &rc);
    HudLayout L;
    compute_hud_layout(rc.right, rc.bottom, &L);
    if (PtInRect(&L.btn_play, pt)) return HUD_PLAY_PAUSE;
    if (PtInRect(&L.btn_prev, pt)) return HUD_PREV;
    if (PtInRect(&L.btn_back, pt)) return HUD_SKIP_BACK;
    if (PtInRect(&L.btn_fwd, pt))  return HUD_SKIP_FWD;
    if (PtInRect(&L.btn_next, pt)) return HUD_NEXT;
    if (PtInRect(&L.btn_mute, pt)) return HUD_MUTE;
    if (PtInRect(&L.btn_exit, pt)) return HUD_EXIT_FS;
    if (PtInRect(&L.seek_rc, pt)) {
        if (out_ratio) {
            float r = (float)(pt.x - (L.seek_rc.left + 8)) / (float)((L.seek_rc.right - L.seek_rc.left) - 16);
            *out_ratio = r < 0.0f ? 0.0f : (r > 1.0f ? 1.0f : r);
        }
        return HUD_SEEK;
    }
    if (PtInRect(&L.vol_rc, pt)) {
        if (out_ratio) {
            float r = (float)(pt.x - (L.vol_rc.left + 8)) / (float)((L.vol_rc.right - L.vol_rc.left) - 16);
            *out_ratio = r < 0.0f ? 0.0f : (r > 1.0f ? 1.0f : r);
        }
        return HUD_VOLUME;
    }
    return HUD_NONE;
}

static LRESULT CALLBACK fshud_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    SaiseiFsHud *hud = (SaiseiFsHud *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!hud) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
        case WM_MOUSEMOVE: {
            if (!hud->pointer_inside) {
                hud->pointer_inside = true;
                TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
            }
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            RECT rc;
            GetClientRect(hwnd, &rc);
            HudLayout L;
            compute_hud_layout(rc.right, rc.bottom, &L);

            if (hud->dragging_seek) {
                float r = (float)(pt.x - (L.seek_rc.left + 8)) / (float)((L.seek_rc.right - L.seek_rc.left) - 16);
                if (r < 0.0f) r = 0.0f;
                if (r > 1.0f) r = 1.0f;
                if (hud->dur_ms > 0) hud->pos_ms = (int64_t)(r * (double)hud->dur_ms);
                fshud_render(hud);
                return 0;
            }
            if (hud->dragging_vol) {
                float r = (float)(pt.x - (L.vol_rc.left + 8)) / (float)((L.vol_rc.right - L.vol_rc.left) - 16);
                if (r < 0.0f) r = 0.0f;
                if (r > 1.0f) r = 1.0f;
                if (hud->cb) hud->cb(HUD_VOLUME, r, hud->cb_ctx);
                return 0;
            }
            int h = fshud_hit(hud, pt, NULL);
            if (h != hud->hover_btn) {
                hud->hover_btn = h;
                fshud_render(hud);
            }
            SetCursor(LoadCursorW(NULL, h != HUD_NONE ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE:
            hud->pointer_inside = false;
            hud->hover_btn = HUD_NONE;
            fshud_render(hud);
            return 0;
        case WM_LBUTTONDOWN: {
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            float r = 0.0f;
            int h = fshud_hit(hud, pt, &r);
            if (h == HUD_SEEK) {
                hud->dragging_seek = true;
                SetCapture(hwnd);
                if (hud->dur_ms > 0) hud->pos_ms = (int64_t)(r * (double)hud->dur_ms);
                fshud_render(hud);
            } else if (h == HUD_VOLUME) {
                hud->dragging_vol = true;
                SetCapture(hwnd);
                if (hud->cb) hud->cb(HUD_VOLUME, r, hud->cb_ctx);
            } else if (h != HUD_NONE && hud->cb) {
                hud->cb((HudAction)h, 0.0f, hud->cb_ctx);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            if (hud->dragging_seek || hud->dragging_vol) {
                POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                RECT rc;
                GetClientRect(hwnd, &rc);
                HudLayout L;
                compute_hud_layout(rc.right, rc.bottom, &L);
                if (hud->dragging_seek) {
                    float r = (float)(pt.x - (L.seek_rc.left + 8)) / (float)((L.seek_rc.right - L.seek_rc.left) - 16);
                    if (r < 0.0f) r = 0.0f;
                    if (r > 1.0f) r = 1.0f;
                    hud->dragging_seek = false;
                    if (hud->cb) hud->cb(HUD_SEEK, r, hud->cb_ctx);
                }
                hud->dragging_vol = false;
                ReleaseCapture();
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool fshud_create(SaiseiFsHud *hud, HINSTANCE hinst, HWND owner, HudCallback cb, void *ctx) {
    ZeroMemory(hud, sizeof(*hud));
    hud->owner = owner;
    hud->cb = cb;
    hud->cb_ctx = ctx;
    hud->accent = gdip_argb(255, 96, 205, 255);
    hud->on_accent = gdip_argb(255, 12, 12, 14);

    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = fshud_wnd_proc;
        wc.hInstance = hinst;
        wc.lpszClassName = L"SaiseiFsHudClass";
        RegisterClassExW(&wc);
        reg = true;
    }

    hud->hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        L"SaiseiFsHudClass", L"", WS_POPUP,
        0, 0, 860, 102, owner, NULL, hinst, NULL);
    if (!hud->hwnd) return false;
    SetWindowLongPtrW(hud->hwnd, GWLP_USERDATA, (LONG_PTR)hud);
    return true;
}

void fshud_destroy(SaiseiFsHud *hud) {
    if (hud && hud->hwnd) {
        DestroyWindow(hud->hwnd);
        hud->hwnd = NULL;
    }
}

void fshud_set_palette(SaiseiFsHud *hud, const SaiseiPalette *pal) {
    if (!hud || !pal) return;
    hud->accent = pal->accent;
    hud->on_accent = pal->on_accent;
    if (hud->visible) fshud_render(hud);
}

void fshud_update_state(SaiseiFsHud *hud, const wchar_t *title, bool playing, int64_t pos_ms, int64_t dur_ms, int volume, bool muted) {
    if (!hud) return;
    wcsncpy_s(hud->title, 128, (title && title[0]) ? title : SAISEI_APP_NAME, _TRUNCATE);
    hud->playing = playing;
    if (!hud->dragging_seek) hud->pos_ms = pos_ms;
    hud->dur_ms = dur_ms;
    hud->volume = volume;
    hud->muted = muted;
    if (hud->visible) fshud_render(hud);
}

void fshud_reposition(SaiseiFsHud *hud) {
    if (!hud || !hud->hwnd || !hud->owner) return;
    RECT orc;
    GetWindowRect(hud->owner, &orc);
    int ow = orc.right - orc.left;
    int w = ow - 96;
    if (w > 960) w = 960;
    if (w < 600) w = 600;
    int h = 102;
    int x = orc.left + (ow - w) / 2;
    int y = orc.bottom - h - 26;
    SetWindowPos(hud->hwnd, HWND_TOP, x, y, w, h, SWP_NOACTIVATE);
}

void fshud_show(SaiseiFsHud *hud) {
    if (!hud || !hud->hwnd) return;
    hud->visible = true;
    fshud_reposition(hud);
    ShowWindow(hud->hwnd, SW_SHOWNOACTIVATE);
    fshud_render(hud);
}

void fshud_hide(SaiseiFsHud *hud) {
    if (!hud || !hud->hwnd) return;
    hud->visible = false;
    ShowWindow(hud->hwnd, SW_HIDE);
}
