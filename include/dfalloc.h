/* ---------------- dfalloc.h ---------------- */
/* Interface for src/dfalloc.c — declarations match its definitions. */
#ifndef DFALLOC_H
#define DFALLOC_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

void *df_calloc(size_t, size_t);
void *df_malloc(size_t);
void *df_realloc(void *, size_t);
void *df_grow_buf(void **, size_t *, size_t);


#ifdef __cplusplus
}
#endif

#endif /* DFALLOC_H */
