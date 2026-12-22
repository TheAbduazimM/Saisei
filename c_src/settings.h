#ifndef SAISEI_SETTINGS_H
#define SAISEI_SETTINGS_H

#include "common.h"
#include "win11_dwm.h"
#include "playlist.h"

typedef struct SaiseiSettings {
    SaiseiThemeMode theme_mode;
    SaiseiBackdropMode backdrop_mode;
    int volume;
    bool muted;
    float rate;
    SaiseiRepeatMode repeat_mode;
    bool shuffle;
    bool hw_decode;
    bool show_remaining;
    bool drawer_visible;
    int window_w;
    int window_h;
    wchar_t last_dir[SAISEI_MAX_PATH];
} SaiseiSettings;

void settings_defaults(SaiseiSettings *s);
void settings_load(SaiseiSettings *s);
void settings_save(const SaiseiSettings *s);

#endif /* SAISEI_SETTINGS_H */
