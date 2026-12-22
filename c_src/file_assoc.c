#include "file_assoc.h"
#include <shlobj.h>
#include <shellapi.h>
#include <stdio.h>

bool file_assoc_is_admin(void) {
    return IsUserAnAdmin() != FALSE;
}

static bool reg_set_str(HKEY root, const wchar_t *subkey, const wchar_t *name, const wchar_t *val) {
    HKEY h = NULL;
    if (RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_WRITE, NULL, &h, NULL) != ERROR_SUCCESS) {
        return false;
    }
    DWORD bytes = (DWORD)((wcslen(val) + 1) * sizeof(wchar_t));
    LSTATUS st = RegSetValueExW(h, name, 0, REG_SZ, (const BYTE *)val, bytes);
    RegCloseKey(h);
    return st == ERROR_SUCCESS;
}

static bool reg_set_dword(HKEY root, const wchar_t *subkey, const wchar_t *name, DWORD val) {
    HKEY h = NULL;
    if (RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_WRITE, NULL, &h, NULL) != ERROR_SUCCESS) {
        return false;
    }
    LSTATUS st = RegSetValueExW(h, name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
    RegCloseKey(h);
    return st == ERROR_SUCCESS;
}

static bool reg_set_none(HKEY root, const wchar_t *subkey, const wchar_t *name) {
    HKEY h = NULL;
    if (RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_WRITE, NULL, &h, NULL) != ERROR_SUCCESS) {
        return false;
    }
    LSTATUS st = RegSetValueExW(h, name, 0, REG_NONE, NULL, 0);
    RegCloseKey(h);
    return st == ERROR_SUCCESS;
}

static bool write_hive(HKEY hive, const wchar_t *exe_path) {
    wchar_t open_cmd[SAISEI_MAX_PATH + 32];
    wchar_t icon_ref[SAISEI_MAX_PATH + 16];
    _snwprintf_s(open_cmd, SAISEI_MAX_PATH + 32, _TRUNCATE, L"\"%s\" \"%%1\"", exe_path);
    _snwprintf_s(icon_ref, SAISEI_MAX_PATH + 16, _TRUNCATE, L"\"%s\",0", exe_path);

    /* 1. ProgID: Software\Classes\Saisei.Media */
    wchar_t k[512];
    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\%s", SAISEI_PROG_ID);
    if (!reg_set_str(hive, k, L"", L"Saisei Media File")) return false;
    reg_set_str(hive, k, L"FriendlyTypeName", L"Saisei Media File");

    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\%s\\DefaultIcon", SAISEI_PROG_ID);
    reg_set_str(hive, k, L"", icon_ref);

    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\%s\\Application", SAISEI_PROG_ID);
    reg_set_str(hive, k, L"ApplicationName", SAISEI_APP_NAME);
    reg_set_str(hive, k, L"ApplicationDescription", L"Saisei — Windows 11 Fluent Design video & audio player (libVLC)");
    reg_set_str(hive, k, L"ApplicationIcon", icon_ref);

    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\%s\\shell\\open", SAISEI_PROG_ID);
    reg_set_str(hive, k, L"FriendlyAppName", SAISEI_APP_NAME);
    reg_set_str(hive, k, L"Icon", icon_ref);

    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\%s\\shell\\open\\command", SAISEI_PROG_ID);
    reg_set_str(hive, k, L"", open_cmd);

    /* 2. Applications\Saisei.exe for Windows Explorer Open With */
    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\Applications\\%s", SAISEI_EXE_NAME);
    reg_set_str(hive, k, L"FriendlyAppName", SAISEI_APP_NAME);

    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\Applications\\%s\\DefaultIcon", SAISEI_EXE_NAME);
    reg_set_str(hive, k, L"", icon_ref);

    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\Applications\\%s\\shell\\open\\command", SAISEI_EXE_NAME);
    reg_set_str(hive, k, L"", open_cmd);

    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\Applications\\%s\\SupportedTypes", SAISEI_EXE_NAME);
    for (size_t i = 0; i < SAISEI_ALL_EXTENSIONS_COUNT; ++i) {
        reg_set_str(hive, k, SAISEI_ALL_EXTENSIONS[i], L"");
    }

    /* 3. Capabilities & RegisteredApplications (Windows 11 Settings -> Default Apps) */
    reg_set_str(hive, SAISEI_CAP_KEY, L"ApplicationName", SAISEI_APP_NAME);
    reg_set_str(hive, SAISEI_CAP_KEY, L"ApplicationDescription",
                L"Saisei — Native Windows 11 Fluent Design media player powered by libVLC.");
    reg_set_str(hive, SAISEI_CAP_KEY, L"ApplicationIcon", icon_ref);

    _snwprintf_s(k, 512, _TRUNCATE, L"%s\\FileAssociations", SAISEI_CAP_KEY);
    for (size_t i = 0; i < SAISEI_ALL_EXTENSIONS_COUNT; ++i) {
        reg_set_str(hive, k, SAISEI_ALL_EXTENSIONS[i], SAISEI_PROG_ID);
    }

    reg_set_str(hive, L"Software\\RegisteredApplications", SAISEI_APP_NAME, SAISEI_CAP_KEY);

    /* 4. OpenWithProgids for every supported format (.mp4, .mkv, .avi, etc.) */
    for (size_t i = 0; i < SAISEI_ALL_EXTENSIONS_COUNT; ++i) {
        _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\%s\\OpenWithProgids", SAISEI_ALL_EXTENSIONS[i]);
        reg_set_none(hive, k, SAISEI_PROG_ID);
    }

    return true;
}

bool file_assoc_register(const wchar_t *exe_path, bool all_users) {
    wchar_t resolved[SAISEI_MAX_PATH];
    if (exe_path && exe_path[0]) {
        wcsncpy_s(resolved, SAISEI_MAX_PATH, exe_path, _TRUNCATE);
    } else {
        GetModuleFileNameW(NULL, resolved, SAISEI_MAX_PATH);
    }

    bool ok_lm = false;
    if (all_users) {
        ok_lm = write_hive(HKEY_LOCAL_MACHINE, resolved);
    }
    bool ok_cu = write_hive(HKEY_CURRENT_USER, resolved);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return ok_cu || ok_lm;
}

static void remove_hive(HKEY hive) {
    wchar_t k[512];
    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\%s", SAISEI_PROG_ID);
    RegDeleteTreeW(hive, k);

    _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\Applications\\%s", SAISEI_EXE_NAME);
    RegDeleteTreeW(hive, k);

    RegDeleteTreeW(hive, L"Software\\abdfiles\\Saisei");

    HKEY reg = NULL;
    if (RegOpenKeyExW(hive, L"Software\\RegisteredApplications", 0, KEY_SET_VALUE, &reg) == ERROR_SUCCESS) {
        RegDeleteValueW(reg, SAISEI_APP_NAME);
        RegCloseKey(reg);
    }

    for (size_t i = 0; i < SAISEI_ALL_EXTENSIONS_COUNT; ++i) {
        _snwprintf_s(k, 512, _TRUNCATE, L"Software\\Classes\\%s\\OpenWithProgids", SAISEI_ALL_EXTENSIONS[i]);
        HKEY ow = NULL;
        if (RegOpenKeyExW(hive, k, 0, KEY_SET_VALUE, &ow) == ERROR_SUCCESS) {
            RegDeleteValueW(ow, SAISEI_PROG_ID);
            RegCloseKey(ow);
        }
    }
}

bool file_assoc_unregister(bool all_users) {
    remove_hive(HKEY_CURRENT_USER);
    if (all_users) remove_hive(HKEY_LOCAL_MACHINE);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return true;
}

bool file_assoc_register_uninstall(const wchar_t *install_dir, uint32_t estimated_kb, bool all_users) {
    HKEY hive = all_users ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    wchar_t exe[SAISEI_MAX_PATH], uninst[SAISEI_MAX_PATH], icon[SAISEI_MAX_PATH + 16], quiet[SAISEI_MAX_PATH + 32], ucmd[SAISEI_MAX_PATH + 16];
    _snwprintf_s(exe, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", install_dir, SAISEI_EXE_NAME);
    _snwprintf_s(uninst, SAISEI_MAX_PATH, _TRUNCATE, L"%s\\%s", install_dir, SAISEI_UNINST_NAME);
    _snwprintf_s(icon, SAISEI_MAX_PATH + 16, _TRUNCATE, L"\"%s\",0", exe);
    _snwprintf_s(ucmd, SAISEI_MAX_PATH + 16, _TRUNCATE, L"\"%s\"", uninst);
    _snwprintf_s(quiet, SAISEI_MAX_PATH + 32, _TRUNCATE, L"\"%s\" --silent", uninst);

    if (!reg_set_str(hive, SAISEI_UNINST_KEY, L"DisplayName", SAISEI_APP_NAME)) return false;
    reg_set_str(hive, SAISEI_UNINST_KEY, L"DisplayVersion", SAISEI_VERSION);
    reg_set_str(hive, SAISEI_UNINST_KEY, L"Publisher", SAISEI_PUBLISHER);
    reg_set_str(hive, SAISEI_UNINST_KEY, L"InstallLocation", install_dir);
    reg_set_str(hive, SAISEI_UNINST_KEY, L"DisplayIcon", icon);
    reg_set_str(hive, SAISEI_UNINST_KEY, L"UninstallString", ucmd);
    reg_set_str(hive, SAISEI_UNINST_KEY, L"QuietUninstallString", quiet);
    reg_set_dword(hive, SAISEI_UNINST_KEY, L"EstimatedSize", estimated_kb > 1024 ? estimated_kb : 1024);
    reg_set_dword(hive, SAISEI_UNINST_KEY, L"NoModify", 1);
    reg_set_dword(hive, SAISEI_UNINST_KEY, L"NoRepair", 1);
    return true;
}

void file_assoc_unregister_uninstall(bool all_users) {
    RegDeleteTreeW(HKEY_CURRENT_USER, SAISEI_UNINST_KEY);
    if (all_users) RegDeleteTreeW(HKEY_LOCAL_MACHINE, SAISEI_UNINST_KEY);
}

void file_assoc_open_default_apps(bool machine_wide) {
    const wchar_t *uri = machine_wide
        ? L"ms-settings:defaultapps?registeredAppMachine=Saisei"
        : L"ms-settings:defaultapps?registeredAppUser=Saisei";
    HINSTANCE res = ShellExecuteW(NULL, L"open", uri, NULL, NULL, SW_SHOWNORMAL);
    if ((INT_PTR)res <= 32) {
        ShellExecuteW(NULL, L"open", L"ms-settings:defaultapps", NULL, NULL, SW_SHOWNORMAL);
    }
}
