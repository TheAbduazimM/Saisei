#include "common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static const wchar_t *const VIDEO_EXTS[] = {
    L".mp4", L".m4v", L".mkv", L".avi", L".mov", L".wmv", L".flv", L".webm",
    L".mpeg", L".mpg", L".mpe", L".mpv", L".m2v", L".m2ts", L".mts", L".ts",
    L".vob", L".ogv", L".ogg", L".3gp", L".3g2", L".asf", L".rm", L".rmvb",
    L".divx", L".xvid", L".f4v", L".mxf", L".nut", L".nsv", L".wtv", L".dvr-ms",
    L".iso", L".bik", L".roq", L".y4m", L".hevc", L".h264", L".h265", L".av1",
    L".dv", L".gxf", L".amv", L".m1v", L".tod", L".mod"
};

static const wchar_t *const AUDIO_EXTS[] = {
    L".mp3", L".flac", L".wav", L".aac", L".m4a", L".ogg", L".opus", L".wma",
    L".aiff", L".aif", L".alac", L".ape", L".ac3", L".dts", L".eac3", L".mka",
    L".mpc", L".wv", L".amr", L".au", L".mid", L".midi", L".ra", L".spx", L".tta",
    L".caf", L".dsf", L".dff"
};

static const wchar_t *const SUBTITLE_EXTS[] = {
    L".srt", L".ass", L".ssa", L".vtt", L".sub", L".idx", L".smi", L".sami",
    L".utf", L".usf", L".jss", L".psb", L".rt", L".sbv", L".mpl"
};

static const wchar_t *const PLAYLIST_EXTS[] = {
    L".m3u", L".m3u8", L".pls", L".xspf", L".asx"
};

const wchar_t *const SAISEI_ALL_EXTENSIONS[] = {
    L".mp4", L".m4v", L".mkv", L".avi", L".mov", L".wmv", L".flv", L".webm",
    L".mpeg", L".mpg", L".mpe", L".mpv", L".m2v", L".m2ts", L".mts", L".ts",
    L".vob", L".ogv", L".ogg", L".3gp", L".3g2", L".asf", L".rm", L".rmvb",
    L".divx", L".xvid", L".f4v", L".mxf", L".nut", L".nsv", L".wtv", L".dvr-ms",
    L".iso", L".bik", L".roq", L".y4m", L".hevc", L".h264", L".h265", L".av1",
    L".dv", L".gxf", L".amv", L".m1v", L".tod", L".mod",
    L".mp3", L".flac", L".wav", L".aac", L".m4a", L".opus", L".wma",
    L".aiff", L".aif", L".alac", L".ape", L".ac3", L".dts", L".eac3", L".mka",
    L".mpc", L".wv", L".amr", L".au", L".mid", L".midi", L".ra", L".spx", L".tta",
    L".caf", L".dsf", L".dff",
    L".m3u", L".m3u8", L".pls", L".xspf", L".asx"
};

const size_t SAISEI_ALL_EXTENSIONS_COUNT =
    sizeof(SAISEI_ALL_EXTENSIONS) / sizeof(SAISEI_ALL_EXTENSIONS[0]);

static bool match_ext_list(const wchar_t *path, const wchar_t *const *list, size_t count) {
    if (!path) return false;
    const wchar_t *dot = wcsrchr(path, L'.');
    if (!dot) return false;
    for (size_t i = 0; i < count; ++i) {
        if (_wcsicmp(dot, list[i]) == 0) return true;
    }
    return false;
}

bool saisei_is_video_ext(const wchar_t *path) {
    return match_ext_list(path, VIDEO_EXTS, sizeof(VIDEO_EXTS) / sizeof(VIDEO_EXTS[0]));
}

bool saisei_is_audio_ext(const wchar_t *path) {
    return match_ext_list(path, AUDIO_EXTS, sizeof(AUDIO_EXTS) / sizeof(AUDIO_EXTS[0]));
}

bool saisei_is_media_ext(const wchar_t *path) {
    return saisei_is_video_ext(path) || saisei_is_audio_ext(path);
}

bool saisei_is_subtitle_ext(const wchar_t *path) {
    return match_ext_list(path, SUBTITLE_EXTS, sizeof(SUBTITLE_EXTS) / sizeof(SUBTITLE_EXTS[0]));
}

bool saisei_is_playlist_ext(const wchar_t *path) {
    return match_ext_list(path, PLAYLIST_EXTS, sizeof(PLAYLIST_EXTS) / sizeof(PLAYLIST_EXTS[0]));
}

bool saisei_is_stream_url(const wchar_t *target) {
    if (!target) return false;
    static const wchar_t *const schemes[] = {
        L"http://", L"https://", L"rtsp://", L"rtmp://", L"rtmps://",
        L"rtp://", L"udp://", L"mms://", L"mmsh://", L"smb://",
        L"ftp://", L"sftp://", L"dvd://", L"bluray://", L"cdda://",
        L"dshow://", L"screen://"
    };
    for (size_t i = 0; i < sizeof(schemes) / sizeof(schemes[0]); ++i) {
        size_t n = wcslen(schemes[i]);
        if (_wcsnicmp(target, schemes[i], n) == 0) return true;
    }
    return false;
}

void saisei_format_duration(int64_t ms, wchar_t *buf, size_t buf_len) {
    if (ms < 0) ms = 0;
    int64_t total_sec = ms / 1000;
    int64_t hours = total_sec / 3600;
    int64_t mins = (total_sec % 3600) / 60;
    int64_t secs = total_sec % 60;
    if (hours > 0) {
        _snwprintf_s(buf, buf_len, _TRUNCATE, L"%lld:%02lld:%02lld", hours, mins, secs);
    } else {
        _snwprintf_s(buf, buf_len, _TRUNCATE, L"%lld:%02lld", mins, secs);
    }
}

void saisei_display_title(const wchar_t *target, wchar_t *buf, size_t buf_len) {
    if (!target || !target[0]) {
        buf[0] = L'\0';
        return;
    }
    if (saisei_is_stream_url(target)) {
        const wchar_t *slash = wcsrchr(target, L'/');
        if (slash && slash[1] && wcschr(slash + 1, L'.') && wcslen(slash + 1) < 80) {
            wcsncpy_s(buf, buf_len, slash + 1, _TRUNCATE);
        } else {
            wcsncpy_s(buf, buf_len, target, _TRUNCATE);
        }
        return;
    }
    const wchar_t *s1 = wcsrchr(target, L'\\');
    const wchar_t *s2 = wcsrchr(target, L'/');
    const wchar_t *name = target;
    if (s1 && (!s2 || s1 > s2)) name = s1 + 1;
    else if (s2) name = s2 + 1;

    wcsncpy_s(buf, buf_len, name, _TRUNCATE);
    wchar_t *dot = wcsrchr(buf, L'.');
    if (dot && dot != buf) *dot = L'\0';
}

char *saisei_wide_to_utf8(const wchar_t *wstr) {
    if (!wstr) return NULL;
    int needed = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, NULL, 0, NULL, NULL);
    if (needed <= 0) return NULL;
    char *out = (char *)malloc((size_t)needed);
    if (!out) return NULL;
    WideCharToMultiByte(CP_UTF8, 0, wstr, -1, out, needed, NULL, NULL);
    return out;
}

wchar_t *saisei_utf8_to_wide(const char *utf8) {
    if (!utf8) return NULL;
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if (needed <= 0) return NULL;
    wchar_t *out = (wchar_t *)malloc((size_t)needed * sizeof(wchar_t));
    if (!out) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out, needed);
    return out;
}

void saisei_get_default_install_dir(wchar_t *buf, size_t buf_len) {
    wchar_t pf[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        wcsncpy_s(pf, MAX_PATH, L"C:\\Program Files", _TRUNCATE);
    }
    _snwprintf_s(buf, buf_len, _TRUNCATE, L"%s\\abdfiles\\Saisei", pf);
}
