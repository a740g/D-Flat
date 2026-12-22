/* ---------- dfalloc.c ---------- */

#include "dflat.h"

static void AllocationError(void) {
    static bool OnceIn = false;
    static char *ErrMsg[] = {"\xDA\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xBF", "\xB3 Out of Memory! \xB3",
                             "\xC0\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xD9"};
    int x, y;
    char savbuf[108];
    RECT rc = {30, 11, 47, 13};

    if (!OnceIn) {
        OnceIn = true;
        /* ------ close all windows ------ */
        df_msg_send(df_app_state()->window, CLOSE_WINDOW, 0, 0);
        df_video_read_rect(rc, savbuf);
        for (x = 0; x < 18; x++) {
            for (y = 0; y < 3; y++) {
                int c = (255 & (*(*(ErrMsg + y) + x))) | 0x7000;
                df_video_put_char(x + rc.lf, y + rc.tp, c);
            }
        }
        df_screen_get_key();
        df_video_store_rect(rc, savbuf);
        /* Out of memory is unrecoverable: the AllocError setjmp lived
           in df_msg_init and is no longer a valid target, so exit
           cleanly rather than longjmp into a dead stack frame. */
        exit(1);
    }
}

void *df_calloc(size_t nitems, size_t size) {
    void *rtn = calloc(nitems, size);
    if (size && rtn == NULL)
        AllocationError();
    return rtn;
}

void *df_malloc(size_t size) {
    void *rtn = malloc(size);
    if (size && rtn == NULL)
        AllocationError();
    return rtn;
}

void *df_realloc(void *block, size_t size) {
    void *rtn = realloc(block, size);
    if (size && rtn == NULL)
        AllocationError();
    return rtn;
}

/* Grow a caller-owned scratch buffer to at least 'need' bytes,
   doubling from the current capacity. Used for display-line assembly
   where the required size depends on runtime content (window width,
   text-line length) rather than a fixed constant.

   Hysteresis: when demand drops below 1/8 of a >64KB capacity, the
   buffer shrinks toward ~4x need (64KB floor) so a one-off spike does
   not pin memory forever. The 8x/4x band prevents realloc thrash. */
void *df_grow_buf(void **buf, size_t *cap, size_t need) {
    if (need > *cap) {
        size_t ncap = *cap ? *cap * 2 : 256;
        void *nb;
        while (ncap < need)
            ncap *= 2;
        nb = df_realloc(*buf, ncap);
        if (nb == NULL)
            return NULL; /* realloc failure keeps the old block */
        *buf = nb;
        *cap = ncap;
    } else if (*cap > 65536 && need <= *cap / 8) {
        size_t ncap = *cap;
        size_t floor = need <= 16384 ? 65536 : need * 4;
        void *nb;
        while (ncap / 2 >= floor)
            ncap /= 2;
        if (ncap < *cap) {
            nb = df_realloc(*buf, ncap);
            if (nb != NULL) {
                *buf = nb;
                *cap = ncap;
            }
        }
    }
    return *buf;
}
