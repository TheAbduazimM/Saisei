#include "settings.h"
#include <stdio.h>
#include <stdlib.h>

static bool get_settings_path(wchar_t *out, size_t out_len) {
    wchar_t appdata[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        wchar_t dir[SAISEI_MAX_PATH];
        _snwprintf_s(dir, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\Saisei", appdata);
        CreateDirectoryW(dir, NULL);
        _snwprintf_s(out, out_len, _TRUNCATE, L"%s\\settings.ini", dir);
        HANDLE h = CreateFileW(out, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            return true;
        }
    }
    wchar_t exe[SAISEI_MAX_PATH];
    GetModuleFileNameW(NULL, exe, SAISEI_MAX_PATH);
    wchar_t *sl = wcsrchr(exe, L'\\');
    if (sl) *sl = L'\0';
    _snwprintf_s(out, out_len, _TRUNCATE, L"%s\\saisei_settings.ini", exe);
    return true;
}

void settings_defaults(SaiseiSettings *s) {
    ZeroMemory(s, sizeof(*s));
    s->theme_mode = THEME_SYSTEM;
    s->backdrop_mode = BACKDROP_MICA;
    s->volume = 85;
    s->muted = false;
    s->rate = 1.0f;
    s->repeat_mode = REPEAT_NONE;
    s->shuffle = false;
    s->hw_decode = true;
    s->show_remaining = false;
    s->drawer_visible = false;
    s->window_w = 1220;
    s->window_h = 740;
}

void settings_load(SaiseiSettings *s) {
    settings_defaults(s);
    wchar_t path[SAISEI_MAX_PATH];
    if (!get_settings_path(path, SAISEI_MAX_PATH)) return;

    s->theme_mode    = (SaiseiThemeMode)GetPrivateProfileIntW(L"Saisei", L"ThemeMode", s->theme_mode, path);
    s->backdrop_mode = (SaiseiBackdropMode)GetPrivateProfileIntW(L"Saisei", L"BackdropMode", s->backdrop_mode, path);
    s->volume        = (int)GetPrivateProfileIntW(L"Saisei", L"Volume", s->volume, path);
    s->muted         = GetPrivateProfileIntW(L"Saisei", L"Muted", 0, path) != 0;
    s->repeat_mode   = (SaiseiRepeatMode)GetPrivateProfileIntW(L"Saisei", L"RepeatMode", s->repeat_mode, path);
    s->shuffle       = GetPrivateProfileIntW(L"Saisei", L"Shuffle", 0, path) != 0;
    s->hw_decode     = GetPrivateProfileIntW(L"Saisei", L"HwDecode", 1, path) != 0;
    s->show_remaining = GetPrivateProfileIntW(L"Saisei", L"ShowRemaining", 0, path) != 0;
    s->drawer_visible = GetPrivateProfileIntW(L"Saisei", L"DrawerVisible", 0, path) != 0;
    s->window_w      = (int)GetPrivateProfileIntW(L"Saisei", L"WindowW", s->window_w, path);
    s->window_h      = (int)GetPrivateProfileIntW(L"Saisei", L"WindowH", s->window_h, path);

    wchar_t rate_buf[32];
    GetPrivateProfileStringW(L"Saisei", L"Rate", L"1.0", rate_buf, 32, path);
    float r = (float)_wtof(rate_buf);
    if (r >= 0.25f && r <= 4.0f) s->rate = r;

    GetPrivateProfileStringW(L"Saisei", L"LastDir", L"", s->last_dir, SAISEI_MAX_PATH, path);

    if (s->volume < 0) s->volume = 0;
    if (s->volume > 150) s->volume = 150;
    if (s->window_w < 640) s->window_w = 1220;
    if (s->window_h < 420) s->window_h = 740;
}

static void write_int(const wchar_t *key, int val, const wchar_t *path) {
    wchar_t buf[32];
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", val);
    WritePrivateProfileStringW(L"Saisei", key, buf, path);
}

void settings_save(const SaiseiSettings *s) {
    wchar_t path[SAISEI_MAX_PATH];
    if (!get_settings_path(path, SAISEI_MAX_PATH)) return;

    write_int(L"ThemeMode", (int)s->theme_mode, path);
    write_int(L"BackdropMode", (int)s->backdrop_mode, path);
    write_int(L"Volume", s->volume, path);
    write_int(L"Muted", s->muted ? 1 : 0, path);
    write_int(L"RepeatMode", (int)s->repeat_mode, path);
    write_int(L"Shuffle", s->shuffle ? 1 : 0, path);
    write_int(L"HwDecode", s->hw_decode ? 1 : 0, path);
    write_int(L"ShowRemaining", s->show_remaining ? 1 : 0, path);
    write_int(L"DrawerVisible", s->drawer_visible ? 1 : 0, path);
    write_int(L"WindowW", s->window_w, path);
    write_int(L"WindowH", s->window_h, path);

    wchar_t rate_buf[32];
    _snwprintf_s(rate_buf, 32, _TRUNCATE, L"%.2f", s->rate);
    WritePrivateProfileStringW(L"Saisei", L"Rate", rate_buf, path);
    WritePrivateProfileStringW(L"Saisei", L"LastDir", s->last_dir, path);
}
