#include "playlist.h"
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void playlist_init(SaiseiPlaylist *pl) {
    ZeroMemory(pl, sizeof(*pl));
    pl->current_index = -1;
}

void playlist_free(SaiseiPlaylist *pl) {
    if (pl && pl->items) {
        free(pl->items);
        pl->items = NULL;
    }
    if (pl) {
        pl->count = 0;
        pl->capacity = 0;
        pl->current_index = -1;
    }
}

void playlist_clear(SaiseiPlaylist *pl) {
    pl->count = 0;
    pl->current_index = -1;
}

static int append_raw_item(SaiseiPlaylist *pl, const wchar_t *target) {
    if (!target || !target[0]) return -1;
    if (pl->count >= pl->capacity) {
        int new_cap = pl->capacity == 0 ? 32 : pl->capacity * 2;
        SaiseiPlaylistItem *grown = (SaiseiPlaylistItem *)realloc(
            pl->items, (size_t)new_cap * sizeof(SaiseiPlaylistItem));
        if (!grown) return -1;
        pl->items = grown;
        pl->capacity = new_cap;
    }
    SaiseiPlaylistItem *it = &pl->items[pl->count];
    ZeroMemory(it, sizeof(*it));
    wcsncpy_s(it->target, SAISEI_MAX_PATH, target, _TRUNCATE);
    saisei_display_title(target, it->title, 256);
    return pl->count++;
}

static int cmp_wide_logical(const void *a, const void *b) {
    const wchar_t *sa = *(const wchar_t *const *)a;
    const wchar_t *sb = *(const wchar_t *const *)b;
    return StrCmpLogicalW(sa, sb);
}

int playlist_add_folder(SaiseiPlaylist *pl, const wchar_t *folder) {
    if (!folder || !folder[0]) return -1;
    wchar_t pattern[SAISEI_MAX_PATH];
    _snwprintf_s(pattern, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\*", folder);

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return -1;

    wchar_t **names = NULL;
    int n_count = 0, n_cap = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (!saisei_is_media_ext(fd.cFileName)) continue;
        if (n_count >= n_cap) {
            int nc = n_cap == 0 ? 64 : n_cap * 2;
            wchar_t **g = (wchar_t **)realloc(names, (size_t)nc * sizeof(wchar_t *));
            if (!g) break;
            names = g;
            n_cap = nc;
        }
        names[n_count++] = _wcsdup(fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);

    if (n_count > 1) {
        qsort(names, (size_t)n_count, sizeof(wchar_t *), cmp_wide_logical);
    }

    int first_idx = -1;
    for (int i = 0; i < n_count; ++i) {
        wchar_t full[SAISEI_MAX_PATH];
        _snwprintf_s(full, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", folder, names[i]);
        int idx = append_raw_item(pl, full);
        if (first_idx < 0) first_idx = idx;
        free(names[i]);
    }
    free(names);
    return first_idx;
}

int playlist_add_m3u(SaiseiPlaylist *pl, const wchar_t *m3u_path) {
    FILE *fp = NULL;
    if (_wfopen_s(&fp, m3u_path, L"rb") != 0 || !fp) return -1;

    wchar_t base_dir[SAISEI_MAX_PATH];
    wcsncpy_s(base_dir, SAISEI_MAX_PATH, m3u_path, _TRUNCATE);
    wchar_t *sl = wcsrchr(base_dir, L'\\');
    if (sl) *sl = L'\0';

    int first_idx = -1;
    char line[2048];
    while (fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n' || line[len - 1] == ' ')) {
            line[--len] = '\0';
        }
        char *p = line;
        /* Strip UTF-8 BOM if present */
        if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) {
            p += 3;
        }
        if (!p[0] || p[0] == '#') continue;

        wchar_t *wentry = saisei_utf8_to_wide(p);
        if (!wentry) continue;

        int idx = -1;
        if (saisei_is_stream_url(wentry) || (wcslen(wentry) > 2 && wentry[1] == L':')) {
            idx = append_raw_item(pl, wentry);
        } else {
            wchar_t full[SAISEI_MAX_PATH];
            _snwprintf_s(full, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", base_dir, wentry);
            idx = append_raw_item(pl, full);
        }
        if (first_idx < 0) first_idx = idx;
        free(wentry);
    }
    fclose(fp);
    return first_idx;
}

int playlist_add_target(SaiseiPlaylist *pl, const wchar_t *target) {
    if (!target || !target[0]) return -1;
    if (!saisei_is_stream_url(target)) {
        DWORD attr = GetFileAttributesW(target);
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            return playlist_add_folder(pl, target);
        }
        if (saisei_is_playlist_ext(target)) {
            return playlist_add_m3u(pl, target);
        }
    }
    return append_raw_item(pl, target);
}

bool playlist_remove_at(SaiseiPlaylist *pl, int index) {
    if (index < 0 || index >= pl->count) return false;
    for (int i = index; i + 1 < pl->count; ++i) {
        pl->items[i] = pl->items[i + 1];
    }
    pl->count--;
    if (pl->count == 0) {
        pl->current_index = -1;
    } else if (index < pl->current_index) {
        pl->current_index--;
    } else if (index == pl->current_index && pl->current_index >= pl->count) {
        pl->current_index = pl->count - 1;
    }
    return true;
}

const SaiseiPlaylistItem *playlist_current(const SaiseiPlaylist *pl) {
    if (pl->current_index >= 0 && pl->current_index < pl->count) {
        return &pl->items[pl->current_index];
    }
    return NULL;
}

int playlist_next_index(const SaiseiPlaylist *pl, bool auto_advance) {
    if (pl->count <= 0) return -1;
    if (auto_advance && pl->repeat_mode == REPEAT_ONE) {
        return pl->current_index >= 0 ? pl->current_index : 0;
    }
    if (pl->shuffle && pl->count > 1) {
        int r = rand() % (pl->count - 1);
        return r >= pl->current_index ? r + 1 : r;
    }
    int nxt = pl->current_index + 1;
    if (nxt < pl->count) return nxt;
    if (pl->repeat_mode == REPEAT_ALL || !auto_advance) return 0;
    return -1;
}

int playlist_prev_index(const SaiseiPlaylist *pl) {
    if (pl->count <= 0) return -1;
    int prv = pl->current_index - 1;
    if (prv >= 0) return prv;
    return pl->count - 1;
}
