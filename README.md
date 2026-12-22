# Saisei — Native C11 Windows 11 Fluent Media Player

**Saisei** (by **abdfiles**) is a lightweight, native **C11 + Win32 + GDI+ + DWM** Windows 11 Fluent Design video and audio player powered by **libVLC 3.0.24**. It opens virtually every video, audio, playlist, and network stream format out of the box with zero Python, Electron, or Qt runtime overhead.

## Download

Grab the latest Windows 11 installer (`SaiseiSetup.exe`) from the [Releases](https://github.com/TheAbduazimM/Saisei/releases) page.

What `SaiseiSetup.exe` does:
- Installs **Saisei** by default to **`C:\Program Files\abdfiles\Saisei`** (customizable destination folder; prompts for Windows UAC elevation).
- Unpacks native C `Saisei.exe`, `UninstallSaisei.exe`, and all 522 official **libVLC 3.0.24** codecs/plugins.
- Registers **Saisei** (`Saisei.Media`, `Software\RegisteredApplications\Saisei`, and `OpenWithProgids`) for **`.mp4`**, `.mkv`, `.avi`, `.mov`, `.webm`, `.flac`, `.mp3`, `.opus`, and 75+ formats across `HKLM` and `HKCU`.
- Creates **Start Menu** & **Desktop** shortcuts, adds **Saisei** to **Windows Settings → Apps → Installed apps**, and opens **Windows 11 Default Apps Settings** straight to **Saisei** so you can set it as your default `.mp4` player in one click.

## Highlights

- **Tiny & Fast (Pure C11):**
  - `Saisei.exe`: **~296 KB** (+ `libvlc/`)
  - `UninstallSaisei.exe`: **~175 KB**
  - `SaiseiSetup.exe`: **48.5 MB** (single-file installer with all libVLC codecs embedded)
  - Cold launch to visible window: **~400–500 ms**
  - Single-instance `WM_COPYDATA` handoff when opening another file: **~46 ms**
- **All Formats via libVLC 3.0.24:** MKV, MP4, AVI, MOV, WEBM, WMV, FLV, TS/M2TS, VOB, HEVC/H.265, AV1, FLAC, MP3, OPUS, WAV, AAC, M3U/M3U8 playlists, and network streams (HTTP/HTTPS, HLS, DASH, RTSP, RTMP, UDP).
- **Authentic Windows 11 Fluent Design:**
  - Native DWM **Mica**, **Mica Alt**, and **Acrylic** backdrops (`DWMWA_SYSTEMBACKDROP_TYPE`), rounded window corners (`DWMWCP_ROUND`), borderless custom title bar with native Aero Snap and edge resizing.
  - Matches your live Windows 11 System Accent Color and Dark/Light mode.
  - Dual-ring Fluent seek & volume sliders with floating hover timestamp tooltip.
  - Full Dark & Light owner-drawn Fluent dialogs and Setup Wizard.
- **Playback Features:**
  - Hardware Direct3D11/DXVA2 decoding, playback speed (`0.25x`–`4x`), volume boost up to `150%`, aspect ratio switching, audio/subtitle track menus, external subtitle loading (`.srt`, `.ass`, `.ssa`, `.vtt`, `.sub`), 18 VLC equalizer presets, video snapshots (`~/Pictures/Saisei`), Always-on-Top Mini Player, collapsible Play Queue drawer with natural sorting (`StrCmpLogicalW`), and drag-and-drop.
  - Zero-airspace `WS_EX_LAYERED` floating OSD feedback pill and auto-hiding Fullscreen Glass HUD.

## Keyboard & Mouse Shortcuts

| Shortcut | Action |
|---|---|
| `Space` / Click Video | Play / Pause |
| `F` / `F11` / Double-Click | Toggle Fullscreen |
| `Esc` | Exit Fullscreen |
| `Left` / `Right` | Seek -5s / +5s (`Shift` for ±30s) |
| `J` / `L` | Seek -10s / +10s |
| `Up` / `Down` / Mouse Wheel | Volume ±5% (up to 150%) |
| `M` | Mute / Unmute |
| `[` / `]` / `Backspace` | Slower / Faster / Reset 1.0x |
| `N` / `P` | Next / Previous in Queue |
| `V` / `B` / `A` | Cycle Subtitle / Audio / Aspect Ratio |
| `Shift+S` | Save Video Snapshot (`Pictures\Saisei`) |
| `Ctrl+O` / `Ctrl+N` | Open File / Open Network Stream |
| `Ctrl+L` / `Ctrl+I` / `Ctrl+T` | Queue Drawer / Media Info / Always on Top |

## Building from Source

Requirements:
- Windows 10/11 x64
- Visual Studio 2022 Build Tools (MSVC x64 + Windows SDK)
- Python 3 (only needed once to fetch official libVLC binaries)

```cmd
python setup_libvlc.py
c_src\build_c.bat
```

Outputs compiled with `/TC /std:c11 /O2 /W4 /WX`:
- `dist\Saisei\Saisei.exe`
- `dist\Saisei\UninstallSaisei.exe`
- `dist\SaiseiSetup.exe`

## Architecture (`c_src/`)

- `main.c` — Frameless Win32 window (`WM_NCCALCSIZE`, `WM_NCHITTEST`), double-buffered 32-bit ARGB GDI+ Fluent UI, Play Queue drawer, `WM_COPYDATA` single-instance IPC, drag-and-drop, and shortcuts.
- `win11_dwm.c` — Native DWM Mica / Mica Alt / Acrylic backdrops, rounded corners, live Windows Accent Color & Dark/Light detection, and child HWND input pass-through for libVLC.
- `vlc_loader.c` — Dynamic `LoadLibraryW` / `GetProcAddress` C loader for `libvlc.dll`.
- `ui_icons.c` — Anti-aliased GDI+ Fluent vector icon renderer.
- `ui_overlays.c` — `WS_EX_LAYERED` Floating OSD pill, seek timestamp tooltip, and Fullscreen Glass HUD.
- `ui_dialogs.c` — Fluent Dark/Light Open Network Stream dialog, media info, and shortcuts reference.
- `playlist.c`, `settings.c`, `file_assoc.c` — Natural-sorted playlist & M3U loader, INI settings, and Windows 11 file association registration.
- `installer_setup.c`, `installer_uninst.c` — Pure C11 elevated Fluent Setup Wizard and uninstaller.
