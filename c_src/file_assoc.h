#ifndef SAISEI_FILE_ASSOC_H
#define SAISEI_FILE_ASSOC_H

#include "common.h"

bool file_assoc_is_admin(void);
bool file_assoc_register(const wchar_t *exe_path, bool all_users);
bool file_assoc_unregister(bool all_users);
bool file_assoc_register_uninstall(const wchar_t *install_dir, uint32_t estimated_kb, bool all_users);
void file_assoc_unregister_uninstall(bool all_users);
void file_assoc_open_default_apps(bool machine_wide);

#endif /* SAISEI_FILE_ASSOC_H */
