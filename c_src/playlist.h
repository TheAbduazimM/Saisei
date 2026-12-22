#ifndef SAISEI_PLAYLIST_H
#define SAISEI_PLAYLIST_H

#include "common.h"

typedef enum SaiseiRepeatMode {
    REPEAT_NONE = 0,
    REPEAT_ALL  = 1,
    REPEAT_ONE  = 2
} SaiseiRepeatMode;

typedef struct SaiseiPlaylistItem {
    wchar_t target[SAISEI_MAX_PATH];
    wchar_t title[256];
    int64_t duration_ms;
} SaiseiPlaylistItem;

typedef struct SaiseiPlaylist {
    SaiseiPlaylistItem *items;
    int count;
    int capacity;
    int current_index;
    SaiseiRepeatMode repeat_mode;
    bool shuffle;
} SaiseiPlaylist;

void playlist_init(SaiseiPlaylist *pl);
void playlist_free(SaiseiPlaylist *pl);
void playlist_clear(SaiseiPlaylist *pl);

int playlist_add_target(SaiseiPlaylist *pl, const wchar_t *target);
int playlist_add_folder(SaiseiPlaylist *pl, const wchar_t *folder);
int playlist_add_m3u(SaiseiPlaylist *pl, const wchar_t *m3u_path);
bool playlist_remove_at(SaiseiPlaylist *pl, int index);

const SaiseiPlaylistItem *playlist_current(const SaiseiPlaylist *pl);
int playlist_next_index(const SaiseiPlaylist *pl, bool auto_advance);
int playlist_prev_index(const SaiseiPlaylist *pl);

#endif /* SAISEI_PLAYLIST_H */
