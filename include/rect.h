/* ----------- rect.h ------------ */
#ifndef RECT_H
#define RECT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

typedef struct {
    int lf, tp, rt, bt;
} RECT;

static inline bool df_in_range(int p, int v1, int v2) {
    return p >= v1 && p <= v2;
}

static inline int df_rect_top(RECT r) {
    return r.tp;
}

static inline int df_rect_bottom(RECT r) {
    return r.bt;
}

static inline int df_rect_left(RECT r) {
    return r.lf;
}

static inline int df_rect_right(RECT r) {
    return r.rt;
}

static inline bool df_rect_inside(int x, int y, RECT r) {
    return df_in_range(x, r.lf, r.rt) && df_in_range(y, r.tp, r.bt);
}

static inline bool df_rect_valid(RECT r) {
    return r.rt || r.lf || r.tp || r.bt;
}

static inline int df_rect_width(RECT r) {
    return r.rt - r.lf + 1;
}

static inline int df_rect_height(RECT r) {
    return r.bt - r.tp + 1;
}

RECT df_rect_sub(RECT, RECT);
RECT df_rect_client(void *);
RECT df_rect_relative(void *, RECT);
RECT df_rect_clip(void *, RECT);


#ifdef __cplusplus
}
#endif

#endif
