/* ---------------- dfalloc.h ---------------- */
/* Interface for src/dfalloc.c — declarations match its definitions. */
#ifndef DFALLOC_H
#define DFALLOC_H

#include "df_types.h"

    void *df_calloc(size_t, size_t);
    void *df_malloc(size_t);
    void *df_realloc(void *, size_t);
    void *df_grow_buf(void **, size_t *, size_t);

#endif /* DFALLOC_H */
