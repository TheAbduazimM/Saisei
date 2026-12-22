#include "ui_dialogs.h"
#include "gdiplus_c.h"
#include "win11_dwm.h"
#include <stdio.h>
#include <stdlib.h>

typedef struct StreamDlgState {
    HWND edit;
    wchar_t *out_url;
    size_t out_len;
    bool accepted;
    bool done;
    HFONT font;
    HFONT font_bold;
    HBRUSH bg_brush;
    HBRUSH edit_brush;
    bool is_dark;
    SaiseiPalette pal;
} StreamDlgState;

static void draw_fluent_dlg_button(const DRAWITEMSTRUCT *dis, const SaiseiPalette *pal, bool is_primary) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    bool focused = (dis->itemState & ODS_FOCUS) != 0;

    GpGraphics *g = NULL;
    if (GdipCreateFromHDC(hdc, &g) == 0 && g) {
        GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
        GdipSetTextRenderingHint(g, TextRenderingHintAntiAliasGridFit);

        /* Clear button outer corners with exact dialog background */
        GdipGraphicsClear(g, pal->solid_bg);

        ARGB fill = is_primary
            ? (pressed ? pal->accent_pressed : pal->accent)
            : (pressed ? pal->btn_pressed : pal->card_bg);
        ARGB border = is_primary
            ? (focused ? pal->text_primary : fill)
            : (focused ? pal->accent : pal->border_strong);
        ARGB txt_col = is_primary ? pal->on_accent : pal->text_primary;

        gdip_fill_round_rect(g, fill, 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 6.0f);
        gdip_draw_round_rect(g, border, 1.0f, 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 6.0f);

        wchar_t text[64] = {0};
        GetWindowTextW(dis->hwndItem, text, 64);

        GpFontFamily *fam = NULL;
        if (GdipCreateFontFamilyFromName(L"Segoe UI Variable Text", NULL, &fam) != 0 || !fam) {
            GdipCreateFontFamilyFromName(L"Segoe UI", NULL, &fam);
        }
        GpFont *f = NULL;
        GpStringFormat *fmt = NULL;
        GpSolidFill *br = NULL;
        if (fam && GdipCreateFont(fam, 13.0f, is_primary ? FontStyleBold : FontStyleRegular, UnitPixel, &f) == 0 && f) {
            GdipCreateStringFormat(StringFormatFlagsNoWrap, 0, &fmt);
            GdipSetStringFormatAlign(fmt, StringAlignmentCenter);
            GdipSetStringFormatLineAlign(fmt, StringAlignmentCenter);
            GdipCreateSolidFill(txt_col, &br);
            GpRectF r = {0.0f, 0.0f, (REAL)w, (REAL)h};
            GdipDrawString(g, text, -1, f, &r, fmt, (GpBrush *)br);
        }
        if (br) GdipDeleteBrush((GpBrush *)br);
        if (fmt) GdipDeleteStringFormat(fmt);
        if (f) GdipDeleteFont(f);
        if (fam) GdipDeleteFontFamily(fam);
        GdipDeleteGraphics(g);
    }
}

static LRESULT CALLBACK stream_dlg_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    StreamDlgState *st = (StreamDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_ERASEBKGND:
            if (st) {
                HDC hdc = (HDC)wp;
                RECT rc;
                GetClientRect(hwnd, &rc);
                FillRect(hdc, &rc, st->bg_brush);
                return 1;
            }
            break;

        case WM_PAINT:
            if (st) {
                PAINTSTRUCT ps;
                HDC hdc = BeginPaint(hwnd, &ps);
                RECT rc;
                GetClientRect(hwnd, &rc);
                FillRect(hdc, &rc, st->bg_brush);

                /* Draw crisp Fluent rounded frame around the URL edit control */
                RECT erc;
                GetWindowRect(st->edit, &erc);
                MapWindowPoints(HWND_DESKTOP, hwnd, (LPPOINT)&erc, 2);
                InflateRect(&erc, 6, 5);

                GpGraphics *g = NULL;
                if (GdipCreateFromHDC(hdc, &g) == 0 && g) {
                    GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
                    ARGB box_bg = st->is_dark ? gdip_argb(255, 42, 42, 48) : gdip_argb(255, 255, 255, 255);
                    gdip_fill_round_rect(g, box_bg, (REAL)erc.left, (REAL)erc.top,
                                         (REAL)(erc.right - erc.left), (REAL)(erc.bottom - erc.top), 6.0f);
                    gdip_draw_round_rect(g, st->pal.border_strong, 1.0f, (REAL)erc.left + 0.5f, (REAL)erc.top + 0.5f,
                                         (REAL)(erc.right - erc.left) - 1.0f, (REAL)(erc.bottom - erc.top) - 1.0f, 6.0f);
                    /* Win11 bottom accent focus underline */
                    gdip_fill_round_rect(g, st->pal.accent, (REAL)erc.left + 2.0f, (REAL)erc.bottom - 2.0f,
                                         (REAL)(erc.right - erc.left) - 4.0f, 2.0f, 1.0f);
                    GdipDeleteGraphics(g);
                }
                EndPaint(hwnd, &ps);
                return 0;
            }
            break;

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORDLG:
            if (st) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, st->is_dark ? RGB(230, 230, 236) : RGB(28, 28, 32));
                SetBkColor(hdc, st->is_dark ? RGB(27, 27, 30) : RGB(243, 243, 246));
                return (LRESULT)st->bg_brush;
            }
            break;

        case WM_CTLCOLOREDIT:
            if (st) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, st->is_dark ? RGB(245, 245, 247) : RGB(22, 22, 26));
                SetBkColor(hdc, st->is_dark ? RGB(42, 42, 48) : RGB(255, 255, 255));
                return (LRESULT)st->edit_brush;
            }
            break;

        case WM_DRAWITEM:
            if (st && lp) {
                const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lp;
                if (dis->CtlID == IDOK || dis->CtlID == IDCANCEL) {
                    draw_fluent_dlg_button(dis, &st->pal, dis->CtlID == IDOK);
                    return TRUE;
                }
            }
            break;

        case WM_COMMAND:
            if (st && LOWORD(wp) == IDOK) {
                GetWindowTextW(st->edit, st->out_url, (int)st->out_len);
                st->accepted = (st->out_url[0] != L'\0');
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            if (st && LOWORD(wp) == IDCANCEL) {
                st->accepted = false;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_CLOSE:
            if (st) {
                st->accepted = false;
                st->done = true;
            }
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool dialog_prompt_stream_url(HWND owner, bool is_dark, wchar_t *out_url, size_t out_len) {
    out_url[0] = L'\0';
    HINSTANCE hinst = GetModuleHandleW(NULL);

    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = stream_dlg_proc;
        wc.hInstance = hinst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = L"SaiseiStreamDlgClass";
        RegisterClassExW(&wc);
        reg = true;
    }

    StreamDlgState st;
    ZeroMemory(&st, sizeof(st));
    st.out_url = out_url;
    st.out_len = out_len;
    st.is_dark = is_dark;
    win11_build_palette(is_dark ? THEME_DARK : THEME_LIGHT, BACKDROP_SOLID, &st.pal);

    st.bg_brush   = CreateSolidBrush(is_dark ? RGB(27, 27, 30) : RGB(243, 243, 246));
    st.edit_brush = CreateSolidBrush(is_dark ? RGB(42, 42, 48) : RGB(255, 255, 255));
    st.font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    st.font_bold = CreateFontW(-15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    int w = 500, h = 216;
    RECT orc = {0, 0, 1200, 800};
    if (owner) GetWindowRect(owner, &orc);
    int x = orc.left + ((orc.right - orc.left) - w) / 2;
    int y = orc.top + ((orc.bottom - orc.top) - h) / 2;

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"SaiseiStreamDlgClass", L"Open Network Stream — Saisei",
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, w, h, owner, NULL, hinst, NULL);
    if (!dlg) {
        DeleteObject(st.bg_brush);
        DeleteObject(st.edit_brush);
        DeleteObject(st.font);
        DeleteObject(st.font_bold);
        return false;
    }
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&st);
    win11_apply_effects(dlg, is_dark, BACKDROP_SOLID, true);

    HWND lbl = CreateWindowW(L"STATIC",
        L"Enter a media stream URL (HTTP/HTTPS, HLS .m3u8, DASH .mpd, RTSP, RTMP, UDP):",
        WS_CHILD | WS_VISIBLE, 22, 18, 440, 44, dlg, NULL, hinst, NULL);
    st.edit = CreateWindowExW(0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        28, 74, 428, 22, dlg, (HMENU)101, hinst, NULL);
    HWND cancel = CreateWindowW(L"BUTTON", L"Cancel",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        262, 124, 92, 34, dlg, (HMENU)IDCANCEL, hinst, NULL);
    HWND ok = CreateWindowW(L"BUTTON", L"Play Stream",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        362, 124, 102, 34, dlg, (HMENU)IDOK, hinst, NULL);

    SendMessageW(lbl, WM_SETFONT, (WPARAM)st.font, TRUE);
    SendMessageW(st.edit, WM_SETFONT, (WPARAM)st.font, TRUE);
    SendMessageW(ok, WM_SETFONT, (WPARAM)st.font_bold, TRUE);
    SendMessageW(cancel, WM_SETFONT, (WPARAM)st.font, TRUE);

    if (owner) EnableWindow(owner, FALSE);
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);
    SetFocus(st.edit);

    MSG m;
    while (!st.done && GetMessageW(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN) {
            SendMessageW(dlg, WM_COMMAND, IDOK, 0);
            continue;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) {
            SendMessageW(dlg, WM_COMMAND, IDCANCEL, 0);
            continue;
        }
        if (!IsDialogMessageW(dlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }

    if (owner) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    DeleteObject(st.bg_brush);
    DeleteObject(st.edit_brush);
    DeleteObject(st.font);
    DeleteObject(st.font_bold);
    return st.accepted;
}

void dialog_show_media_info(HWND owner, SaiseiVlc *vlc) {
    unsigned vw = 0, vh = 0;
    float fps = 0.0f;
    vlc_engine_get_video_info(vlc, &vw, &vh, &fps);

    wchar_t dur[32];
    saisei_format_duration(vlc_engine_get_length(vlc), dur, 32);

    SaiseiTrackItem atracks[16], stracks[16];
    int acur = -1, scur = -1;
    int ac = vlc_engine_get_audio_tracks(vlc, atracks, 16, &acur);
    int sc = vlc_engine_get_subtitle_tracks(vlc, stracks, 16, &scur);

    wchar_t *wver = saisei_utf8_to_wide(vlc->version_str[0] ? vlc->version_str : "Unknown");
    wchar_t msg[2048];
    _snwprintf_s(
        msg, 2048, _TRUNCATE,
        L"Title: %s\n"
        L"Source: %s\n"
        L"Duration: %s\n"
        L"Video: %u x %u @ %.2f fps\n"
        L"Audio Tracks: %d   |   Subtitle Tracks: %d\n"
        L"Engine: libVLC %s (Native C11 Win32)",
        vlc->has_media ? vlc->current_title : L"No media loaded",
        vlc->has_media ? vlc->current_target : L"—",
        dur,
        vw, vh, fps,
        ac > 0 ? ac - 1 : 0,
        sc > 0 ? sc - 1 : 0,
        wver ? wver : L"Unknown"
    );
    free(wver);
    MessageBoxW(owner, msg, L"Media Information — Saisei", MB_OK | MB_ICONINFORMATION);
}

void dialog_show_shortcuts(HWND owner) {
    const wchar_t *txt =
        L"Space / Click Video       Play / Pause\n"
        L"F / F11 / Double-Click    Toggle Fullscreen\n"
        L"Esc                       Exit Fullscreen\n"
        L"Left / Right Arrow        Seek -5s / +5s (Shift: ±30s)\n"
        L"J / L                     Seek -10s / +10s\n"
        L"Up / Down / Mouse Wheel   Volume ±5% (up to 150%)\n"
        L"M                         Mute / Unmute\n"
        L"[ / ] / Backspace         Slower / Faster / Reset 1.0x\n"
        L"N / P                     Next / Previous in Queue\n"
        L"V / B / A                 Cycle Subtitles / Audio / Aspect Ratio\n"
        L"Shift + S                 Take Video Snapshot (Pictures\\Saisei)\n"
        L"Ctrl + O / Ctrl + N       Open File / Open Network Stream\n"
        L"Ctrl + L                  Toggle Play Queue Drawer\n"
        L"Ctrl + I                  Media Information\n"
        L"Ctrl + T                  Toggle Always on Top\n"
        L"Drag & Drop               Open videos, folders, playlists, or subtitles";
    MessageBoxW(owner, txt, L"Keyboard & Mouse Shortcuts — Saisei", MB_OK | MB_ICONINFORMATION);
}
