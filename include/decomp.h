/* ---------------- decomp.h ---------------- */
/* Interface for src/decomp.c — declarations match its definitions. */
#ifndef DECOMP_H
#define DECOMP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

FILE *df_help_open_file(const char *fn, const char *md);
char *df_help_get_line(void);
void df_help_file_position(long *offset, int *bit);
void df_help_seek_line(long offset, int bit);


#ifdef __cplusplus
}
#endif

#endif /* DECOMP_H */
