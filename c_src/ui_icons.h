#ifndef SAISEI_UI_ICONS_H
#define SAISEI_UI_ICONS_H

#include "gdiplus_c.h"

typedef enum SaiseiIconId {
    ICON_APP_LOGO = 0,
    ICON_PLAY,
    ICON_PAUSE,
    ICON_PREV,
    ICON_NEXT,
    ICON_SKIP_BACK,
    ICON_SKIP_FWD,
    ICON_VOL_HIGH,
    ICON_VOL_LOW,
    ICON_VOL_MUTE,
    ICON_SHUFFLE,
    ICON_REPEAT,
    ICON_REPEAT_ONE,
    ICON_SUBTITLES,
    ICON_AUDIO,
    ICON_PLAYLIST,
    ICON_MINI,
    ICON_MORE,
    ICON_FULLSCREEN,
    ICON_FULLSCREEN_EXIT,
    ICON_OPEN_FILE,
    ICON_STREAM,
    ICON_PIN,
    ICON_SUN,
    ICON_MOON,
    ICON_ADD,
    ICON_TRASH,
    ICON_WIN_MIN,
    ICON_WIN_MAX,
    ICON_WIN_RESTORE,
    ICON_WIN_CLOSE
} SaiseiIconId;

void ui_draw_icon(GpGraphics *g, SaiseiIconId id, REAL cx, REAL cy, REAL size, ARGB color, ARGB alt_color);

#endif /* SAISEI_UI_ICONS_H */
