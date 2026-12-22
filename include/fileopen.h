/* ---------------- fileopen.h ---------------- */
/* Interface for src/fileopen.c — declarations match its definitions. */
#ifndef FILEOPEN_H
#define FILEOPEN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "df_types.h"

/* -------- file dialog options -------- */
typedef struct {
    const char *Title;    /* dialog title; NULL -> "Open File"/"Save As" */
    const char *FileSpec; /* initial directory + file filter, e.g. "*.txt" */
    const char **Filters; /* "Files of type" list; NULL -> { "*.*" } */
    const char *Suggest;  /* suggested file name (save mode) */
    bool SaveMode;        /* false: open, true: save-as */
    char *Result;         /* out: absolute path, ResultLen bytes */
    size_t ResultLen;
} FILEDLGOPTS;

bool df_file_dialog(const FILEDLGOPTS *o);


#ifdef __cplusplus
}
#endif

#endif /* FILEOPEN_H */
