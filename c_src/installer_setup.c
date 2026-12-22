/* Native C11 Windows 11 Fluent Setup Wizard for Saisei (SaiseiSetup.exe)
 *
 * Default installation path: C:\Program Files\abdfiles\Saisei
 * - Full Dark & Light Windows 11 Fluent controls (owner-drawn GDI+ checkboxes,
 *   rounded Fluent input box, accent buttons, and rounded progress bar)
 * - Embeds compressed payload (Saisei.exe + UninstallSaisei.exe + libVLC 3.0.24)
 * - Uses native COM IShellLinkW for Start Menu & Desktop shortcuts
 * - Registers HKLM + HKCU for .mp4 and 75+ formats + Windows Installed Apps
 */

#include "common.h"
#include "gdiplus_c.h"
#include "win11_dwm.h"
#include "file_assoc.h"

#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>

#define ID_EDIT_DIR     101
#define ID_BTN_BROWSE   102
#define ID_CHK_ASSOC    103
#define ID_CHK_START    104
#define ID_CHK_DESKTOP  105
#define ID_BTN_INSTALL  106
#define ID_BTN_CANCEL   107
#define ID_CHK_DEFAULTS 110
#define ID_CHK_LAUNCH   111
#define ID_BTN_FINISH   112

#define WM_SETUP_PROGRESS (WM_APP + 10)
#define WM_SETUP_DONE     (WM_APP + 11)
#define WM_SETUP_FAIL     (WM_APP + 12)

typedef enum SetupPage {
    PAGE_WELCOME  = 0,
    PAGE_PROGRESS = 1,
    PAGE_FINISH   = 2
} SetupPage;

typedef struct SetupState {
    HWND hwnd;
    HFONT f_edit;
    HBRUSH bg_brush;
    HBRUSH edit_brush;
    SaiseiPalette pal;
    SetupPage page;

    GpFontFamily *fam;
    GpFont *f_hdr;
    GpFont *f_sub;
    GpFont *f_bold;
    GpFont *f_body;

    wchar_t install_dir[SAISEI_MAX_PATH];
    bool opt_assoc;
    bool opt_start;
    bool opt_desktop;
    bool opt_arp;
    bool opt_defaults;
    bool opt_launch;

    int progress_pct;
    wchar_t error_msg[512];
    wchar_t status_msg[256];

    HWND h_edit_dir, h_btn_browse, h_chk_assoc, h_chk_start, h_chk_desktop;
    HWND h_btn_install, h_btn_cancel;
    HWND h_chk_defaults, h_chk_launch, h_btn_finish;
} SetupState;

static SetupState g_setup;

/* ========================== Core Install Logic ========================== */

static void stop_running_saisei_fast(void) {
    HWND w = FindWindowW(SAISEI_WND_CLASS, NULL);
    if (w) {
        PostMessageW(w, WM_CLOSE, 0, 0);
        Sleep(200);
    }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe = {sizeof(pe)};
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, SAISEI_EXE_NAME) == 0) {
                HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (h) { TerminateProcess(h, 0); CloseHandle(h); }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

static bool create_dir_recursive(const wchar_t *path) {
    wchar_t tmp[SAISEI_MAX_PATH];
    wcsncpy_s(tmp, SAISEI_MAX_PATH, path, _TRUNCATE);
    for (wchar_t *p = tmp + 3; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            wchar_t saved = *p;
            *p = L'\0';
            CreateDirectoryW(tmp, NULL);
            *p = saved;
        }
    }
    return CreateDirectoryW(tmp, NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
}

static bool create_com_shortcut(const wchar_t *lnk_path, const wchar_t *target,
                                const wchar_t *work_dir, const wchar_t *desc) {
    wchar_t parent[SAISEI_MAX_PATH];
    wcsncpy_s(parent, SAISEI_MAX_PATH, lnk_path, _TRUNCATE);
    wchar_t *sl = wcsrchr(parent, L'\\');
    if (sl) { *sl = L'\0'; create_dir_recursive(parent); }

    IShellLinkW *psl = NULL;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&psl)) || !psl) {
        return false;
    }
    psl->lpVtbl->SetPath(psl, target);
    psl->lpVtbl->SetWorkingDirectory(psl, work_dir);
    psl->lpVtbl->SetDescription(psl, desc);
    psl->lpVtbl->SetIconLocation(psl, target, 0);

    IPersistFile *ppf = NULL;
    bool ok = false;
    if (SUCCEEDED(psl->lpVtbl->QueryInterface(psl, &IID_IPersistFile, (void **)&ppf)) && ppf) {
        ok = SUCCEEDED(ppf->lpVtbl->Save(ppf, lnk_path, TRUE));
        ppf->lpVtbl->Release(ppf);
    }
    psl->lpVtbl->Release(psl);
    return ok;
}

static uint64_t measure_dir_bytes(const wchar_t *dir) {
    uint64_t total = 0;
    wchar_t pat[SAISEI_MAX_PATH];
    _snwprintf_s(pat, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\*", dir);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t child[SAISEI_MAX_PATH];
        _snwprintf_s(child, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            total += measure_dir_bytes(child);
        } else {
            total += ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return total;
}

static void report_progress(HWND hwnd, int pct, const wchar_t *msg) {
    if (!hwnd) return;
    wcsncpy_s(g_setup.status_msg, 256, msg, _TRUNCATE);
    PostMessageW(hwnd, WM_SETUP_PROGRESS, (WPARAM)pct, 0);
}

static bool run_install_core(HWND notify_hwnd, const wchar_t *install_dir,
                             bool do_assoc, bool do_start, bool do_desktop, bool do_arp,
                             wchar_t *err_buf, size_t err_len) {
    report_progress(notify_hwnd, 8, L"Preparing installation folder...");
    stop_running_saisei_fast();
    if (!create_dir_recursive(install_dir)) {
        _snwprintf_s(err_buf, err_len, _TRUNCATE,
                     L"Could not create installation folder:\n%s\n\nCheck permissions and try again.",
                     install_dir);
        return false;
    }

    report_progress(notify_hwnd, 18, L"Extracting Saisei and libVLC 3.0.24 codecs...");
    HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(101), RT_RCDATA);
    if (!res) {
        wcsncpy_s(err_buf, err_len, L"Embedded installer payload (RCDATA 101) is missing.", _TRUNCATE);
        return false;
    }
    HGLOBAL loaded = LoadResource(NULL, res);
    DWORD res_size = SizeofResource(NULL, res);
    const void *res_data = loaded ? LockResource(loaded) : NULL;
    if (!res_data || res_size == 0) {
        wcsncpy_s(err_buf, err_len, L"Failed to lock installer payload resource.", _TRUNCATE);
        return false;
    }

    wchar_t temp_dir[MAX_PATH], temp_zip[SAISEI_MAX_PATH];
    GetTempPathW(MAX_PATH, temp_dir);
    _snwprintf_s(temp_zip, SAISEI_MAX_PATH, _TRUNCATE, L"%sSaiseiPayload_%lu.zip", temp_dir, GetCurrentProcessId());

    HANDLE f = CreateFileW(temp_zip, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        wcsncpy_s(err_buf, err_len, L"Failed to write temporary archive to %TEMP%.", _TRUNCATE);
        return false;
    }
    DWORD written = 0;
    BOOL wr_ok = WriteFile(f, res_data, res_size, &written, NULL);
    CloseHandle(f);
    if (!wr_ok || written != res_size) {
        DeleteFileW(temp_zip);
        wcsncpy_s(err_buf, err_len, L"Disk full or error writing temporary installer archive.", _TRUNCATE);
        return false;
    }

    report_progress(notify_hwnd, 36, L"Unpacking Saisei.exe and 522 libVLC plugins...");
    wchar_t tar_cmd[SAISEI_MAX_PATH * 2 + 64];
    _snwprintf_s(tar_cmd, sizeof(tar_cmd) / sizeof(tar_cmd[0]), _TRUNCATE,
                 L"tar.exe -xf \"%s\" -C \"%s\"", temp_zip, install_dir);

    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));
    BOOL started = CreateProcessW(NULL, tar_cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    DWORD exit_code = 1;
    if (started) {
        WaitForSingleObject(pi.hProcess, 120000);
        GetExitCodeProcess(pi.hProcess, &exit_code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    DeleteFileW(temp_zip);

    wchar_t exe_path[SAISEI_MAX_PATH], uninst_path[SAISEI_MAX_PATH];
    _snwprintf_s(exe_path, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", install_dir, SAISEI_EXE_NAME);
    _snwprintf_s(uninst_path, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", install_dir, SAISEI_UNINST_NAME);

    if (!started || exit_code != 0 || GetFileAttributesW(exe_path) == INVALID_FILE_ATTRIBUTES) {
        _snwprintf_s(err_buf, err_len, _TRUNCATE,
                     L"Failed to extract payload to %s (tar exit code %lu).", install_dir, exit_code);
        return false;
    }

    bool adm = file_assoc_is_admin();

    if (do_start) {
        report_progress(notify_hwnd, 78, L"Creating Start Menu shortcuts...");
        wchar_t *sm_base = NULL;
        const KNOWNFOLDERID *fid = adm ? &FOLDERID_CommonPrograms : &FOLDERID_Programs;
        if (SUCCEEDED(SHGetKnownFolderPath(fid, 0, NULL, &sm_base)) && sm_base) {
            wchar_t lnk1[SAISEI_MAX_PATH], lnk2[SAISEI_MAX_PATH];
            _snwprintf_s(lnk1, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s\\%s.lnk", sm_base, SAISEI_APP_NAME, SAISEI_APP_NAME);
            _snwprintf_s(lnk2, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s\\Uninstall %s.lnk", sm_base, SAISEI_APP_NAME, SAISEI_APP_NAME);
            create_com_shortcut(lnk1, exe_path, install_dir, L"Saisei — Windows 11 Fluent Video Player");
            if (GetFileAttributesW(uninst_path) != INVALID_FILE_ATTRIBUTES) {
                create_com_shortcut(lnk2, uninst_path, install_dir, L"Uninstall Saisei");
            }
            CoTaskMemFree(sm_base);
        }
    }

    if (do_desktop) {
        report_progress(notify_hwnd, 85, L"Creating Desktop shortcut...");
        wchar_t *desk_base = NULL;
        const KNOWNFOLDERID *fid = adm ? &FOLDERID_PublicDesktop : &FOLDERID_Desktop;
        if (SUCCEEDED(SHGetKnownFolderPath(fid, 0, NULL, &desk_base)) && desk_base) {
            wchar_t lnk[SAISEI_MAX_PATH];
            _snwprintf_s(lnk, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s.lnk", desk_base, SAISEI_APP_NAME);
            create_com_shortcut(lnk, exe_path, install_dir, L"Saisei — Windows 11 Fluent Video Player");
            CoTaskMemFree(desk_base);
        }
    }

    if (do_assoc) {
        report_progress(notify_hwnd, 92, L"Registering .mp4 and 75+ formats with Windows 11...");
        file_assoc_register(exe_path, adm);
    }

    if (do_arp) {
        report_progress(notify_hwnd, 97, L"Registering Saisei in Installed Apps...");
        uint64_t bytes = measure_dir_bytes(install_dir);
        file_assoc_register_uninstall(install_dir, (uint32_t)(bytes / 1024), adm);
    }

    report_progress(notify_hwnd, 100, L"Saisei installed successfully!");
    return true;
}

static DWORD WINAPI install_thread_proc(LPVOID param) {
    (void)param;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    bool ok = run_install_core(
        g_setup.hwnd,
        g_setup.install_dir,
        g_setup.opt_assoc,
        g_setup.opt_start,
        g_setup.opt_desktop,
        g_setup.opt_arp,
        g_setup.error_msg,
        512
    );
    CoUninitialize();
    PostMessageW(g_setup.hwnd, ok ? WM_SETUP_DONE : WM_SETUP_FAIL, 0, 0);
    return 0;
}

/* ========================== Fluent GDI+ Owner-Draw Helpers ========================== */

static void draw_text_g(GpGraphics *g, const wchar_t *txt, GpFont *font, ARGB color,
                        REAL x, REAL y, REAL w, REAL h, int halign) {
    if (!txt || !font) return;
    GpStringFormat *fmt = NULL;
    GpSolidFill *br = NULL;
    GdipCreateStringFormat(StringFormatFlagsNoWrap, 0, &fmt);
    GdipSetStringFormatAlign(fmt, halign);
    GdipSetStringFormatLineAlign(fmt, StringAlignmentCenter);
    GdipSetStringFormatTrimming(fmt, StringTrimmingEllipsisCharacter);
    GdipCreateSolidFill(color, &br);
    GpRectF r = {x, y, w, h};
    GdipDrawString(g, txt, -1, font, &r, fmt, (GpBrush *)br);
    if (br) GdipDeleteBrush((GpBrush *)br);
    if (fmt) GdipDeleteStringFormat(fmt);
}

static void draw_fluent_button(const DRAWITEMSTRUCT *dis, bool is_primary) {
    const SaiseiPalette *p = &g_setup.pal;
    int w = dis->rcItem.right - dis->rcItem.left;
    int h = dis->rcItem.bottom - dis->rcItem.top;
    bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    bool focused = (dis->itemState & ODS_FOCUS) != 0;

    GpGraphics *g = NULL;
    if (GdipCreateFromHDC(dis->hDC, &g) == 0 && g) {
        GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
        GdipSetTextRenderingHint(g, TextRenderingHintAntiAliasGridFit);
        GdipGraphicsClear(g, p->solid_bg);

        ARGB fill = is_primary
            ? (pressed ? p->accent_pressed : p->accent)
            : (pressed ? p->btn_pressed : p->card_bg);
        ARGB border = is_primary
            ? (focused ? p->text_primary : fill)
            : (focused ? p->accent : p->border_strong);
        ARGB txt_col = is_primary ? p->on_accent : p->text_primary;

        gdip_fill_round_rect(g, fill, 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 6.0f);
        gdip_draw_round_rect(g, border, 1.0f, 1.0f, 1.0f, (REAL)w - 2.0f, (REAL)h - 2.0f, 6.0f);

        wchar_t label[128] = {0};
        GetWindowTextW(dis->hwndItem, label, 128);
        draw_text_g(g, label, is_primary ? g_setup.f_bold : g_setup.f_body, txt_col,
                    0.0f, 0.0f, (REAL)w, (REAL)h, StringAlignmentCenter);
        GdipDeleteGraphics(g);
    }
}

static bool get_checkbox_value(UINT id) {
    switch (id) {
        case ID_CHK_ASSOC:    return g_setup.opt_assoc;
        case ID_CHK_START:    return g_setup.opt_start;
        case ID_CHK_DESKTOP:  return g_setup.opt_desktop;
        case ID_CHK_DEFAULTS: return g_setup.opt_defaults;
        case ID_CHK_LAUNCH:   return g_setup.opt_launch;
        default:              return false;
    }
}

static void toggle_checkbox_value(UINT id) {
    switch (id) {
        case ID_CHK_ASSOC:    g_setup.opt_assoc    = !g_setup.opt_assoc; break;
        case ID_CHK_START:    g_setup.opt_start    = !g_setup.opt_start; break;
        case ID_CHK_DESKTOP:  g_setup.opt_desktop  = !g_setup.opt_desktop; break;
        case ID_CHK_DEFAULTS: g_setup.opt_defaults = !g_setup.opt_defaults; break;
        case ID_CHK_LAUNCH:   g_setup.opt_launch   = !g_setup.opt_launch; break;
    }
}

static void draw_fluent_checkbox(const DRAWITEMSTRUCT *dis) {
    const SaiseiPalette *p = &g_setup.pal;
    int w = dis->rcItem.right - dis->rcItem.left;
    int h = dis->rcItem.bottom - dis->rcItem.top;
    bool checked = get_checkbox_value(dis->CtlID);

    GpGraphics *g = NULL;
    if (GdipCreateFromHDC(dis->hDC, &g) == 0 && g) {
        GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
        GdipSetTextRenderingHint(g, TextRenderingHintAntiAliasGridFit);
        GdipGraphicsClear(g, p->solid_bg);

        REAL box = 18.0f;
        REAL bx = 1.0f;
        REAL by = ((REAL)h - box) * 0.5f;

        if (checked) {
            gdip_fill_round_rect(g, p->accent, bx, by, box, box, 4.5f);
            GpPen *ck = NULL;
            if (GdipCreatePen1(p->on_accent, 2.0f, UnitPixel, &ck) == 0 && ck) {
                GdipSetPenStartCap(ck, LineCapRound);
                GdipSetPenEndCap(ck, LineCapRound);
                GdipSetPenLineJoin(ck, LineJoinRound);
                GdipDrawLine(g, ck, bx + 4.3f, by + 9.2f, bx + 7.6f, by + 12.6f);
                GdipDrawLine(g, ck, bx + 7.6f, by + 12.6f, bx + 13.8f, by + 5.8f);
                GdipDeletePen(ck);
            }
        } else {
            gdip_fill_round_rect(g, p->card_bg, bx, by, box, box, 4.5f);
            gdip_draw_round_rect(g, p->border_strong, 1.2f, bx + 0.5f, by + 0.5f, box - 1.0f, box - 1.0f, 4.5f);
        }

        wchar_t label[256] = {0};
        GetWindowTextW(dis->hwndItem, label, 256);
        draw_text_g(g, label, g_setup.f_body, p->text_primary,
                    box + 11.0f, 0.0f, (REAL)w - (box + 12.0f), (REAL)h, StringAlignmentNear);
        GdipDeleteGraphics(g);
    }
}

/* ========================== Page Switching & Browse ========================== */

static void set_setup_page(SetupPage page) {
    g_setup.page = page;
    int sw_w = (page == PAGE_WELCOME) ? SW_SHOW : SW_HIDE;
    int sw_f = (page == PAGE_FINISH)  ? SW_SHOW : SW_HIDE;

    ShowWindow(g_setup.h_edit_dir, sw_w);
    ShowWindow(g_setup.h_btn_browse, sw_w);
    ShowWindow(g_setup.h_chk_assoc, sw_w);
    ShowWindow(g_setup.h_chk_start, sw_w);
    ShowWindow(g_setup.h_chk_desktop, sw_w);
    ShowWindow(g_setup.h_btn_install, sw_w);
    ShowWindow(g_setup.h_btn_cancel, sw_w);

    ShowWindow(g_setup.h_chk_defaults, sw_f);
    ShowWindow(g_setup.h_chk_launch, sw_f);
    ShowWindow(g_setup.h_btn_finish, sw_f);
    InvalidateRect(g_setup.hwnd, NULL, TRUE);
}

static void browse_install_dir(HWND owner) {
    IFileOpenDialog *dlg = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_ALL, &IID_IFileOpenDialog, (void **)&dlg)) && dlg) {
        DWORD opts = 0;
        dlg->lpVtbl->GetOptions(dlg, &opts);
        dlg->lpVtbl->SetOptions(dlg, opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        dlg->lpVtbl->SetTitle(dlg, L"Choose Destination Folder for Saisei");
        if (SUCCEEDED(dlg->lpVtbl->Show(dlg, owner))) {
            IShellItem *item = NULL;
            if (SUCCEEDED(dlg->lpVtbl->GetResult(dlg, &item)) && item) {
                wchar_t *path = NULL;
                if (SUCCEEDED(item->lpVtbl->GetDisplayName(item, SIGDN_FILESYSPATH, &path)) && path) {
                    wchar_t final_dir[SAISEI_MAX_PATH];
                    const wchar_t *tail = wcsrchr(path, L'\\');
                    if (tail && _wcsicmp(tail + 1, SAISEI_APP_NAME) == 0) {
                        wcsncpy_s(final_dir, SAISEI_MAX_PATH, path, _TRUNCATE);
                    } else {
                        _snwprintf_s(final_dir, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", path, SAISEI_APP_NAME);
                    }
                    SetWindowTextW(g_setup.h_edit_dir, final_dir);
                    CoTaskMemFree(path);
                }
                item->lpVtbl->Release(item);
            }
        }
        dlg->lpVtbl->Release(dlg);
    }
}

/* ========================== Main Setup Window Proc ========================== */

static LRESULT CALLBACK setup_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    const SaiseiPalette *p = &g_setup.pal;
    switch (msg) {
        case WM_ERASEBKGND: {
            HDC hdc = (HDC)wp;
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, g_setup.bg_brush);
            return 1;
        }

        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, p->is_dark ? RGB(245, 245, 247) : RGB(22, 22, 26));
            SetBkColor(hdc, p->is_dark ? RGB(42, 42, 48) : RGB(255, 255, 255));
            return (LRESULT)g_setup.edit_brush;
        }

        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lp;
            if (!dis) break;
            switch (dis->CtlID) {
                case ID_BTN_INSTALL:
                case ID_BTN_FINISH:
                    draw_fluent_button(dis, true);
                    return TRUE;
                case ID_BTN_BROWSE:
                case ID_BTN_CANCEL:
                    draw_fluent_button(dis, false);
                    return TRUE;
                case ID_CHK_ASSOC:
                case ID_CHK_START:
                case ID_CHK_DESKTOP:
                case ID_CHK_DEFAULTS:
                case ID_CHK_LAUNCH:
                    draw_fluent_checkbox(dis);
                    return TRUE;
            }
            break;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;

            FillRect(hdc, &rc, g_setup.bg_brush);

            GpGraphics *g = NULL;
            if (GdipCreateFromHDC(hdc, &g) == 0 && g) {
                GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
                GdipSetTextRenderingHint(g, TextRenderingHintAntiAliasGridFit);

                const wchar_t *hdr = (g_setup.page == PAGE_FINISH) ? L"Saisei Installed!"
                                   : (g_setup.page == PAGE_PROGRESS ? L"Installing Saisei..." : L"Install Saisei");
                draw_text_g(g, hdr, g_setup.f_hdr, p->text_primary, 28.0f, 18.0f, (REAL)w - 56.0f, 36.0f, StringAlignmentNear);

                wchar_t sub[512];
                if (g_setup.page == PAGE_FINISH) {
                    _snwprintf_s(sub, 512, _TRUNCATE, L"Successfully installed to %s", g_setup.install_dir);
                } else {
                    _snwprintf_s(sub, 512, _TRUNCATE,
                                 L"Version %s  •  by %s  •  Native C11 Windows 11 Media Player (libVLC)",
                                 SAISEI_VERSION, SAISEI_PUBLISHER);
                }
                draw_text_g(g, sub, g_setup.f_sub, p->text_secondary, 28.0f, 54.0f, (REAL)w - 56.0f, 22.0f, StringAlignmentNear);

                if (g_setup.page == PAGE_WELCOME) {
                    draw_text_g(g, L"Destination Folder", g_setup.f_bold, p->text_primary, 28.0f, 96.0f, 300.0f, 22.0f, StringAlignmentNear);

                    /* Fluent rounded frame around the borderless Edit box */
                    RECT erc;
                    GetWindowRect(g_setup.h_edit_dir, &erc);
                    MapWindowPoints(HWND_DESKTOP, hwnd, (LPPOINT)&erc, 2);
                    InflateRect(&erc, 8, 6);
                    ARGB box_bg = p->is_dark ? gdip_argb(255, 42, 42, 48) : gdip_argb(255, 255, 255, 255);
                    gdip_fill_round_rect(g, box_bg, (REAL)erc.left, (REAL)erc.top,
                                         (REAL)(erc.right - erc.left), (REAL)(erc.bottom - erc.top), 6.0f);
                    gdip_draw_round_rect(g, p->border_strong, 1.0f, (REAL)erc.left + 0.5f, (REAL)erc.top + 0.5f,
                                         (REAL)(erc.right - erc.left) - 1.0f, (REAL)(erc.bottom - erc.top) - 1.0f, 6.0f);
                    gdip_fill_round_rect(g, p->accent, (REAL)erc.left + 2.0f, (REAL)erc.bottom - 2.0f,
                                         (REAL)(erc.right - erc.left) - 4.0f, 2.0f, 1.0f);

                    draw_text_g(g, L"Installation Options", g_setup.f_bold, p->text_primary, 28.0f, 174.0f, 300.0f, 22.0f, StringAlignmentNear);
                    draw_text_g(g, L"Includes bundled libVLC 3.0.24 codecs (~115 MB installed)", g_setup.f_sub, p->text_tertiary,
                                28.0f, 326.0f, 330.0f, 24.0f, StringAlignmentNear);
                } else if (g_setup.page == PAGE_PROGRESS) {
                    draw_text_g(g, g_setup.status_msg, g_setup.f_body, p->text_primary,
                                28.0f, 136.0f, (REAL)w - 56.0f, 24.0f, StringAlignmentNear);

                    /* Fluent rounded progress bar */
                    REAL px = 28.0f, py = 172.0f, pw = (REAL)w - 56.0f, ph = 10.0f;
                    gdip_fill_round_rect(g, p->slider_rail, px, py, pw, ph, ph * 0.5f);
                    REAL fw = pw * ((REAL)g_setup.progress_pct / 100.0f);
                    if (fw > 2.0f) {
                        gdip_fill_round_rect(g, p->accent, px, py, fw < ph ? ph : fw, ph, ph * 0.5f);
                    }
                    wchar_t pct_txt[16];
                    _snwprintf_s(pct_txt, 16, _TRUNCATE, L"%d%%", g_setup.progress_pct);
                    draw_text_g(g, pct_txt, g_setup.f_sub, p->text_secondary, px, py + 18.0f, pw, 22.0f, StringAlignmentFar);
                } else if (g_setup.page == PAGE_FINISH) {
                    draw_text_g(g, L"Saisei is registered with Windows 11. Click 'Set default' for .mp4 in Default Apps.",
                                g_setup.f_body, p->text_secondary, 28.0f, 102.0f, (REAL)w - 56.0f, 26.0f, StringAlignmentNear);
                }

                GdipDeleteGraphics(g);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_COMMAND: {
            UINT id = LOWORD(wp);
            switch (id) {
                case ID_CHK_ASSOC:
                case ID_CHK_START:
                case ID_CHK_DESKTOP:
                case ID_CHK_DEFAULTS:
                case ID_CHK_LAUNCH:
                    toggle_checkbox_value(id);
                    InvalidateRect((HWND)lp, NULL, FALSE);
                    return 0;
                case ID_BTN_BROWSE:
                    browse_install_dir(hwnd);
                    return 0;
                case ID_BTN_CANCEL:
                    DestroyWindow(hwnd);
                    return 0;
                case ID_BTN_INSTALL:
                    GetWindowTextW(g_setup.h_edit_dir, g_setup.install_dir, SAISEI_MAX_PATH);
                    if (!g_setup.install_dir[0]) {
                        MessageBoxW(hwnd, L"Please enter a valid destination folder.", L"Saisei Setup", MB_OK | MB_ICONWARNING);
                        return 0;
                    }
                    g_setup.opt_arp = true;
                    g_setup.progress_pct = 0;
                    wcsncpy_s(g_setup.status_msg, 256, L"Starting installation...", _TRUNCATE);
                    set_setup_page(PAGE_PROGRESS);
                    CreateThread(NULL, 0, install_thread_proc, NULL, 0, NULL);
                    return 0;
                case ID_BTN_FINISH:
                    if (g_setup.opt_defaults && g_setup.opt_assoc) {
                        file_assoc_open_default_apps(file_assoc_is_admin());
                    }
                    if (g_setup.opt_launch) {
                        wchar_t exe[SAISEI_MAX_PATH];
                        _snwprintf_s(exe, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", g_setup.install_dir, SAISEI_EXE_NAME);
                        ShellExecuteW(NULL, L"open", exe, NULL, g_setup.install_dir, SW_SHOWNORMAL);
                    }
                    DestroyWindow(hwnd);
                    return 0;
            }
            break;
        }

        case WM_SETUP_PROGRESS:
            g_setup.progress_pct = (int)wp;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case WM_SETUP_DONE:
            set_setup_page(PAGE_FINISH);
            return 0;

        case WM_SETUP_FAIL:
            MessageBoxW(hwnd, g_setup.error_msg, L"Saisei Setup Error", MB_OK | MB_ICONERROR);
            set_setup_page(PAGE_WELCOME);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE hprev, LPWSTR cmdline, int show) {
    (void)hprev; (void)cmdline;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    ZeroMemory(&g_setup, sizeof(g_setup));
    saisei_get_default_install_dir(g_setup.install_dir, SAISEI_MAX_PATH);
    g_setup.opt_assoc = true;
    g_setup.opt_start = true;
    g_setup.opt_desktop = true;
    g_setup.opt_defaults = true;
    g_setup.opt_launch = true;

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool silent = false, no_reg = false, no_links = false;
    for (int i = 1; i < argc; ++i) {
        if (_wcsicmp(argv[i], L"--silent") == 0) silent = true;
        else if (_wcsicmp(argv[i], L"--no-reg") == 0) no_reg = true;
        else if (_wcsicmp(argv[i], L"--no-shortcuts") == 0) no_links = true;
        else if (_wcsicmp(argv[i], L"--dir") == 0 && i + 1 < argc) {
            wcsncpy_s(g_setup.install_dir, SAISEI_MAX_PATH, argv[++i], _TRUNCATE);
        }
    }
    if (argv) LocalFree(argv);

    if (silent) {
        wchar_t err[512] = {0};
        bool ok = run_install_core(NULL, g_setup.install_dir, !no_reg, !no_links, !no_links, !no_reg, err, 512);
        CoUninitialize();
        return ok ? 0 : 1;
    }

    ULONG_PTR gdip_token = 0;
    GdiplusStartupInputC gsi = {1, NULL, FALSE, FALSE};
    GdiplusStartup(&gdip_token, &gsi, NULL);

    win11_build_palette(THEME_SYSTEM, BACKDROP_SOLID, &g_setup.pal);
    g_setup.bg_brush   = CreateSolidBrush(g_setup.pal.is_dark ? RGB(27, 27, 30) : RGB(243, 243, 246));
    g_setup.edit_brush = CreateSolidBrush(g_setup.pal.is_dark ? RGB(42, 42, 48) : RGB(255, 255, 255));
    g_setup.f_edit     = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    if (GdipCreateFontFamilyFromName(L"Segoe UI Variable Text", NULL, &g_setup.fam) != 0 || !g_setup.fam) {
        GdipCreateFontFamilyFromName(L"Segoe UI", NULL, &g_setup.fam);
    }
    if (g_setup.fam) {
        GdipCreateFont(g_setup.fam, 23.0f, FontStyleBold,    UnitPixel, &g_setup.f_hdr);
        GdipCreateFont(g_setup.fam, 12.0f, FontStyleRegular, UnitPixel, &g_setup.f_sub);
        GdipCreateFont(g_setup.fam, 13.5f, FontStyleBold,    UnitPixel, &g_setup.f_bold);
        GdipCreateFont(g_setup.fam, 13.0f, FontStyleRegular, UnitPixel, &g_setup.f_body);
    }

    WNDCLASSEXW wc = {sizeof(wc)};
    wc.lpfnWndProc = setup_wnd_proc;
    wc.hInstance = hinst;
    wc.hIcon = LoadIconW(hinst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"SaiseiSetupWizardClass";
    RegisterClassExW(&wc);

    int w = 620, h = 420;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    g_setup.hwnd = CreateWindowExW(
        0, L"SaiseiSetupWizardClass", L"Saisei Setup",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        x, y, w, h, NULL, NULL, hinst, NULL);
    win11_apply_effects(g_setup.hwnd, g_setup.pal.is_dark, BACKDROP_SOLID, true);

    /* Welcome page controls */
    g_setup.h_edit_dir = CreateWindowExW(0, L"EDIT", g_setup.install_dir,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        36, 132, 424, 22, g_setup.hwnd, (HMENU)ID_EDIT_DIR, hinst, NULL);
    g_setup.h_btn_browse = CreateWindowW(L"BUTTON", L"Browse...",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        476, 125, 98, 34, g_setup.hwnd, (HMENU)ID_BTN_BROWSE, hinst, NULL);

    g_setup.h_chk_assoc = CreateWindowW(L"BUTTON",
        L"Register Saisei for .mp4, .mkv, .avi, .mov, .webm, and 75+ formats (Default Apps)",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        28, 204, 548, 28, g_setup.hwnd, (HMENU)ID_CHK_ASSOC, hinst, NULL);
    g_setup.h_chk_start = CreateWindowW(L"BUTTON", L"Create Start Menu shortcut",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        28, 238, 360, 28, g_setup.hwnd, (HMENU)ID_CHK_START, hinst, NULL);
    g_setup.h_chk_desktop = CreateWindowW(L"BUTTON", L"Create Desktop shortcut",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        28, 272, 360, 28, g_setup.hwnd, (HMENU)ID_CHK_DESKTOP, hinst, NULL);

    g_setup.h_btn_cancel = CreateWindowW(L"BUTTON", L"Cancel",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        366, 322, 92, 34, g_setup.hwnd, (HMENU)ID_BTN_CANCEL, hinst, NULL);
    g_setup.h_btn_install = CreateWindowW(L"BUTTON", L"Install Saisei",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        466, 322, 110, 34, g_setup.hwnd, (HMENU)ID_BTN_INSTALL, hinst, NULL);

    /* Finish page controls */
    g_setup.h_chk_defaults = CreateWindowW(L"BUTTON",
        L"Open Windows 11 Default Apps Settings (set Saisei as default .mp4 player)",
        WS_CHILD | BS_OWNERDRAW,
        28, 146, 548, 28, g_setup.hwnd, (HMENU)ID_CHK_DEFAULTS, hinst, NULL);
    g_setup.h_chk_launch = CreateWindowW(L"BUTTON", L"Launch Saisei now",
        WS_CHILD | BS_OWNERDRAW,
        28, 182, 320, 28, g_setup.hwnd, (HMENU)ID_CHK_LAUNCH, hinst, NULL);
    g_setup.h_btn_finish = CreateWindowW(L"BUTTON", L"Finish",
        WS_CHILD | BS_OWNERDRAW,
        466, 322, 110, 34, g_setup.hwnd, (HMENU)ID_BTN_FINISH, hinst, NULL);

    SendMessageW(g_setup.h_edit_dir, WM_SETFONT, (WPARAM)g_setup.f_edit, TRUE);

    ShowWindow(g_setup.hwnd, show);
    UpdateWindow(g_setup.hwnd);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(g_setup.hwnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }

    DeleteObject(g_setup.bg_brush);
    DeleteObject(g_setup.edit_brush);
    DeleteObject(g_setup.f_edit);
    if (g_setup.f_hdr) GdipDeleteFont(g_setup.f_hdr);
    if (g_setup.f_sub) GdipDeleteFont(g_setup.f_sub);
    if (g_setup.f_bold) GdipDeleteFont(g_setup.f_bold);
    if (g_setup.f_body) GdipDeleteFont(g_setup.f_body);
    if (g_setup.fam) GdipDeleteFontFamily(g_setup.fam);
    GdiplusShutdown(gdip_token);
    CoUninitialize();
    return 0;
}
