#ifndef SAISEI_COMMON_H
#define SAISEI_COMMON_H

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define SAISEI_APP_NAME        L"Saisei"
#define SAISEI_PUBLISHER       L"abdfiles"
#define SAISEI_VERSION         L"1.0.0"
#define SAISEI_EXE_NAME        L"Saisei.exe"
#define SAISEI_UNINST_NAME     L"UninstallSaisei.exe"
#define SAISEI_PROG_ID         L"Saisei.Media"
#define SAISEI_CAP_KEY         L"Software\\abdfiles\\Saisei\\Capabilities"
#define SAISEI_UNINST_KEY      L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Saisei"
#define SAISEI_APP_USER_MODEL  L"AbdFiles.Saisei.Windows11.1"
#define SAISEI_WND_CLASS       L"SaiseiMainWindowClass_v1"
#define SAISEI_IPC_MAGIC       0x53414953u /* 'SAIS' */

#define SAISEI_MAX_PATH        2048

/* Media format classification */
bool saisei_is_video_ext(const wchar_t *path);
bool saisei_is_audio_ext(const wchar_t *path);
bool saisei_is_media_ext(const wchar_t *path);
bool saisei_is_subtitle_ext(const wchar_t *path);
bool saisei_is_playlist_ext(const wchar_t *path);
bool saisei_is_stream_url(const wchar_t *target);

/* Formatting & string helpers */
void saisei_format_duration(int64_t ms, wchar_t *buf, size_t buf_len);
void saisei_display_title(const wchar_t *target, wchar_t *buf, size_t buf_len);
char *saisei_wide_to_utf8(const wchar_t *wstr);
wchar_t *saisei_utf8_to_wide(const char *utf8);
void saisei_get_default_install_dir(wchar_t *buf, size_t buf_len);

/* Master list of extensions registered for Windows 11 Default Apps */
extern const wchar_t *const SAISEI_ALL_EXTENSIONS[];
extern const size_t SAISEI_ALL_EXTENSIONS_COUNT;

#endif /* SAISEI_COMMON_H */
