#ifndef SAISEI_VLC_LOADER_H
#define SAISEI_VLC_LOADER_H

#include "common.h"

typedef struct libvlc_instance_t libvlc_instance_t;
typedef struct libvlc_media_t libvlc_media_t;
typedef struct libvlc_media_player_t libvlc_media_player_t;
typedef struct libvlc_event_manager_t libvlc_event_manager_t;
typedef struct libvlc_equalizer_t libvlc_equalizer_t;

typedef struct libvlc_track_description_t {
    int i_id;
    char *psz_name;
    struct libvlc_track_description_t *p_next;
} libvlc_track_description_t;

typedef enum libvlc_state_t {
    libvlc_NothingSpecial = 0,
    libvlc_Opening = 1,
    libvlc_Buffering = 2,
    libvlc_Playing = 3,
    libvlc_Paused = 4,
    libvlc_Stopped = 5,
    libvlc_Ended = 6,
    libvlc_Error = 7
} libvlc_state_t;

typedef enum libvlc_media_slave_type_t {
    libvlc_media_slave_type_subtitle = 0,
    libvlc_media_slave_type_audio = 1
} libvlc_media_slave_type_t;

enum {
    libvlc_MediaPlayerEndReached = 0x109,
    libvlc_MediaPlayerEncounteredError = 0x10A
};

typedef void (*libvlc_callback_t)(const void *p_event, void *p_data);

typedef struct SaiseiTrackItem {
    int id;
    wchar_t name[128];
} SaiseiTrackItem;

typedef struct SaiseiVlc {
    HMODULE dll;
    libvlc_instance_t *inst;
    libvlc_media_player_t *mp;
    libvlc_media_t *media;
    libvlc_equalizer_t *eq;

    HWND video_hwnd;
    HWND notify_hwnd;
    UINT msg_ended;
    UINT msg_error;

    wchar_t current_target[SAISEI_MAX_PATH];
    wchar_t current_title[256];
    char version_str[64];

    int volume;
    bool muted;
    float rate;
    int aspect_idx;
    int eq_preset_idx; /* -1 = off, >= 0 = preset */
    bool audio_only;
    bool has_media;
} SaiseiVlc;

extern const wchar_t *const SAISEI_ASPECT_LABELS[];
extern const char *const SAISEI_ASPECT_VALUES[];
extern const int SAISEI_ASPECT_COUNT;

extern const float SAISEI_SPEEDS[];
extern const int SAISEI_SPEED_COUNT;

bool vlc_find_dir(wchar_t *out_dir, size_t out_len);
bool vlc_engine_init(SaiseiVlc *v, HWND notify_hwnd, UINT msg_ended, UINT msg_error, bool hw_decode);
void vlc_engine_destroy(SaiseiVlc *v);

void vlc_engine_set_hwnd(SaiseiVlc *v, HWND video_hwnd);
bool vlc_engine_play_target(SaiseiVlc *v, const wchar_t *target);
void vlc_engine_toggle_pause(SaiseiVlc *v);
void vlc_engine_stop(SaiseiVlc *v);
bool vlc_engine_is_playing(SaiseiVlc *v);
libvlc_state_t vlc_engine_get_state(SaiseiVlc *v);

int64_t vlc_engine_get_time(SaiseiVlc *v);
int64_t vlc_engine_get_length(SaiseiVlc *v);
void vlc_engine_seek_ms(SaiseiVlc *v, int64_t ms);
void vlc_engine_seek_ratio(SaiseiVlc *v, float ratio);
int64_t vlc_engine_skip_seconds(SaiseiVlc *v, int delta_sec);

int vlc_engine_set_volume(SaiseiVlc *v, int vol);
bool vlc_engine_set_mute(SaiseiVlc *v, bool muted);
float vlc_engine_set_rate(SaiseiVlc *v, float rate);
void vlc_engine_set_aspect(SaiseiVlc *v, int aspect_idx);

int vlc_engine_get_audio_tracks(SaiseiVlc *v, SaiseiTrackItem *items, int max_items, int *cur_id);
void vlc_engine_set_audio_track(SaiseiVlc *v, int track_id);
int vlc_engine_get_subtitle_tracks(SaiseiVlc *v, SaiseiTrackItem *items, int max_items, int *cur_id);
void vlc_engine_set_subtitle_track(SaiseiVlc *v, int track_id);
bool vlc_engine_load_external_subtitle(SaiseiVlc *v, const wchar_t *sub_path);

bool vlc_engine_take_snapshot(SaiseiVlc *v, wchar_t *saved_path, size_t path_len);
void vlc_engine_get_video_info(SaiseiVlc *v, unsigned *w, unsigned *h, float *fps);

int vlc_engine_get_eq_preset_count(SaiseiVlc *v);
bool vlc_engine_get_eq_preset_name(SaiseiVlc *v, int idx, wchar_t *buf, size_t buf_len);
void vlc_engine_set_eq_preset(SaiseiVlc *v, int preset_idx);

#endif /* SAISEI_VLC_LOADER_H */
