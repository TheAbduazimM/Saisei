#ifndef SAISEI_UI_DIALOGS_H
#define SAISEI_UI_DIALOGS_H

#include "common.h"
#include "vlc_loader.h"

bool dialog_prompt_stream_url(HWND owner, bool is_dark, wchar_t *out_url, size_t out_len);
void dialog_show_media_info(HWND owner, SaiseiVlc *vlc);
void dialog_show_shortcuts(HWND owner);

#endif /* SAISEI_UI_DIALOGS_H */
