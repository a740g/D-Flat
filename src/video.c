/* --------------------- video.c -------------------- */

#include "dflat.h"

static DF_VideoState video_state;

DF_VideoState *df_video_state(void) {
    return &video_state;
}

/* Temporary buffer for scrolling operations (grown on demand) */
static short *temp_buffer;
static size_t temp_buffer_cap;

/* -- a window wrote cells: any SAVESELF buffer covering them may now
   hold stale pixels, so drop it and let the hide path repaint the
   true underlying windows. The writer and its ancestors are skipped:
   a window's own save holds what is under it, which its writes do
   not change, and an ancestor's save predates the writer's pixels -- */
static void InvalidateForWrite(WINDOW wnd, int x1, int y1, int x2, int y2) {
    RECT rc;
    rc.lf = x1;
    rc.tp = y1;
    rc.rt = x2;
    rc.bt = y2;
    df_window_invalidate_video_saves(rc, wnd);
}

/* -- read a rectangle of video memory into a save buffer -- */
void df_video_read_rect(RECT rc, void *bf) {
    df_mouse_hide_cursor();
    df_screen_read_rect(df_rect_top(rc), df_rect_left(rc), df_rect_bottom(rc), df_rect_right(rc), bf);
    df_mouse_show_cursor();
}

/* -- write a rectangle of video memory from a save buffer -- */
void df_video_store_rect(RECT rc, void *bf) {
    df_mouse_hide_cursor();
    df_screen_write_rect(df_rect_top(rc), df_rect_left(rc), df_rect_bottom(rc), df_rect_right(rc), bf);
    df_mouse_show_cursor();
}

/* -------- read a character of video memory ------- */
unsigned int df_video_get_char(int x, int y) {
    int c;
    df_mouse_hide_cursor();
    c = df_screen_read_char(y, x);
    df_mouse_show_cursor();
    return c;
}

/* -------- write a character of video memory ------- */
void df_video_put_char(int x, int y, int c) {
    if (x >= 0 && y >= 0 && x < df_screen_get_width() && y < df_screen_get_height()) {
        df_mouse_hide_cursor();
        df_screen_write_char(c & 0xFF, y, x, c >> 8);
        df_mouse_show_cursor();
        InvalidateForWrite(NULL, x, y, x, y);
    }
}

/* -- the application menu and status bars are always topmost: no
   window other than a bar itself may draw into its rectangle.
   x1/y1 are screen coordinates. The bars' VISIBLE flags are not
   consulted: the repaint machinery toggles them transiently while
   lapping windows are repainted (PaintUnderLappers), and the rows
   remain reserved -- */
static bool BarCovers(WINDOW wnd, int x1, int y1) {
    WINDOW app, bar;
    if (wnd == NULL || (app = df_app_state()->window) == NULL)
        return false;
    bar = app->MenuBarWnd;
    if (bar != NULL && wnd != bar && df_rect_inside(x1, y1, df_window_rect(bar)))
        return true;
    bar = app->StatusBar;
    if (bar != NULL && wnd != bar && df_rect_inside(x1, y1, df_window_rect(bar)))
        return true;
    return false;
}

/* -- true when absolute screen point (x, y) lies inside the menu or
   status bar rectangle. Unlike BarCovers this does not exclude the
   bars themselves: used for the hardware cursor, which is a
   screen-level primitive and must not appear on a bar even when the
   focused window's geometry reaches it. -- */
bool df_video_point_in_bars(int x, int y) {
    WINDOW app;
    if ((app = df_app_state()->window) == NULL)
        return false;
    if (app->MenuBarWnd != NULL && df_rect_inside(x, y, df_window_rect(app->MenuBarWnd)))
        return true;
    if (app->StatusBar != NULL && df_rect_inside(x, y, df_window_rect(app->StatusBar)))
        return true;
    return false;
}

/* -- true when absolute screen position (x, y) is a cell the
   window could actually draw into: inside the visible client
   region and not covered by a later sibling or a bar -- the same
   test df_video_char_in_view applies to drawn characters, evaluated
   at the cursor's position. wnd NULL checks only screen bounds and
   the bars. The position is never relocated: a cursor whose cell
   is not visible is hidden, not moved. -- */
bool df_video_cursor_in_view(WINDOW wnd, int x, int y) {
    if (wnd != NULL)
        return df_video_char_in_view(wnd, x - df_window_left(wnd), y - df_window_top(wnd));
    return x >= 0 && x < (int)df_screen_get_width() && y >= 0 && y < (int)df_screen_get_height() && !df_video_point_in_bars(x, y);
}

bool df_video_char_in_view(WINDOW wnd, int x, int y) {
    WINDOW nwnd = df_window_next_sibling(wnd);
    WINDOW pwnd;
    RECT rc;
    int x1 = df_window_left(wnd) + x;
    int y1 = df_window_top(wnd) + y;

    if (!df_window_test_attrib(wnd, VISIBLE))
        return false;
    if (BarCovers(wnd, x1, y1))
        return false;
    if (!df_window_test_attrib(wnd, NOCLIP)) {
        WINDOW wnd1 = df_window_parent(wnd);
        while (wnd1 != NULL) {
            /* --- clip character to parent's borders -- */
            if (!df_window_test_attrib(wnd1, VISIBLE))
                return false;
            if (!df_rect_inside(x1, y1, df_rect_client(wnd1)))
                return false;
            wnd1 = df_window_parent(wnd1);
        }
    }
    while (nwnd != NULL) {
        if (!df_window_is_hidden(nwnd) /* && !df_window_is_ancestor(wnd, nwnd) */) {
            rc = df_window_rect(nwnd);
            if (df_window_test_attrib(nwnd, SHADOW)) {
                /* stepped drop shadow: two columns right of the
                   rows below the top, one row below offset two
                   from the left edge */
                if (((x1 == rc.rt + 1 || x1 == rc.rt + 2) && y1 > rc.tp && y1 <= rc.bt) || (y1 == rc.bt + 1 && x1 >= rc.lf + 2 && x1 <= rc.rt + 2))
                    return false;
            }
            if (!df_window_test_attrib(nwnd, NOCLIP)) {
                pwnd = nwnd;
                while (df_window_parent(pwnd)) {
                    pwnd = df_window_parent(pwnd);
                    rc = df_rect_sub(rc, df_rect_client(pwnd));
                }
            }
            if (df_rect_inside(x1, y1, rc))
                return false;
        }
        nwnd = df_window_next_sibling(nwnd);
    }
    return (x1 >= 0 && y1 >= 0 && x1 < df_screen_get_width() && y1 < df_screen_get_height());
}

/* -------- write a character to a window ------- */
void df_video_putch(WINDOW wnd, int c, int x, int y) {
    if (df_video_char_in_view(wnd, x, y)) {
        int ch = (c & 255) | (df_video_color(df_video_state()->foreground, df_video_state()->background) << 8);
        int xc = df_window_left(wnd) + x;
        int yc = df_window_top(wnd) + y;
        df_mouse_hide_cursor();
        df_screen_write_char(ch & 0xFF, yc, xc, ch >> 8);
        df_mouse_show_cursor();
        InvalidateForWrite(wnd, xc, yc, xc, yc);
    }
}

/* ------- write a string to a window ---------- */
void df_video_puts(WINDOW wnd, void *s, int x, int y) {
    int x1 = df_window_left(wnd) + x;
    int x2 = x1;
    int y1 = df_window_top(wnd) + y;
    if (x1 < df_screen_get_width() && y1 < df_screen_get_height() && df_window_is_visible(wnd)) {
        static short *ln;
        static size_t ln_cap;
        short *cp1;
        unsigned char *str = s;
        int fg = df_video_state()->foreground;
        int bg = df_video_state()->background;
        int len;
        int off = 0;
        /* the expanded cell count never exceeds the source byte
           count, so strlen(str)+1 cells always suffices */
        ln = df_grow_buf((void **)&ln, &ln_cap, (strlen((char *)str) + 1) * sizeof(short));
        cp1 = ln;
        while (*str) {
            if (*str == CHANGECOLOR) {
                str++;
                df_video_state()->foreground = (*str++) & 0x7f;
                df_video_state()->background = (*str++) & 0x7f;
                continue;
            }
            if (*str == RESETCOLOR) {
                df_video_state()->foreground = fg & 0x7f;
                df_video_state()->background = bg & 0x7f;
                str++;
                continue;
            }
            if (*str == ('\t' | 0x80) || *str == ('\f' | 0x80))
                *cp1 = ' ' | (df_video_color(df_video_state()->foreground, df_video_state()->background) << 8);
            else
                *cp1 = (*str & 255) | (df_video_color(df_video_state()->foreground, df_video_state()->background) << 8);
            if ((df_video_state()->clip_depth && !df_video_char_in_view(wnd, x, y)) || BarCovers(wnd, x2, y1))
                *cp1 = df_screen_read_char(y1, x2);
            cp1++;
            str++;
            x++;
            x2++;
        }
        df_video_state()->foreground = fg;
        df_video_state()->background = bg;
        len = (int)(cp1 - ln);
        if (x1 + len > df_screen_get_width())
            len = df_screen_get_width() - x1;

        if (!df_video_state()->clip_depth && !df_window_test_attrib(wnd, NOCLIP)) {
            /* -- clip the line to within ancestor windows -- */
            RECT rc = df_window_rect(wnd);
            WINDOW nwnd = df_window_parent(wnd);
            while (len > 0 && nwnd != NULL) {
                if (!df_window_is_visible(nwnd)) {
                    len = 0;
                    break;
                }
                rc = df_rect_sub(rc, df_rect_client(nwnd));
                nwnd = df_window_parent(nwnd);
            }
            while (len > 0 && !df_rect_inside(x1 + off, y1, rc)) {
                off++;
                --len;
            }
            if (len > 0) {
                x2 = x1 + off + len - 1;
                while (len && !df_rect_inside(x2, y1, rc)) {
                    --x2;
                    --len;
                }
            }
        }
        if (len > 0) {
            df_mouse_hide_cursor();
            /* Write characters one by one using VGA emulation */
            for (int i = 0; i < len; i++) {
                df_screen_write_char(ln[off + i] & 0xFF, y1, x1 + off + i, (ln[off + i] >> 8) & 0xFF);
            }
            df_mouse_show_cursor();
            InvalidateForWrite(wnd, x1 + off, y1, x1 + off + len - 1, y1);
        }
    }
}

/* --------- scroll the window. d: 1 = up, 0 = dn ---------- */
void df_video_scroll_window(WINDOW wnd, RECT rc, int d) {
    int top = df_rect_top(rc);
    int bottom = df_rect_bottom(rc);
    int left = df_rect_left(rc);
    int right = df_rect_right(rc);
    int width = right - left + 1;
    int i;

    /* the menu and status bars are always topmost: keep scroll
       regions out of their rows */
    {
        WINDOW app = df_app_state()->window;
        WINDOW bars[2];
        int nb = 0, bi;
        if (app != NULL) {
            if (app->MenuBarWnd != NULL)
                bars[nb++] = app->MenuBarWnd;
            if (app->StatusBar != NULL)
                bars[nb++] = app->StatusBar;
        }
        for (bi = 0; bi < nb; bi++) {
            RECT sbrc = df_window_rect(bars[bi]);
            if (bars[bi] == wnd || top > df_rect_bottom(sbrc) || bottom < df_rect_top(sbrc))
                continue;
            if (df_rect_top(sbrc) <= top)
                top = df_rect_bottom(sbrc) + 1;
            else
                bottom = df_rect_top(sbrc) - 1;
            if (top > bottom)
                return;
        }
    }

    df_mouse_hide_cursor();

    temp_buffer = df_grow_buf((void **)&temp_buffer, &temp_buffer_cap, (size_t)width * sizeof(short));

    if (d) { /* Scroll up */
        /* Move each line up by 1 */
        for (i = top; i < bottom; i++) {
            df_screen_read_rect(i + 1, left, i + 1, right, temp_buffer);
            df_screen_write_rect(i, left, i, right, temp_buffer);
        }
        /* Clear the bottom line */
        for (i = left; i <= right; i++) {
            df_screen_write_char(' ', bottom, i, df_video_color(df_video_state()->foreground, df_video_state()->background));
        }
    } else { /* Scroll down */
        /* Move each line down by 1 */
        for (i = bottom; i > top; i--) {
            df_screen_read_rect(i - 1, left, i - 1, right, temp_buffer);
            df_screen_write_rect(i, left, i, right, temp_buffer);
        }
        /* Clear the top line */
        for (i = left; i <= right; i++) {
            df_screen_write_char(' ', top, i, df_video_color(df_video_state()->foreground, df_video_state()->background));
        }
    }

    df_mouse_show_cursor();
    InvalidateForWrite(wnd, left, top, right, bottom);
}
