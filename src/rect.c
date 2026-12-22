/* ------------- rect.c --------------- */

#include "dflat.h"

 /* --- Produce the vector end points produced by the overlap
        of two other vectors --- */
static void subVector(int *v1, int *v2,
                        int t1, int t2, int o1, int o2)
{
    *v1 = *v2 = -1;
    if (df_in_range(o1, t1, t2))    {
        *v1 = o1;
        if (df_in_range(o2, t1, t2))
            *v2 = o2;
        else
            *v2 = t2;
    }
    else if (df_in_range(o2, t1, t2))    {
        *v2 = o2;
        if (df_in_range(o1, t1, t2))
            *v1 = o1;
        else
            *v1 = t1;
    }
    else if (df_in_range(t1, o1, o2))    {
        *v1 = t1;
        if (df_in_range(t2, o1, o2))
            *v2 = t2;
        else
            *v2 = o2;
    }
    else if (df_in_range(t2, o1, o2))    {
        *v2 = t2;
        if (df_in_range(t1, o1, o2))
            *v1 = t1;
        else
            *v1 = o1;
    }
}

 /* --- Return the rectangle produced by the overlap
        of two other rectangles ---- */
RECT df_rect_sub(RECT r1, RECT r2)
{
    RECT r = {0,0,0,0};
    subVector((int *) &r.lf, (int *) &r.rt,
        df_rect_left(r1), df_rect_right(r1),
        df_rect_left(r2), df_rect_right(r2));
    subVector((int *) &r.tp, (int *) &r.bt,
        df_rect_top(r1), df_rect_bottom(r1),
        df_rect_top(r2), df_rect_bottom(r2));
    if (df_rect_right(r) == -1 || df_rect_top(r) == -1)
        r.rt=
        r.lf=
        r.tp=
        r.bt= 0;
    return r;
}

/* ------- return the client rectangle of a window ------ */
RECT df_rect_client(void *wnd)
{
    RECT rc;

    /* Guard against NULL or uninitialized windows */
    if (wnd == NULL) {
        rc.lf= 0;
        rc.tp= 0;
        rc.rt= df_screen_get_width()-1;
        rc.bt= df_screen_get_height()-1;
        return rc;
    }

    rc.lf= df_window_client_left((WINDOW)wnd);
    rc.tp= df_window_client_top((WINDOW)wnd);
    rc.rt= df_window_client_right((WINDOW)wnd);
    rc.bt= df_window_client_bottom((WINDOW)wnd);
    return rc;
}

/* ----- return the rectangle relative to
            its window's screen position -------- */
RECT df_rect_relative(void *wnd, RECT rc)
{
    rc.lf-= df_window_left((WINDOW)wnd);
    rc.rt-= df_window_left((WINDOW)wnd);
    rc.tp-= df_window_top((WINDOW)wnd);
    rc.bt-= df_window_top((WINDOW)wnd);
    return rc;
}

/* ----- clip a rectangle to the parents of the window ----- */
RECT df_rect_clip(void *wnd, RECT rc)
{
    RECT sr;
    sr.lf= sr.tp= 0;
    sr.rt= df_screen_get_width()-1;
    sr.bt= df_screen_get_height()-1;
    if (!df_window_test_attrib((WINDOW)wnd, NOCLIP))
        while ((wnd = df_window_parent((WINDOW)wnd)) != NULL)
            rc = df_rect_sub(rc, df_rect_client(wnd));
    return df_rect_sub(rc, sr);
}
