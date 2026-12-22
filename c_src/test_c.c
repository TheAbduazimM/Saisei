/* Native C11 automated unit & integration tests for Saisei */

#include "common.h"
#include "playlist.h"
#include "vlc_loader.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void test_formats_and_paths(void) {
    assert(saisei_is_video_ext(L"movie.mkv"));
    assert(saisei_is_video_ext(L"clip.MP4"));
    assert(saisei_is_video_ext(L"clip.y4m"));
    assert(saisei_is_audio_ext(L"track.flac"));
    assert(saisei_is_audio_ext(L"voice.opus"));
    assert(saisei_is_subtitle_ext(L"subs.srt"));
    assert(saisei_is_subtitle_ext(L"anime.ass"));
    assert(saisei_is_stream_url(L"https://cdn.example.com/live.m3u8"));
    assert(saisei_is_stream_url(L"rtsp://192.168.1.2/stream"));
    assert(!saisei_is_stream_url(L"C:\\Videos\\sample.mp4"));

    wchar_t buf[128];
    saisei_format_duration(0, buf, 128);
    assert(wcscmp(buf, L"0:00") == 0);
    saisei_format_duration(65000, buf, 128);
    assert(wcscmp(buf, L"1:05") == 0);
    saisei_format_duration(3661000, buf, 128);
    assert(wcscmp(buf, L"1:01:01") == 0);

    saisei_display_title(L"C:\\Movies\\Dune.Part.Two.mkv", buf, 128);
    assert(wcscmp(buf, L"Dune.Part.Two") == 0);

    wchar_t def_dir[SAISEI_MAX_PATH];
    saisei_get_default_install_dir(def_dir, SAISEI_MAX_PATH);
    assert(wcsstr(def_dir, L"\\abdfiles\\Saisei") != NULL);
    wprintf(L"[PASS] Formats, titles, and default install path (%s)\n", def_dir);
}

static void test_playlist_logic(void) {
    SaiseiPlaylist pl;
    playlist_init(&pl);
    assert(playlist_add_target(&pl, L"C:\\v\\ep1.mp4") == 0);
    assert(playlist_add_target(&pl, L"C:\\v\\ep2.mkv") == 1);
    assert(playlist_add_target(&pl, L"C:\\v\\ep3.webm") == 2);
    assert(pl.count == 3);

    pl.current_index = 2;
    pl.repeat_mode = REPEAT_NONE;
    assert(playlist_next_index(&pl, true) == -1);
    pl.repeat_mode = REPEAT_ALL;
    assert(playlist_next_index(&pl, true) == 0);
    pl.repeat_mode = REPEAT_ONE;
    assert(playlist_next_index(&pl, true) == 2);

    assert(playlist_remove_at(&pl, 1));
    assert(pl.count == 2);
    playlist_free(&pl);
    wprintf(L"[PASS] Playlist management, repeat modes, and removal\n");
}

static void test_vlc_loader_live(void) {
    SaiseiVlc vlc;
    assert(vlc_engine_init(&vlc, NULL, 0, 0, true));
    assert(vlc.version_str[0] != '\0');
    assert(vlc_engine_get_eq_preset_count(&vlc) >= 10);
    assert(vlc_engine_set_volume(&vlc, 75) == 75);
    assert(vlc_engine_set_rate(&vlc, 1.5f) == 1.5f);
    printf("[PASS] Dynamic libVLC C loader initialized: %s (EQ presets: %d)\n",
           vlc.version_str, vlc_engine_get_eq_preset_count(&vlc));
    vlc_engine_destroy(&vlc);
}

int wmain(void) {
    test_formats_and_paths();
    test_playlist_logic();
    test_vlc_loader_live();
    wprintf(L"ALL C TESTS PASSED!\n");
    return 0;
}
