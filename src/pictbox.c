/* -------------- pictbox.c -------------- */

#include "dflat.h"

typedef struct {
    enum VectTypes vt;
    RECT rc;
} VECT;

unsigned char CharInWnd[] = "\xC4\xB3\xDA\xBF\xD9\xC0\xC5\xC3\xB4\xC1\xC2";

unsigned char VectCvt[3][11][2][4] = {{/* --- first character in collision vector --- */
                                       /* ( horiz line ) ( vert line ) */
                                       {{"\xC4\xC4\xC4"}, {"\xDA\xC3\xC0"}},
                                       {{"\xDA\xC2\xBF"}, {"\xB3\xB3\xB3"}},
                                       {{"\xDA\xC2\xC2"}, {"\xDA\xC3\xC3"}},
                                       {{"\xBF\xBF\xBF"}, {"\xBF\xBF\xBF"}},
                                       {{"\xD9\xD9\xD9"}, {"\xD9\xD9\xD9"}},
                                       {{"\xC0\xC1\xC1"}, {"\xC3\xC3\xC0"}},
                                       {{"\xC5\xC5\xC5"}, {"\xC5\xC5\xC5"}},
                                       {{"\xC3\xC5\xC5"}, {"\xC3\xC3\xC3"}},
                                       {{"\xB4\xB4\xB4"}, {"\xB4\xB4\xB4"}},
                                       {{"\xC1\xC1\xC1"}, {"\xC1\xC1\xC1"}},
                                       {{"\xC2\xC2\xC2"}, {"\xC2\xC5\xC5"}}},
                                      {/* --- middle character in collision vector --- */
                                       /* ( horiz line ) ( vert line ) */
                                       {{"\xC4\xC4\xC4"}, {"\xC2\xC5\xC1"}},
                                       {{"\xC3\xC5\xB4"}, {"\xB3\xB3\xB3"}},
                                       {{"\xDA\xDA\xDA"}, {"\xDA\xDA\xDA"}},
                                       {{"\xBF\xBF\xBF"}, {"\xBF\xBF\xBF"}},
                                       {{"\xD9\xD9\xD9"}, {"\xD9\xD9\xD9"}},
                                       {{"\xC0\xC0\xC0"}, {"\xC0\xC0\xC0"}},
                                       {{"\xC5\xC5\xC5"}, {"\xC5\xC5\xC5"}},
                                       {{"\xC3\xC3\xC3"}, {"\xC3\xC3\xC3"}},
                                       {{"\xC5\xC5\xB4"}, {"\xB4\xB4\xB4"}},
                                       {{"\xC1\xC1\xC1"}, {"\xC5\xC5\xC1"}},
                                       {{"\xC2\xC2\xC2"}, {"\xC2\xC2\xC2"}}},
                                      {/* --- last character in collision vector --- */
                                       /* ( horiz line ) ( vert line ) */
                                       {{"\xC4\xC4\xC4"}, {"\xBF\xB4\xD9"}},
                                       {{"\xC0\xC1\xD9"}, {"\xB3\xB3\xB3"}},
                                       {{"\xDA\xDA\xDA"}, {"\xDA\xDA\xDA"}},
                                       {{"\xC2\xC2\xBF"}, {"\xBF\xB4\xB4"}},
                                       {{"\xC1\xC1\xD9"}, {"\xB4\xB4\xD9"}},
                                       {{"\xC0\xC0\xC0"}, {"\xC0\xC0\xC0"}},
                                       {{"\xC5\xC5\xC5"}, {"\xC5\xC5\xC5"}},
                                       {{"\xC3\xC3\xC3"}, {"\xC3\xC3\xC3"}},
                                       {{"\xC5\xC5\xB4"}, {"\xB4\xB4\xB4"}},
                                       {{"\xC1\xC1\xC1"}, {"\xC5\xC5\xC1"}},
                                       {{"\xC2\xC2\xC2"}, {"\xC2\xC2\xC2"}}}};

/* -- compute whether character is first, middle, or last -- */
static int FindVector(WINDOW wnd, RECT rc, int x, int y) {
    RECT rcc;
    VECT *vc = wnd->VectorList;
    int i, coll = -1;
    for (i = 0; i < wnd->VectorCount; i++) {
        if ((vc + i)->vt == VECTOR) {
            rcc = (vc + i)->rc;
            /* --- skip the colliding vector --- */
            if (rcc.lf == rc.lf && rcc.rt == rc.rt && rcc.tp == rc.tp && rc.bt == rcc.bt)
                continue;
            if (rcc.tp == rcc.bt) {
                /* ---- horizontal vector,
                    see if character is in it --- */
                if (rc.lf + x >= rcc.lf && rc.lf + x <= rcc.rt && rc.tp + y == rcc.tp) {
                    /* --- it is --- */
                    if (rc.lf + x == rcc.lf)
                        coll = 0;
                    else if (rc.lf + x == rcc.rt)
                        coll = 2;
                    else
                        coll = 1;
                }
            } else {
                /* ---- vertical vector,
                    see if character is in it --- */
                if (rc.tp + y >= rcc.tp && rc.tp + y <= rcc.bt && rc.lf + x == rcc.lf) {
                    /* --- it is --- */
                    if (rc.tp + y == rcc.tp)
                        coll = 0;
                    else if (rc.tp + y == rcc.bt)
                        coll = 2;
                    else
                        coll = 1;
                }
            }
        }
    }
    return coll;
}

static void PaintVector(WINDOW wnd, RECT rc) {
    int i, xi, yi, len;
    unsigned int ch, nc;
    unsigned int newch;
    static int cw, fml, vertvect, coll;

    if (rc.rt == rc.lf) {
        /* ------ vertical vector ------- */
        nc = '\xB3';
        vertvect = 1;
        len = rc.bt - rc.tp + 1;
    } else {
        /* ------ horizontal vector ------- */
        nc = '\xC4';
        vertvect = 0;
        len = rc.rt - rc.lf + 1;
    }

    for (i = 0; i < len; i++) {
        newch = nc;
        xi = yi = 0;
        if (vertvect)
            yi = i;
        else
            xi = i;
        ch = df_video_char(df_window_client_left(wnd) + rc.lf + xi, df_window_client_top(wnd) + rc.tp + yi);
        for (cw = 0; cw < (int)sizeof(CharInWnd); cw++) {
            if (ch == CharInWnd[cw]) {
                /* ---- hit another vector character ---- */
                if ((coll = FindVector(wnd, rc, xi, yi)) != -1) {
                    /* compute first/middle/last subscript */
                    if (i == len - 1)
                        fml = 2;
                    else if (i == 0)
                        fml = 0;
                    else
                        fml = 1;
                    newch = VectCvt[coll][cw][vertvect][fml];
                }
            }
        }
        df_window_put_char(wnd, newch, rc.lf + xi, rc.tp + yi);
    }
}

static void PaintBar(WINDOW wnd, RECT rc, enum VectTypes vt) {
    int i, vertbar, len;
    unsigned int tys[] = {219, 178, 177, 176};
    /*    unsigned int tys[] = {'\xDB', '?', '?', '?'};
     */
    unsigned int nc = tys[vt - 1];

    if (rc.rt == rc.lf) {
        /* ------ vertical bar ------- */
        vertbar = 1;
        len = rc.bt - rc.tp + 1;
    } else {
        /* ------ horizontal bar ------- */
        vertbar = 0;
        len = rc.rt - rc.lf + 1;
    }

    for (i = 0; i < len; i++) {
        int xi = 0, yi = 0;
        if (vertbar)
            yi = i;
        else
            xi = i;
        df_window_put_char(wnd, nc, rc.lf + xi, rc.tp + yi);
    }
}

static void PaintMsg(WINDOW wnd) {
    int i;
    VECT *vc = wnd->VectorList;
    for (i = 0; i < wnd->VectorCount; i++) {
        if (vc->vt == VECTOR)
            PaintVector(wnd, vc->rc);
        else
            PaintBar(wnd, vc->rc, vc->vt);
        vc++;
    }
}

static void DrawVectorMsg(WINDOW wnd, PARAM p1, enum VectTypes vt) {
    if (p1) {
        VECT vc;
        wnd->VectorList = df_realloc(wnd->VectorList, sizeof(VECT) * (wnd->VectorCount + 1));
        vc.vt = vt;
        vc.rc = *(RECT *)p1;
        *(((VECT *)(wnd->VectorList)) + wnd->VectorCount) = vc;
        wnd->VectorCount++;
    }
}

static void DrawBoxMsg(WINDOW wnd, PARAM p1) {
    if (p1) {
        RECT rc = *(RECT *)p1;
        rc.bt = rc.tp;
        df_msg_send(wnd, DRAWVECTOR, (PARAM)&rc, true);
        rc = *(RECT *)p1;
        rc.lf = rc.rt;
        df_msg_send(wnd, DRAWVECTOR, (PARAM)&rc, false);
        rc = *(RECT *)p1;
        rc.tp = rc.bt;
        df_msg_send(wnd, DRAWVECTOR, (PARAM)&rc, true);
        rc = *(RECT *)p1;
        rc.rt = rc.lf;
        df_msg_send(wnd, DRAWVECTOR, (PARAM)&rc, false);
    }
}

int df_picturebox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    switch (msg) {
    case PAINT:
        df_window_base_wndproc(PICTUREBOX, wnd, msg, p1, p2);
        PaintMsg(wnd);
        return true;
    case DRAWVECTOR:
        DrawVectorMsg(wnd, p1, VECTOR);
        return true;
    case DRAWBOX:
        DrawBoxMsg(wnd, p1);
        return true;
    case DRAWBAR:
        DrawVectorMsg(wnd, p1, (enum VectTypes)p2);
        return true;
    case CLOSE_WINDOW:
        if (wnd->VectorList != NULL)
            free(wnd->VectorList);
        break;
    default:
        break;
    }
    return df_window_base_wndproc(PICTUREBOX, wnd, msg, p1, p2);
}

static RECT PictureRect(int x, int y, int len, int hv) {
    RECT rc;
    rc.lf = rc.rt = x;
    rc.tp = rc.bt = y;
    if (hv)
        /* ---- horizontal vector ---- */
        rc.rt += len - 1;
    else
        /* ---- vertical vector ---- */
        rc.bt += len - 1;
    return rc;
}

void df_pictbox_draw_vector(WINDOW wnd, int x, int y, int len, int hv) {
    RECT rc = PictureRect(x, y, len, hv);
    df_msg_send(wnd, DRAWVECTOR, (PARAM)&rc, 0);
}

void df_pictbox_draw_box(WINDOW wnd, int x, int y, int ht, int wd) {
    RECT rc;
    rc.lf = x;
    rc.tp = y;
    rc.rt = x + wd - 1;
    rc.bt = y + ht - 1;
    df_msg_send(wnd, DRAWBOX, (PARAM)&rc, 0);
}

void df_pictbox_draw_bar(WINDOW wnd, enum VectTypes vt, int x, int y, int len, int hv) {
    RECT rc = PictureRect(x, y, len, hv);
    df_msg_send(wnd, DRAWBAR, (PARAM)&rc, (PARAM)vt);
}
