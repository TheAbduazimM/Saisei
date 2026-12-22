#include "vlc_loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <shlobj.h>

const wchar_t *const SAISEI_ASPECT_LABELS[] = {
    L"Default", L"16:9", L"16:10", L"4:3", L"21:9", L"2.35:1", L"1:1"
};
const char *const SAISEI_ASPECT_VALUES[] = {
    NULL, "16:9", "16:10", "4:3", "21:9", "235:100", "1:1"
};
const int SAISEI_ASPECT_COUNT = 7;

const float SAISEI_SPEEDS[] = {
    0.25f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f
};
const int SAISEI_SPEED_COUNT = 10;

/* Dynamically loaded libVLC C API pointers */
typedef const char *(*p_libvlc_get_version)(void);
typedef libvlc_instance_t *(*p_libvlc_new)(int, const char *const *);
typedef void (*p_libvlc_release)(libvlc_instance_t *);
typedef libvlc_media_player_t *(*p_libvlc_media_player_new)(libvlc_instance_t *);
typedef void (*p_libvlc_media_player_release)(libvlc_media_player_t *);
typedef libvlc_media_t *(*p_libvlc_media_new_path)(libvlc_instance_t *, const char *);
typedef libvlc_media_t *(*p_libvlc_media_new_location)(libvlc_instance_t *, const char *);
typedef void (*p_libvlc_media_release)(libvlc_media_t *);
typedef void (*p_libvlc_media_player_set_media)(libvlc_media_player_t *, libvlc_media_t *);
typedef void (*p_libvlc_media_player_set_hwnd)(libvlc_media_player_t *, void *);
typedef int (*p_libvlc_media_player_play)(libvlc_media_player_t *);
typedef void (*p_libvlc_media_player_set_pause)(libvlc_media_player_t *, int);
typedef void (*p_libvlc_media_player_stop)(libvlc_media_player_t *);
typedef int (*p_libvlc_media_player_is_playing)(libvlc_media_player_t *);
typedef libvlc_state_t (*p_libvlc_media_player_get_state)(libvlc_media_player_t *);
typedef int64_t (*p_libvlc_media_player_get_time)(libvlc_media_player_t *);
typedef void (*p_libvlc_media_player_set_time)(libvlc_media_player_t *, int64_t);
typedef int64_t (*p_libvlc_media_player_get_length)(libvlc_media_player_t *);
typedef void (*p_libvlc_media_player_set_position)(libvlc_media_player_t *, float);
typedef int (*p_libvlc_audio_set_volume)(libvlc_media_player_t *, int);
typedef int (*p_libvlc_audio_get_volume)(libvlc_media_player_t *);
typedef void (*p_libvlc_audio_set_mute)(libvlc_media_player_t *, int);
typedef int (*p_libvlc_audio_get_mute)(libvlc_media_player_t *);
typedef int (*p_libvlc_media_player_set_rate)(libvlc_media_player_t *, float);
typedef float (*p_libvlc_media_player_get_rate)(libvlc_media_player_t *);
typedef void (*p_libvlc_video_set_aspect_ratio)(libvlc_media_player_t *, const char *);
typedef void (*p_libvlc_video_set_mouse_input)(libvlc_media_player_t *, unsigned);
typedef void (*p_libvlc_video_set_key_input)(libvlc_media_player_t *, unsigned);
typedef int (*p_libvlc_video_take_snapshot)(libvlc_media_player_t *, unsigned, const char *, unsigned, unsigned);
typedef int (*p_libvlc_video_get_size)(libvlc_media_player_t *, unsigned, unsigned *, unsigned *);
typedef float (*p_libvlc_media_player_get_fps)(libvlc_media_player_t *);
typedef libvlc_track_description_t *(*p_libvlc_audio_get_track_description)(libvlc_media_player_t *);
typedef int (*p_libvlc_audio_get_track)(libvlc_media_player_t *);
typedef int (*p_libvlc_audio_set_track)(libvlc_media_player_t *, int);
typedef libvlc_track_description_t *(*p_libvlc_video_get_spu_description)(libvlc_media_player_t *);
typedef int (*p_libvlc_video_get_spu)(libvlc_media_player_t *);
typedef int (*p_libvlc_video_set_spu)(libvlc_media_player_t *, int);
typedef void (*p_libvlc_track_description_list_release)(libvlc_track_description_t *);
typedef int (*p_libvlc_media_player_add_slave)(libvlc_media_player_t *, libvlc_media_slave_type_t, const char *, bool);
typedef libvlc_event_manager_t *(*p_libvlc_media_player_event_manager)(libvlc_media_player_t *);
typedef int (*p_libvlc_event_attach)(libvlc_event_manager_t *, int, libvlc_callback_t, void *);
typedef unsigned (*p_libvlc_audio_equalizer_get_preset_count)(void);
typedef const char *(*p_libvlc_audio_equalizer_get_preset_name)(unsigned);
typedef libvlc_equalizer_t *(*p_libvlc_audio_equalizer_new_from_preset)(unsigned);
typedef void (*p_libvlc_audio_equalizer_release)(libvlc_equalizer_t *);
typedef int (*p_libvlc_media_player_set_equalizer)(libvlc_media_player_t *, libvlc_equalizer_t *);

static struct {
    p_libvlc_get_version get_version;
    p_libvlc_new new_inst;
    p_libvlc_release release_inst;
    p_libvlc_media_player_new mp_new;
    p_libvlc_media_player_release mp_release;
    p_libvlc_media_new_path media_new_path;
    p_libvlc_media_new_location media_new_location;
    p_libvlc_media_release media_release;
    p_libvlc_media_player_set_media mp_set_media;
    p_libvlc_media_player_set_hwnd mp_set_hwnd;
    p_libvlc_media_player_play mp_play;
    p_libvlc_media_player_set_pause mp_set_pause;
    p_libvlc_media_player_stop mp_stop;
    p_libvlc_media_player_is_playing mp_is_playing;
    p_libvlc_media_player_get_state mp_get_state;
    p_libvlc_media_player_get_time mp_get_time;
    p_libvlc_media_player_set_time mp_set_time;
    p_libvlc_media_player_get_length mp_get_length;
    p_libvlc_media_player_set_position mp_set_position;
    p_libvlc_audio_set_volume audio_set_volume;
    p_libvlc_audio_get_volume audio_get_volume;
    p_libvlc_audio_set_mute audio_set_mute;
    p_libvlc_audio_get_mute audio_get_mute;
    p_libvlc_media_player_set_rate mp_set_rate;
    p_libvlc_media_player_get_rate mp_get_rate;
    p_libvlc_video_set_aspect_ratio video_set_aspect;
    p_libvlc_video_set_mouse_input video_set_mouse;
    p_libvlc_video_set_key_input video_set_key;
    p_libvlc_video_take_snapshot video_snapshot;
    p_libvlc_video_get_size video_get_size;
    p_libvlc_media_player_get_fps mp_get_fps;
    p_libvlc_audio_get_track_description audio_get_tracks;
    p_libvlc_audio_get_track audio_get_track;
    p_libvlc_audio_set_track audio_set_track;
    p_libvlc_video_get_spu_description spu_get_tracks;
    p_libvlc_video_get_spu spu_get_track;
    p_libvlc_video_set_spu spu_set_track;
    p_libvlc_track_description_list_release track_list_release;
    p_libvlc_media_player_add_slave mp_add_slave;
    p_libvlc_media_player_event_manager mp_event_mgr;
    p_libvlc_event_attach event_attach;
    p_libvlc_audio_equalizer_get_preset_count eq_preset_count;
    p_libvlc_audio_equalizer_get_preset_name eq_preset_name;
    p_libvlc_audio_equalizer_new_from_preset eq_new_preset;
    p_libvlc_audio_equalizer_release eq_release;
    p_libvlc_media_player_set_equalizer mp_set_eq;
} g_vlc;

static bool file_exists_w(const wchar_t *p) {
    DWORD attr = GetFileAttributesW(p);
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool vlc_find_dir(wchar_t *out_dir, size_t out_len) {
    wchar_t exe_path[SAISEI_MAX_PATH];
    GetModuleFileNameW(NULL, exe_path, SAISEI_MAX_PATH);
    wchar_t *slash = wcsrchr(exe_path, L'\\');
    if (slash) *slash = L'\0';

    wchar_t parent[SAISEI_MAX_PATH];
    wcsncpy_s(parent, SAISEI_MAX_PATH, exe_path, _TRUNCATE);
    wchar_t *ps = wcsrchr(parent, L'\\');
    if (ps) *ps = L'\0';

    wchar_t grand[SAISEI_MAX_PATH];
    wcsncpy_s(grand, SAISEI_MAX_PATH, parent, _TRUNCATE);
    wchar_t *gs = wcsrchr(grand, L'\\');
    if (gs) *gs = L'\0';

    wchar_t candidates[6][SAISEI_MAX_PATH];
    _snwprintf_s(candidates[0], SAISEI_MAX_PATH, _TRUNCATE, L"%s\\libvlc", exe_path);
    _snwprintf_s(candidates[1], SAISEI_MAX_PATH, _TRUNCATE, L"%s\\_internal\\libvlc", exe_path);
    _snwprintf_s(candidates[2], SAISEI_MAX_PATH, _TRUNCATE, L"%s\\libvlc", parent);
    _snwprintf_s(candidates[3], SAISEI_MAX_PATH, _TRUNCATE, L"%s\\libvlc", grand);
    wcsncpy_s(candidates[4], SAISEI_MAX_PATH, L"C:\\Program Files\\VideoLAN\\VLC", _TRUNCATE);
    wcsncpy_s(candidates[5], SAISEI_MAX_PATH, L"C:\\Program Files (x86)\\VideoLAN\\VLC", _TRUNCATE);

    for (int i = 0; i < 6; ++i) {
        wchar_t dll[SAISEI_MAX_PATH];
        _snwprintf_s(dll, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\libvlc.dll", candidates[i]);
        if (file_exists_w(dll)) {
            wcsncpy_s(out_dir, out_len, candidates[i], _TRUNCATE);
            return true;
        }
    }
    return false;
}

#define LOAD_SYM(field, name) do { FARPROC _p = GetProcAddress(v->dll, name); memcpy(&g_vlc.field, &_p, sizeof(_p)); } while (0)

static void on_vlc_end(const void *ev, void *data) {
    (void)ev;
    SaiseiVlc *v = (SaiseiVlc *)data;
    if (v && v->notify_hwnd && v->msg_ended) {
        PostMessageW(v->notify_hwnd, v->msg_ended, 0, 0);
    }
}

static void on_vlc_error(const void *ev, void *data) {
    (void)ev;
    SaiseiVlc *v = (SaiseiVlc *)data;
    if (v && v->notify_hwnd && v->msg_error) {
        PostMessageW(v->notify_hwnd, v->msg_error, 0, 0);
    }
}

bool vlc_engine_init(SaiseiVlc *v, HWND notify_hwnd, UINT msg_ended, UINT msg_error, bool hw_decode) {
    ZeroMemory(v, sizeof(*v));
    v->notify_hwnd = notify_hwnd;
    v->msg_ended = msg_ended;
    v->msg_error = msg_error;
    v->volume = 85;
    v->rate = 1.0f;
    v->eq_preset_idx = -1;

    wchar_t vlc_dir[SAISEI_MAX_PATH];
    if (!vlc_find_dir(vlc_dir, SAISEI_MAX_PATH)) {
        return false;
    }

    wchar_t plugins_dir[SAISEI_MAX_PATH];
    _snwprintf_s(plugins_dir, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\plugins", vlc_dir);
    SetEnvironmentVariableW(L"VLC_PLUGIN_PATH", plugins_dir);
    SetDllDirectoryW(vlc_dir);

    wchar_t core_dll[SAISEI_MAX_PATH], main_dll[SAISEI_MAX_PATH];
    _snwprintf_s(core_dll, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\libvlccore.dll", vlc_dir);
    _snwprintf_s(main_dll, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\libvlc.dll", vlc_dir);

    LoadLibraryW(core_dll);
    v->dll = LoadLibraryW(main_dll);
    if (!v->dll) return false;

    LOAD_SYM(get_version, "libvlc_get_version");
    LOAD_SYM(new_inst, "libvlc_new");
    LOAD_SYM(release_inst, "libvlc_release");
    LOAD_SYM(mp_new, "libvlc_media_player_new");
    LOAD_SYM(mp_release, "libvlc_media_player_release");
    LOAD_SYM(media_new_path, "libvlc_media_new_path");
    LOAD_SYM(media_new_location, "libvlc_media_new_location");
    LOAD_SYM(media_release, "libvlc_media_release");
    LOAD_SYM(mp_set_media, "libvlc_media_player_set_media");
    LOAD_SYM(mp_set_hwnd, "libvlc_media_player_set_hwnd");
    LOAD_SYM(mp_play, "libvlc_media_player_play");
    LOAD_SYM(mp_set_pause, "libvlc_media_player_set_pause");
    LOAD_SYM(mp_stop, "libvlc_media_player_stop");
    LOAD_SYM(mp_is_playing, "libvlc_media_player_is_playing");
    LOAD_SYM(mp_get_state, "libvlc_media_player_get_state");
    LOAD_SYM(mp_get_time, "libvlc_media_player_get_time");
    LOAD_SYM(mp_set_time, "libvlc_media_player_set_time");
    LOAD_SYM(mp_get_length, "libvlc_media_player_get_length");
    LOAD_SYM(mp_set_position, "libvlc_media_player_set_position");
    LOAD_SYM(audio_set_volume, "libvlc_audio_set_volume");
    LOAD_SYM(audio_get_volume, "libvlc_audio_get_volume");
    LOAD_SYM(audio_set_mute, "libvlc_audio_set_mute");
    LOAD_SYM(audio_get_mute, "libvlc_audio_get_mute");
    LOAD_SYM(mp_set_rate, "libvlc_media_player_set_rate");
    LOAD_SYM(mp_get_rate, "libvlc_media_player_get_rate");
    LOAD_SYM(video_set_aspect, "libvlc_video_set_aspect_ratio");
    LOAD_SYM(video_set_mouse, "libvlc_video_set_mouse_input");
    LOAD_SYM(video_set_key, "libvlc_video_set_key_input");
    LOAD_SYM(video_snapshot, "libvlc_video_take_snapshot");
    LOAD_SYM(video_get_size, "libvlc_video_get_size");
    LOAD_SYM(mp_get_fps, "libvlc_media_player_get_fps");
    LOAD_SYM(audio_get_tracks, "libvlc_audio_get_track_description");
    LOAD_SYM(audio_get_track, "libvlc_audio_get_track");
    LOAD_SYM(audio_set_track, "libvlc_audio_set_track");
    LOAD_SYM(spu_get_tracks, "libvlc_video_get_spu_description");
    LOAD_SYM(spu_get_track, "libvlc_video_get_spu");
    LOAD_SYM(spu_set_track, "libvlc_video_set_spu");
    LOAD_SYM(track_list_release, "libvlc_track_description_list_release");
    LOAD_SYM(mp_add_slave, "libvlc_media_player_add_slave");
    LOAD_SYM(mp_event_mgr, "libvlc_media_player_event_manager");
    LOAD_SYM(event_attach, "libvlc_event_attach");
    LOAD_SYM(eq_preset_count, "libvlc_audio_equalizer_get_preset_count");
    LOAD_SYM(eq_preset_name, "libvlc_audio_equalizer_get_preset_name");
    LOAD_SYM(eq_new_preset, "libvlc_audio_equalizer_new_from_preset");
    LOAD_SYM(eq_release, "libvlc_audio_equalizer_release");
    LOAD_SYM(mp_set_eq, "libvlc_media_player_set_equalizer");

    if (!g_vlc.new_inst || !g_vlc.mp_new) return false;

    const char *args[] = {
        "--no-video-title-show",
        "--no-snapshot-preview",
        "--quiet",
        "--network-caching=1200",
        "--file-caching=300",
        "--sub-autodetect-file",
        hw_decode ? "--avcodec-hw=any" : "--avcodec-hw=none"
    };

    v->inst = g_vlc.new_inst((int)(sizeof(args) / sizeof(args[0])), args);
    if (!v->inst) return false;

    v->mp = g_vlc.mp_new(v->inst);
    if (!v->mp) return false;

    if (g_vlc.get_version) {
        const char *ver = g_vlc.get_version();
        if (ver) strncpy_s(v->version_str, sizeof(v->version_str), ver, _TRUNCATE);
    }

    if (g_vlc.mp_event_mgr && g_vlc.event_attach) {
        libvlc_event_manager_t *em = g_vlc.mp_event_mgr(v->mp);
        if (em) {
            g_vlc.event_attach(em, libvlc_MediaPlayerEndReached, on_vlc_end, v);
            g_vlc.event_attach(em, libvlc_MediaPlayerEncounteredError, on_vlc_error, v);
        }
    }
    return true;
}

void vlc_engine_destroy(SaiseiVlc *v) {
    if (!v) return;
    if (v->mp) {
        if (g_vlc.mp_stop) g_vlc.mp_stop(v->mp);
        if (g_vlc.mp_release) g_vlc.mp_release(v->mp);
        v->mp = NULL;
    }
    if (v->media) {
        if (g_vlc.media_release) g_vlc.media_release(v->media);
        v->media = NULL;
    }
    if (v->eq) {
        if (g_vlc.eq_release) g_vlc.eq_release(v->eq);
        v->eq = NULL;
    }
    if (v->inst) {
        if (g_vlc.release_inst) g_vlc.release_inst(v->inst);
        v->inst = NULL;
    }
    if (v->dll) {
        FreeLibrary(v->dll);
        v->dll = NULL;
    }
}

void vlc_engine_set_hwnd(SaiseiVlc *v, HWND video_hwnd) {
    v->video_hwnd = video_hwnd;
    if (v->mp && g_vlc.mp_set_hwnd) {
        g_vlc.mp_set_hwnd(v->mp, (void *)video_hwnd);
    }
    if (v->mp && g_vlc.video_set_mouse) g_vlc.video_set_mouse(v->mp, 0);
    if (v->mp && g_vlc.video_set_key) g_vlc.video_set_key(v->mp, 0);
}

bool vlc_engine_play_target(SaiseiVlc *v, const wchar_t *target) {
    if (!v || !v->inst || !v->mp || !target || !target[0]) return false;

    char *utf8 = saisei_wide_to_utf8(target);
    if (!utf8) return false;

    libvlc_media_t *m = NULL;
    if (saisei_is_stream_url(target)) {
        m = g_vlc.media_new_location(v->inst, utf8);
    } else {
        m = g_vlc.media_new_path(v->inst, utf8);
    }
    free(utf8);
    if (!m) return false;

    if (v->media && g_vlc.media_release) g_vlc.media_release(v->media);
    v->media = m;
    g_vlc.mp_set_media(v->mp, m);

    if (v->video_hwnd) vlc_engine_set_hwnd(v, v->video_hwnd);

    int rc = g_vlc.mp_play(v->mp);
    if (rc != 0) return false;

    wcsncpy_s(v->current_target, SAISEI_MAX_PATH, target, _TRUNCATE);
    saisei_display_title(target, v->current_title, 256);
    v->audio_only = (!saisei_is_stream_url(target)) && saisei_is_audio_ext(target);
    v->has_media = true;

    vlc_engine_set_volume(v, v->volume);
    vlc_engine_set_mute(v, v->muted);
    if (v->rate != 1.0f) vlc_engine_set_rate(v, v->rate);
    if (v->aspect_idx > 0) vlc_engine_set_aspect(v, v->aspect_idx);
    if (v->eq_preset_idx >= 0) vlc_engine_set_eq_preset(v, v->eq_preset_idx);
    return true;
}

void vlc_engine_toggle_pause(SaiseiVlc *v) {
    if (!v || !v->mp) return;
    if (g_vlc.mp_is_playing(v->mp)) {
        g_vlc.mp_set_pause(v->mp, 1);
    } else {
        libvlc_state_t st = g_vlc.mp_get_state(v->mp);
        if ((st == libvlc_Ended || st == libvlc_Stopped) && v->current_target[0]) {
            vlc_engine_play_target(v, v->current_target);
        } else {
            g_vlc.mp_play(v->mp);
        }
    }
}

void vlc_engine_stop(SaiseiVlc *v) {
    if (!v || !v->mp) return;
    g_vlc.mp_stop(v->mp);
    v->has_media = false;
    v->current_title[0] = L'\0';
}

bool vlc_engine_is_playing(SaiseiVlc *v) {
    return (v && v->mp && g_vlc.mp_is_playing) ? (g_vlc.mp_is_playing(v->mp) != 0) : false;
}

libvlc_state_t vlc_engine_get_state(SaiseiVlc *v) {
    return (v && v->mp && g_vlc.mp_get_state) ? g_vlc.mp_get_state(v->mp) : libvlc_Stopped;
}

int64_t vlc_engine_get_time(SaiseiVlc *v) {
    if (!v || !v->mp || !g_vlc.mp_get_time) return 0;
    int64_t t = g_vlc.mp_get_time(v->mp);
    return t > 0 ? t : 0;
}

int64_t vlc_engine_get_length(SaiseiVlc *v) {
    if (!v || !v->mp || !g_vlc.mp_get_length) return 0;
    int64_t d = g_vlc.mp_get_length(v->mp);
    return d > 0 ? d : 0;
}

void vlc_engine_seek_ms(SaiseiVlc *v, int64_t ms) {
    if (!v || !v->mp || !g_vlc.mp_set_time) return;
    int64_t dur = vlc_engine_get_length(v);
    if (ms < 0) ms = 0;
    if (dur > 0 && ms > dur) ms = dur;
    g_vlc.mp_set_time(v->mp, ms);
}

void vlc_engine_seek_ratio(SaiseiVlc *v, float ratio) {
    if (!v || !v->mp) return;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    int64_t dur = vlc_engine_get_length(v);
    if (dur > 0) {
        vlc_engine_seek_ms(v, (int64_t)(ratio * (double)dur));
    } else if (g_vlc.mp_set_position) {
        g_vlc.mp_set_position(v->mp, ratio);
    }
}

int64_t vlc_engine_skip_seconds(SaiseiVlc *v, int delta_sec) {
    int64_t cur = vlc_engine_get_time(v);
    int64_t target = cur + (int64_t)delta_sec * 1000;
    int64_t dur = vlc_engine_get_length(v);
    if (target < 0) target = 0;
    if (dur > 0 && target > dur) target = dur;
    vlc_engine_seek_ms(v, target);
    return target;
}

int vlc_engine_set_volume(SaiseiVlc *v, int vol) {
    if (vol < 0) vol = 0;
    if (vol > 150) vol = 150;
    v->volume = vol;
    if (v->mp && g_vlc.audio_set_volume) {
        g_vlc.audio_set_volume(v->mp, vol);
    }
    if (vol > 0 && v->muted) {
        vlc_engine_set_mute(v, false);
    }
    return v->volume;
}

bool vlc_engine_set_mute(SaiseiVlc *v, bool muted) {
    v->muted = muted;
    if (v->mp && g_vlc.audio_set_mute) {
        g_vlc.audio_set_mute(v->mp, muted ? 1 : 0);
    }
    return v->muted;
}

float vlc_engine_set_rate(SaiseiVlc *v, float rate) {
    if (rate < 0.25f) rate = 0.25f;
    if (rate > 4.0f) rate = 4.0f;
    v->rate = rate;
    if (v->mp && g_vlc.mp_set_rate) {
        g_vlc.mp_set_rate(v->mp, rate);
    }
    return v->rate;
}

void vlc_engine_set_aspect(SaiseiVlc *v, int aspect_idx) {
    if (aspect_idx < 0 || aspect_idx >= SAISEI_ASPECT_COUNT) aspect_idx = 0;
    v->aspect_idx = aspect_idx;
    if (v->mp && g_vlc.video_set_aspect) {
        g_vlc.video_set_aspect(v->mp, SAISEI_ASPECT_VALUES[aspect_idx]);
    }
}

static int copy_tracks(libvlc_track_description_t *head, SaiseiTrackItem *items, int max_items) {
    int count = 0;
    for (libvlc_track_description_t *cur = head; cur && count < max_items; cur = cur->p_next) {
        items[count].id = cur->i_id;
        wchar_t *wname = cur->psz_name ? saisei_utf8_to_wide(cur->psz_name) : NULL;
        if (wname) {
            wcsncpy_s(items[count].name, 128, wname, _TRUNCATE);
            free(wname);
        } else {
            _snwprintf_s(items[count].name, 128, _TRUNCATE, L"Track %d", cur->i_id);
        }
        count++;
    }
    if (head && g_vlc.track_list_release) g_vlc.track_list_release(head);
    return count;
}

int vlc_engine_get_audio_tracks(SaiseiVlc *v, SaiseiTrackItem *items, int max_items, int *cur_id) {
    if (cur_id) *cur_id = -1;
    if (!v || !v->mp || !g_vlc.audio_get_tracks) return 0;
    if (cur_id && g_vlc.audio_get_track) *cur_id = g_vlc.audio_get_track(v->mp);
    return copy_tracks(g_vlc.audio_get_tracks(v->mp), items, max_items);
}

void vlc_engine_set_audio_track(SaiseiVlc *v, int track_id) {
    if (v && v->mp && g_vlc.audio_set_track) g_vlc.audio_set_track(v->mp, track_id);
}

int vlc_engine_get_subtitle_tracks(SaiseiVlc *v, SaiseiTrackItem *items, int max_items, int *cur_id) {
    if (cur_id) *cur_id = -1;
    if (!v || !v->mp || !g_vlc.spu_get_tracks) return 0;
    if (cur_id && g_vlc.spu_get_track) *cur_id = g_vlc.spu_get_track(v->mp);
    return copy_tracks(g_vlc.spu_get_tracks(v->mp), items, max_items);
}

void vlc_engine_set_subtitle_track(SaiseiVlc *v, int track_id) {
    if (v && v->mp && g_vlc.spu_set_track) g_vlc.spu_set_track(v->mp, track_id);
}

bool vlc_engine_load_external_subtitle(SaiseiVlc *v, const wchar_t *sub_path) {
    if (!v || !v->mp || !g_vlc.mp_add_slave || !sub_path) return false;
    wchar_t uri[SAISEI_MAX_PATH + 16];
    wcsncpy_s(uri, SAISEI_MAX_PATH + 16, L"file:///", _TRUNCATE);
    size_t len = wcslen(uri);
    for (const wchar_t *p = sub_path; *p && len + 4 < SAISEI_MAX_PATH + 16; ++p) {
        if (*p == L'\\') {
            uri[len++] = L'/';
        } else if (*p == L' ') {
            uri[len++] = L'%'; uri[len++] = L'2'; uri[len++] = L'0';
        } else {
            uri[len++] = *p;
        }
    }
    uri[len] = L'\0';
    char *utf8 = saisei_wide_to_utf8(uri);
    if (!utf8) return false;
    int rc = g_vlc.mp_add_slave(v->mp, libvlc_media_slave_type_subtitle, utf8, true);
    free(utf8);
    return rc == 0;
}

bool vlc_engine_take_snapshot(SaiseiVlc *v, wchar_t *saved_path, size_t path_len) {
    if (!v || !v->mp || !g_vlc.video_snapshot || !v->has_media) return false;
    wchar_t *pic_dir = NULL;
    wchar_t out_dir[SAISEI_MAX_PATH];
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Pictures, 0, NULL, &pic_dir)) && pic_dir) {
        _snwprintf_s(out_dir, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\Saisei", pic_dir);
        CoTaskMemFree(pic_dir);
    } else {
        wcsncpy_s(out_dir, SAISEI_MAX_PATH, L".\\Snapshots", _TRUNCATE);
    }
    CreateDirectoryW(out_dir, NULL);

    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t dest[SAISEI_MAX_PATH];
    _snwprintf_s(dest, SAISEI_MAX_PATH, _TRUNCATE,
                 L"%s\\Saisei_%04d%02d%02d_%02d%02d%02d.png",
                 out_dir, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    char *utf8 = saisei_wide_to_utf8(dest);
    if (!utf8) return false;
    int rc = g_vlc.video_snapshot(v->mp, 0, utf8, 0, 0);
    free(utf8);
    if (rc == 0) {
        if (saved_path) wcsncpy_s(saved_path, path_len, dest, _TRUNCATE);
        return true;
    }
    return false;
}

void vlc_engine_get_video_info(SaiseiVlc *v, unsigned *w, unsigned *h, float *fps) {
    if (w) *w = 0;
    if (h) *h = 0;
    if (fps) *fps = 0.0f;
    if (!v || !v->mp) return;
    if (g_vlc.video_get_size && w && h) g_vlc.video_get_size(v->mp, 0, w, h);
    if (g_vlc.mp_get_fps && fps) *fps = g_vlc.mp_get_fps(v->mp);
}

int vlc_engine_get_eq_preset_count(SaiseiVlc *v) {
    (void)v;
    return g_vlc.eq_preset_count ? (int)g_vlc.eq_preset_count() : 0;
}

bool vlc_engine_get_eq_preset_name(SaiseiVlc *v, int idx, wchar_t *buf, size_t buf_len) {
    (void)v;
    if (!g_vlc.eq_preset_name || idx < 0) return false;
    const char *name = g_vlc.eq_preset_name((unsigned)idx);
    if (!name) return false;
    wchar_t *w = saisei_utf8_to_wide(name);
    if (!w) return false;
    wcsncpy_s(buf, buf_len, w, _TRUNCATE);
    free(w);
    return true;
}

void vlc_engine_set_eq_preset(SaiseiVlc *v, int preset_idx) {
    if (!v || !v->mp || !g_vlc.mp_set_eq) return;
    v->eq_preset_idx = preset_idx;
    if (v->eq && g_vlc.eq_release) {
        g_vlc.eq_release(v->eq);
        v->eq = NULL;
    }
    if (preset_idx < 0 || !g_vlc.eq_new_preset) {
        g_vlc.mp_set_eq(v->mp, NULL);
        return;
    }
    v->eq = g_vlc.eq_new_preset((unsigned)preset_idx);
    if (v->eq) g_vlc.mp_set_eq(v->mp, v->eq);
}
