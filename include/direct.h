/* ---------------- direct.h ---------------- */
/* Interface for src/direct.c — declarations match its definitions. */
#ifndef DIRECT_H
#define DIRECT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

void df_path_create(char *spath, char *fspec, int InclName, int Change);
void df_path_split_spec(const char *fspec, char *dirpart, size_t dirlen, const char **pattern);
bool df_path_is_root(const char *p);
bool df_path_build_file_list(WINDOW wnd, const char *dir, const char *pattern);
void df_path_build_dir_list(WINDOW wnd, const char *dir);
void df_path_build_display(WINDOW wnd, const char *dir);
bool df_path_is_absolute(const char *p);
void df_path_normalize(char *path);
void df_path_join(char *out, size_t outsz, const char *dir, const char *name);
bool df_path_resolve(const char *curdir, const char *text, char *out, size_t outsz);


#ifdef __cplusplus
}
#endif

#endif /* DIRECT_H */
