/* Native C11 Windows 11 Uninstaller for Saisei (UninstallSaisei.exe) */

#include "common.h"
#include "file_assoc.h"
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <stdio.h>

static void terminate_running_saisei(void) {
    HWND w = FindWindowW(SAISEI_WND_CLASS, NULL);
    if (w) {
        PostMessageW(w, WM_CLOSE, 0, 0);
        Sleep(250);
    }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe = {sizeof(pe)};
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, SAISEI_EXE_NAME) == 0) {
                HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (h) {
                    TerminateProcess(h, 0);
                    CloseHandle(h);
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

static void delete_dir_recursive(const wchar_t *dir, const wchar_t *skip_file) {
    wchar_t pattern[SAISEI_MAX_PATH];
    _snwprintf_s(pattern, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\*", dir);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t child[SAISEI_MAX_PATH];
        _snwprintf_s(child, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", dir, fd.cFileName);
        if (skip_file && _wcsicmp(child, skip_file) == 0) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            delete_dir_recursive(child, skip_file);
            RemoveDirectoryW(child);
        } else {
            SetFileAttributesW(child, FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(child);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static void remove_shortcuts(void) {
    const KNOWNFOLDERID *sm_folders[2] = {&FOLDERID_CommonPrograms, &FOLDERID_Programs};
    for (int i = 0; i < 2; ++i) {
        wchar_t *base = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(sm_folders[i], 0, NULL, &base)) && base) {
            wchar_t sm[SAISEI_MAX_PATH];
            _snwprintf_s(sm, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", base, SAISEI_APP_NAME);
            delete_dir_recursive(sm, NULL);
            RemoveDirectoryW(sm);
            CoTaskMemFree(base);
        }
    }
    const KNOWNFOLDERID *desk_folders[2] = {&FOLDERID_PublicDesktop, &FOLDERID_Desktop};
    for (int i = 0; i < 2; ++i) {
        wchar_t *base = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(desk_folders[i], 0, NULL, &base)) && base) {
            wchar_t lnk[SAISEI_MAX_PATH];
            _snwprintf_s(lnk, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s.lnk", base, SAISEI_APP_NAME);
            DeleteFileW(lnk);
            CoTaskMemFree(base);
        }
    }
}

static void schedule_self_cleanup(const wchar_t *install_dir) {
    wchar_t parent[SAISEI_MAX_PATH];
    wcsncpy_s(parent, SAISEI_MAX_PATH, install_dir, _TRUNCATE);
    wchar_t *sl = wcsrchr(parent, L'\\');
    if (sl) *sl = L'\0';

    wchar_t cmd[SAISEI_MAX_PATH * 2 + 128];
    _snwprintf_s(cmd, sizeof(cmd) / sizeof(cmd[0]), _TRUNCATE,
                 L"cmd.exe /c \"ping 127.0.0.1 -n 3 > nul & rmdir /s /q \"%s\" & rmdir \"%s\" 2>nul\"",
                 install_dir, parent);

    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE hprev, LPWSTR cmdline, int show) {
    (void)hinst; (void)hprev; (void)cmdline; (void)show;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool silent = false, no_reg = false, no_links = false;

    wchar_t self_exe[SAISEI_MAX_PATH];
    GetModuleFileNameW(NULL, self_exe, SAISEI_MAX_PATH);

    wchar_t install_dir[SAISEI_MAX_PATH];
    wcsncpy_s(install_dir, SAISEI_MAX_PATH, self_exe, _TRUNCATE);
    wchar_t *sl = wcsrchr(install_dir, L'\\');
    if (sl) *sl = L'\0';

    for (int i = 1; i < argc; ++i) {
        if (_wcsicmp(argv[i], L"--silent") == 0) silent = true;
        else if (_wcsicmp(argv[i], L"--no-reg") == 0) no_reg = true;
        else if (_wcsicmp(argv[i], L"--no-shortcuts") == 0) no_links = true;
        else if (_wcsicmp(argv[i], L"--dir") == 0 && i + 1 < argc) {
            wcsncpy_s(install_dir, SAISEI_MAX_PATH, argv[++i], _TRUNCATE);
        }
    }
    if (argv) LocalFree(argv);

    if (!silent) {
        wchar_t prompt[SAISEI_MAX_PATH + 256];
        _snwprintf_s(prompt, sizeof(prompt) / sizeof(prompt[0]), _TRUNCATE,
                     L"Uninstall Saisei %s (by %s)?\n\n"
                     L"This will remove Saisei, its shortcuts, and Windows file associations from:\n%s",
                     SAISEI_VERSION, SAISEI_PUBLISHER, install_dir);
        if (MessageBoxW(NULL, prompt, L"Uninstall Saisei", MB_YESNO | MB_ICONQUESTION) != IDYES) {
            CoUninitialize();
            return 0;
        }
    }

    terminate_running_saisei();
    if (!no_links) remove_shortcuts();
    if (!no_reg) {
        bool adm = file_assoc_is_admin();
        file_assoc_unregister(adm);
        file_assoc_unregister_uninstall(adm);
    }
    delete_dir_recursive(install_dir, self_exe);
    schedule_self_cleanup(install_dir);

    if (!silent) {
        MessageBoxW(NULL, L"Saisei has been uninstalled successfully.", L"Uninstall Saisei", MB_OK | MB_ICONINFORMATION);
    }

    CoUninitialize();
    return 0;
}
