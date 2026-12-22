/* ------------------- decomp.c -------------------- */

/*
 * Decompress the application.HLP file
 * or load the application.TXT file if the .HLP file
 * does not exist
 */

#include "dflat.h"
#include "htree.h"
#include <assert.h>

static int in8;
static int ct8 = 8;
static FILE *fi;
static uint32_t bytectr;
static struct htr *help_tree;
static int root;

/* ------- open the help database file -------- */
FILE *df_help_open_file(const char *fn, const char *md) {
    int treect, i;
    char helpname[MAXPATH + 1];

    /* -------- get the name of the help file ---------- */
    /* fn may be a bare name (resolved next to the executable) or an
       explicit path (used as given, e.g. by the fixhelp tool) */
    if (strpbrk(fn, "/\\") != NULL)
        snprintf(helpname, sizeof helpname, "%s%s", fn, ".hlp");
    else
        df_config_build_filename(helpname, fn, ".hlp");
    if ((fi = fopen(helpname, md)) == NULL)
        return NULL;
    if (df_help_tree() == NULL) {
        /* ----- read the byte count ------ */
        fread(&bytectr, sizeof bytectr, 1, fi);
        /* ----- read the frequency count ------ */
        fread(&treect, sizeof treect, 1, fi);
        /* ----- read the root offset ------ */
        fread(&root, sizeof root, 1, fi);
        df_set_help_tree(df_calloc(treect - 256, sizeof(struct htr)));
        if (df_help_tree() != NULL) {
            /* ---- read in the tree --- */
            for (i = 0; i < treect - 256; i++) {
                fread(&df_help_tree()[i].left, sizeof(int), 1, fi);
                fread(&df_help_tree()[i].right, sizeof(int), 1, fi);
            }
        }
    }
    return fi;
}

/* ----- read a line of text from the help database -----
   Returns a pointer to an internal growable buffer holding the
   decompressed line (NUL-terminated), or NULL at end of file.
   Help lines have no format-imposed length limit. */
static char *help_line;
static size_t help_line_cap;

char *df_help_get_line(void) {
    int h;
    size_t len = 0;
    help_line = df_grow_buf((void **)&help_line, &help_line_cap, 256);
    help_line[0] = '\0';
    while (true) {
        /* ----- decompress a line from the file ------ */
        h = root;
        /* ----- walk the Huffman tree ----- */
        while (h > 255) {
            /* --- h is a node pointer --- */
            if (ct8 == 8) {
                /* --- read 8 bits of compressed data --- */
                if ((in8 = fgetc(fi)) == EOF) {
                    help_line[0] = '\0';
                    return NULL;
                }
                ct8 = 0;
            }
            /* -- point to left or right node based on msb -- */
            if (in8 & 0x80)
                h = df_help_tree()[h - 256].left;
            else
                h = df_help_tree()[h - 256].right;
            /* --- shift the next bit in --- */
            in8 <<= 1;
            ct8++;
        }
        /* --- h < 255 = decompressed character --- */
        if (h == '\r')
            continue; /* skip the '\r' character */
        /* --- put the character in the buffer --- */
        if (len + 2 > help_line_cap)
            help_line = df_grow_buf((void **)&help_line, &help_line_cap, len + 2);
        help_line[len++] = h;
        /* --- if '\n', end of line --- */
        if (h == '\n')
            break;
    }
    help_line[len] = '\0'; /* null-terminate the line */
    return help_line;
}

/* --- compute the database file byte and bit position --- */
void df_help_file_position(long *offset, int *bit) {
    *offset = ftell(fi);
    if (ct8 < 8)
        --*offset;
    *bit = ct8;
}

/* -- position the database to the specified byte and bit -- */
void df_help_seek_line(long offset, int bit) {
    int fs = fseek(fi, offset, 0);
    assert(fs == 0);
    ct8 = bit;
    if (ct8 < 8) {
        in8 = fgetc(fi);
        in8 <<= bit;
    }
}

struct htr *df_help_tree(void) {
    return help_tree;
}

void df_set_help_tree(struct htr *t) {
    help_tree = t;
}
