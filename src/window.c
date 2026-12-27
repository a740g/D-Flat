/* ---------- window.c ------------- */

#include "dflat.h"

static DF_WindowState window_state;

DF_WindowState *df_window_state(void) {
    return &window_state;
}

static void TopLine(WINDOW, int, RECT);
static void df_window_insert_title(WINDOW, const char *);

/* --------- create a window ------------ */
WINDOW df_window_create(CLASS Class,                                                              /* class of this window       */
                        const char *ttl,                                                          /* title or NULL              */
                        int left, int top,                                                        /* upper left coordinates     */
                        int height, int width,                                                    /* dimensions                 */
                        void *extension,                                                          /* pointer to additional data */
                        WINDOW parent,                                                            /* parent of this window      */
                        int (*wndproc)(struct window *, enum messages, PARAM, PARAM), int attrib) /* window attribute           */
{
    WINDOW wnd = df_calloc(1, sizeof(struct window));
    if (wnd != NULL) {
        int base;
        /* ----- height, width = -1: fill the screen ------- */
        if (height == -1)
            height = df_screen_get_height();
        if (width == -1)
            width = df_screen_get_width();
        /* ----- coordinates -1, -1 = center the window ---- */
        if (left == -1)
            wnd->rc.lf = (df_screen_get_width() - width) / 2;
        else
            wnd->rc.lf = left;
        if (top == -1)
            wnd->rc.tp = (df_screen_get_height() - height) / 2;
        else
            wnd->rc.tp = top;
        wnd->attrib = attrib;
        /* Initialize PICTUREBOX fields */
        wnd->VectorCount = 0;
        wnd->VectorList = NULL;
        if (ttl != NULL)
            if (*ttl != '\0')
                df_window_add_attrib(wnd, HASTITLEBAR);
        if (wndproc == NULL)
            wnd->wndproc = df_class_defs()[Class].wndproc;
        else
            wnd->wndproc = wndproc;
        /* ---- derive attributes of base classes ---- */
        base = Class;
        while (base != -1) {
            df_window_add_attrib(wnd, df_class_defs()[base].attrib);
            base = df_class_defs()[base].base;
        }
        if (parent) {
            if (!df_window_test_attrib(wnd, NOCLIP)) {
                /* -- keep upper left within borders of parent - */
                wnd->rc.lf = df_max(wnd->rc.lf, df_window_client_left(parent));
                wnd->rc.tp = df_max(wnd->rc.tp, df_window_client_top(parent));
            }
        } else
            parent = df_app_state()->window;
        /* app-level windows may not be created on or above the menu
           bar, NOCLIP included (parent==NULL resolves to the app
           window above). The bar windows themselves are exempt, as
           is everything when the app has no menu bar. */
        if (parent != NULL && parent == df_app_state()->window && Class != MENUBAR && Class != STATUSBAR && df_window_test_attrib(parent, HASMENUBAR))
            wnd->rc.tp = df_max(wnd->rc.tp, df_window_client_top(parent));
        wnd->Class = Class;
        wnd->extension = extension;
        wnd->rc.rt = df_window_left(wnd) + width - 1;
        wnd->rc.bt = df_window_top(wnd) + height - 1;
        wnd->ht = height;
        wnd->wd = width;
        if (ttl != NULL)
            df_window_insert_title(wnd, ttl);
        wnd->parent = parent;
        wnd->oldcondition = wnd->condition = ISRESTORED;
        wnd->RestoredRC = wnd->rc;
        df_window_init_colors(wnd);
        df_msg_send(wnd, CREATE_WINDOW, 0, 0);
        if (df_window_is_visible(wnd))
            df_msg_send(wnd, SHOW_WINDOW, 0, 0);
    }
    return wnd;
}

/* -------- add a title to a window --------- */
void df_window_add_title(WINDOW wnd, const char *ttl) {
    df_window_insert_title(wnd, ttl);
    df_msg_send(wnd, BORDER, 0, 0);
    /* The native OS caption mirrors the application window's title
       (the only window with a NULL parent — same rule as
       OsFramedWindow in applicat.c, which sets it at CREATE_WINDOW). */
    if (df_window_parent(wnd) == NULL && df_window_class(wnd) == APPLICATION)
        df_screen_set_window_title(ttl);
}

/* ----- insert a title into a window ---------- */
static void df_window_insert_title(WINDOW wnd, const char *ttl) {
    wnd->title = df_realloc(wnd->title, strlen(ttl) + 1);
    strcpy(wnd->title, ttl);
}

/* Window-width work line, grown on demand to the actual window
   width (windows can be arbitrarily wide). */
static char *line;
static size_t line_cap;
#define ENSURE_LINE(wnd) line = df_grow_buf((void **)&line, &line_cap, (size_t)df_window_width(wnd) + 16)

/* ------ write a line to video window client area ------ */
void df_window_write_line(WINDOW wnd, char *str, int x, int y, bool pad) {
    char *cp;
    int len;
    static char *wline;
    static size_t wline_cap;

    /* content is bounded by the longer of the source string and
       the client width the padding extends to */
    wline = df_grow_buf((void **)&wline, &wline_cap, df_max(strlen(str), (size_t)df_window_client_width(wnd)) + 2);

    len = df_window_line_length(str);
    strncpy(wline, str, wline_cap - 1);
    wline[wline_cap - 1] = '\0';
    if (pad) {
        cp = wline + strlen(wline);
        while (len++ < df_window_client_width(wnd) - x && cp < wline + wline_cap - 1)
            *cp++ = ' ';
        *cp = '\0';
    }
    df_video_puts(wnd, wline, x, y);
}

RECT df_window_adjust_rectangle(WINDOW wnd, RECT rc) {
    /* -------- adjust the rectangle ------- */
    if (df_window_test_attrib(wnd, HASBORDER)) {
        if (df_rect_left(rc) == 0)
            rc.rt -= df_window_border_adj(wnd);
        else if (df_rect_left(rc) < df_rect_right(rc) && df_rect_left(rc) < df_window_width(wnd) + 1)
            rc.lf -= df_window_border_adj(wnd);
    }
    if (df_window_test_attrib(wnd, HASBORDER | HASTITLEBAR)) {
        if (df_rect_top(rc) == 0)
            --rc.bt;
        else if (df_rect_top(rc) < df_rect_bottom(rc) && df_rect_top(rc) < df_window_height(wnd) + 1)
            --rc.tp;
    }
    rc.rt = df_max(df_rect_left(rc), df_min(df_rect_right(rc), df_window_width(wnd)));
    rc.bt = df_max(df_rect_top(rc), df_min(df_rect_bottom(rc), df_window_height(wnd)));
    return rc;
}

/* -------- display a window's title --------- */
void df_window_display_title(WINDOW wnd, RECT *rcc) {
    ENSURE_LINE(wnd);
    if (df_window_title(wnd) != NULL) {
        int tlen = df_min((int)strlen(df_window_title(wnd)), df_window_width(wnd) - 2);
        int tend = df_window_width(wnd) - 3 - df_window_border_adj(wnd);
        RECT rc;

        if (rcc == NULL)
            rc = df_rect_relative(wnd, df_window_rect(wnd));
        else
            rc = *rcc;
        rc = df_window_adjust_rectangle(wnd, rc);

        if (df_msg_send(wnd, TITLE, (PARAM)rcc, 0)) {
            if (wnd == df_window_state()->focus) {
                df_video_state()->foreground = df_config()->clr[TITLEBAR][HILITE_COLOR][FG];
                df_video_state()->background = df_config()->clr[TITLEBAR][HILITE_COLOR][BG];
            } else {
                df_video_state()->foreground = df_config()->clr[TITLEBAR][STD_COLOR][FG];
                df_video_state()->background = df_config()->clr[TITLEBAR][STD_COLOR][BG];
            }
            memset(line, ' ', df_window_width(wnd));
            if (wnd->condition != ISMINIMIZED)
                strncpy(line + ((df_window_width(wnd) - 2 - tlen) / 2), wnd->title, tlen);
            if (df_window_test_attrib(wnd, CONTROLBOX))
                line[2 - df_window_border_adj(wnd)] = CONTROLBOXCHAR;
            if (df_window_test_attrib(wnd, MINMAXBOX)) {
                switch (wnd->condition) {
                case ISRESTORED:
                    if (!df_window_test_attrib(wnd, NOMAXIMIZE))
                        line[tend + 1] = MAXPOINTER;
                    if (!df_window_test_attrib(wnd, NOMINIMIZE))
                        line[tend] = MINPOINTER;
                    break;
                case ISMINIMIZED:
                    line[tend + 1] = MAXPOINTER;
                    break;
                case ISMAXIMIZED:
                    if (!df_window_test_attrib(wnd, NOMINIMIZE))
                        line[tend] = MINPOINTER;
                    line[tend + 1] = RESTOREPOINTER;
                    break;
                default:
                    break;
                }
            }
            line[df_rect_right(rc) + 1] = line[tend + 3] = '\0';
            if (wnd != df_window_state()->focus)
                df_video_state()->clip_depth++;
            df_window_write_line(wnd, line + df_rect_left(rc), df_rect_left(rc) + df_window_border_adj(wnd), 0, false);
            df_video_state()->clip_depth = 0;
        }
    }
}

#define MinTest() (wnd->condition == ISMINIMIZED) ||

#define MaxTest() (wnd->condition == ISMAXIMIZED) ||

#define NoShadow(wnd) (df_window_test_attrib(wnd, SHADOW) == 0 || MinTest() MaxTest() df_config()->mono)

/* --- display right border shadow character of a window --- */
static void shadow_char(WINDOW wnd, int y) {
    int fg = df_video_state()->foreground;
    int bg = df_video_state()->background;
    int x = df_window_width(wnd);
    int i;

    if (NoShadow(wnd))
        return;
    /* Turbo Vision style drop shadow: two cells wide on the right
       and one below, which looks square on tall text cells */
    df_video_state()->foreground = DARKGRAY;
    df_video_state()->background = BLACK;
    for (i = 0; i < 2; i++) {
        int sx = df_window_left(wnd) + x + i;
        int c = (sx >= 0 && sx < df_screen_get_width()) ? df_video_char(sx, df_window_top(wnd) + y) : ' ';
        if (c == '\0')
            c = ' ';
        df_video_putch(wnd, c, x + i, y);
    }
    df_video_state()->foreground = fg;
    df_video_state()->background = bg;
}

/* --- display the bottom border shadow line for a window -- */
static void shadowline(WINDOW wnd, RECT rc) {
    int i;
    ENSURE_LINE(wnd);
    int y = df_window_bottom(wnd) + 1;
    int fg = df_video_state()->foreground;
    int bg = df_video_state()->background;

    if (NoShadow(wnd))
        return;
    /* bottom shadow row spans window cols 2..WindowWidth+1:
       offset two from the left edge, reaching two past the right */
    for (i = 0; i <= df_window_width(wnd) + 1; i++) {
        int sx = df_window_left(wnd) + i;
        /* windows may hang off the left edge: reads outside the
           screen yield NUL, which would truncate the line string */
        line[i] = (i >= 2 && sx >= 0 && sx < df_screen_get_width()) ? df_video_char(sx, y) : ' ';
        if (line[i] == '\0')
            line[i] = ' ';
    }
    line[df_window_width(wnd) + 2] = '\0';
    df_video_state()->foreground = DARKGRAY;
    df_video_state()->background = BLACK;
    line[df_rect_right(rc) + 2] = '\0';
    if (df_rect_left(rc) < 2)
        rc.lf = 2;
    df_video_state()->clip_depth++;
    df_video_puts(wnd, line + df_rect_left(rc), df_rect_left(rc), df_window_height(wnd));
    --df_video_state()->clip_depth;
    df_video_state()->foreground = fg;
    df_video_state()->background = bg;
}

static RECT ParamRect(WINDOW wnd, RECT *rcc) {
    RECT rc;
    if (rcc == NULL) {
        rc = df_rect_relative(wnd, df_window_rect(wnd));
        if (df_window_test_attrib(wnd, SHADOW)) {
            rc.rt++;
            rc.bt++;
        }
    } else
        rc = *rcc;
    return rc;
}

void df_window_paint_shadow(WINDOW wnd) {
    int y;
    RECT rc = ParamRect(wnd, NULL);
    for (y = 1; y < df_window_height(wnd); y++)
        shadow_char(wnd, y);
    shadowline(wnd, rc);
}

static unsigned int SeCorner(WINDOW wnd, unsigned int stdse) {
    if (df_window_test_attrib(wnd, SIZEABLE) && wnd->condition == ISRESTORED)
        return SIZETOKEN;
    return stdse;
}

/* ------- display a window's border ----- */
void df_window_repaint_border(WINDOW wnd, RECT *rcc) {
    int y;
    unsigned int lin, side, ne, nw, se, sw;
    RECT rc, clrc;

    ENSURE_LINE(wnd);
    if (!df_window_test_attrib(wnd, HASBORDER))
        return;
    rc = ParamRect(wnd, rcc);
    clrc = df_window_adjust_rectangle(wnd, rc);

    if (wnd == df_window_state()->focus) {
        lin = FOCUS_LINE;
        side = FOCUS_SIDE;
        ne = FOCUS_NE;
        nw = FOCUS_NW;
        se = SeCorner(wnd, FOCUS_SE);
        sw = FOCUS_SW;
    } else {
        lin = LINE;
        side = SIDE;
        ne = NE;
        nw = NW;
        se = SeCorner(wnd, SE);
        sw = SW;
    }
    line[df_window_width(wnd)] = '\0';
    /* ---------- window title ------------ */
    if (df_window_test_attrib(wnd, HASTITLEBAR))
        if (df_rect_top(rc) == 0)
            if (df_rect_left(rc) < df_window_width(wnd) - df_window_border_adj(wnd))
                df_window_display_title(wnd, &rc);
    df_video_state()->foreground = df_window_frame_fg(wnd);
    df_video_state()->background = df_window_frame_bg(wnd);
    /* -------- top frame corners --------- */
    if (df_rect_top(rc) == 0) {
        if (df_rect_left(rc) == 0)
            df_video_putch(wnd, nw, 0, 0);
        if (df_rect_left(rc) < df_window_width(wnd)) {
            if (df_rect_right(rc) >= df_window_width(wnd) - 1)
                df_video_putch(wnd, ne, df_window_width(wnd) - 1, 0);
            TopLine(wnd, lin, clrc);
        }
    }

    /* ----------- window body ------------ */
    for (y = df_rect_top(rc); y <= df_rect_bottom(rc); y++) {
        int ch;
        if (y == 0 || y >= df_window_height(wnd) - 1)
            continue;
        if (df_rect_left(rc) == 0)
            df_video_putch(wnd, side, 0, y);
        if (df_rect_left(rc) < df_window_width(wnd) && df_rect_right(rc) >= df_window_width(wnd) - 1) {
            if (df_window_test_attrib(wnd, VSCROLLBAR))
                ch = (y == 1 ? UPSCROLLBOX : y == df_window_height(wnd) - 2 ? DOWNSCROLLBOX : y - 1 == wnd->VScrollBox ? SCROLLBOXCHAR : SCROLLBARCHAR);
            else
                ch = side;
            df_video_putch(wnd, ch, df_window_width(wnd) - 1, y);
        }
        if (df_rect_right(rc) >= df_window_width(wnd))
            shadow_char(wnd, y);
    }

    if (df_rect_top(rc) <= df_window_height(wnd) - 1 && df_rect_bottom(rc) >= df_window_height(wnd) - 1) {
        /* -------- bottom frame corners ---------- */
        if (df_rect_left(rc) == 0)
            df_video_putch(wnd, sw, 0, df_window_height(wnd) - 1);
        if (df_rect_left(rc) < df_window_width(wnd) && df_rect_right(rc) >= df_window_width(wnd) - 1)
            df_video_putch(wnd, se, df_window_width(wnd) - 1, df_window_height(wnd) - 1);

        if (wnd->StatusBar == NULL) {
            /* ----------- bottom line ------------- */
            memset(line, lin, df_window_width(wnd) - 1);
            if (df_window_test_attrib(wnd, HSCROLLBAR)) {
                line[0] = LEFTSCROLLBOX;
                line[df_window_width(wnd) - 3] = RIGHTSCROLLBOX;
                memset(line + 1, SCROLLBARCHAR, df_window_width(wnd) - 4);
                line[wnd->HScrollBox] = SCROLLBOXCHAR;
            }
            line[df_window_width(wnd) - 2] = line[df_rect_right(rc)] = '\0';
            if (df_rect_left(rc) != df_rect_right(rc) || (df_rect_left(rc) && df_rect_left(rc) < df_window_width(wnd) - 1)) {
                if (wnd != df_window_state()->focus)
                    df_video_state()->clip_depth++;
                df_window_write_line(wnd, line + (df_rect_left(clrc)), df_rect_left(clrc) + 1, df_window_height(wnd) - 1, false);
                df_video_state()->clip_depth = 0;
            }
        }
        if (df_rect_right(rc) >= df_window_width(wnd))
            shadow_char(wnd, df_window_height(wnd) - 1);
    }
    if (df_rect_bottom(rc) == df_window_height(wnd))
        /* ---------- bottom shadow ------------- */
        shadowline(wnd, rc);
}

static void TopLine(WINDOW wnd, int lin, RECT rc) {
    ENSURE_LINE(wnd);
    if (df_window_test_attrib(wnd, HASMENUBAR))
        return;
    if (df_window_test_attrib(wnd, HASTITLEBAR) && df_window_title(wnd))
        return;
    if (df_rect_left(rc) == 0) {
        rc.lf += df_window_border_adj(wnd);
        rc.rt += df_window_border_adj(wnd);
    }
    if (df_rect_right(rc) < df_window_width(wnd) - 1)
        rc.rt++;
    /* the dash run must stop before the NE corner column: with
       SHADOW, ParamRect/df_window_adjust_rectangle/BorderAdj can leave
       RectRight one past WindowWidth-1, which would pull a stale
       byte from the shared line buffer onto the corner cell */
    if (df_rect_right(rc) > df_window_width(wnd) - 1)
        rc.rt = df_window_width(wnd) - 1;

    if (df_rect_left(rc) < df_rect_right(rc)) {
        /* ----------- top line ------------- */
        memset(line, lin, df_window_width(wnd) - 1);
        if (df_window_test_attrib(wnd, CONTROLBOX)) {
            memcpy(line + 1, "   ", 3);
            *(line + 2) = CONTROLBOXCHAR;
        }
        line[df_rect_right(rc)] = '\0';
        df_window_write_line(wnd, line + df_rect_left(rc), df_rect_left(rc), 0, false);
    }
}

/* ------ clear the data space of a window -------- */
void df_window_clear(WINDOW wnd, RECT *rcc, int clrchar) {
    if (df_window_is_visible(wnd)) {
        int y;
        RECT rc = rcc ? *rcc : df_rect_relative(wnd, df_window_rect(wnd));

        ENSURE_LINE(wnd);

        int top = df_window_top_border_adj(wnd);
        int bot = df_window_height(wnd) - 1 - df_window_bottom_border_adj(wnd);

        if (df_rect_left(rc) == 0)
            rc.lf = df_window_border_adj(wnd);
        if (df_rect_right(rc) > df_window_width(wnd) - 1)
            rc.rt = df_window_width(wnd) - 1;
        df_config_set_standard(wnd);
        memset(line, clrchar, df_window_width(wnd));
        line[df_rect_right(rc) + 1] = '\0';
        for (y = df_rect_top(rc); y <= df_rect_bottom(rc); y++) {
            if (y < top || y > bot)
                continue;
            df_window_write_line(wnd, line + (df_rect_left(rc)), df_rect_left(rc), y, false);
        }
    }
}

/* ------ compute the logical line length of a window ------ */
int df_window_line_length(char *ln) {
    int len = strlen(ln);
    char *cp = ln;
    while ((cp = strchr(cp, CHANGECOLOR)) != NULL) {
        cp++;
        len -= 3;
    }
    cp = ln;
    while ((cp = strchr(cp, RESETCOLOR)) != NULL) {
        cp++;
        --len;
    }
    return len;
}

void df_window_init_colors(WINDOW wnd) {
    int fbg, col;
    int cls = df_window_class(wnd);
    /* window classes without assigned colors inherit parent's colors */
    if (df_config()->clr[cls][0][0] == 0xff && df_window_parent(wnd) != NULL)
        cls = df_window_class(df_window_parent(wnd));
    /* ---------- set the colors ---------- */
    for (fbg = 0; fbg < 2; fbg++)
        for (col = 0; col < 4; col++)
            wnd->WindowColors[col][fbg] = df_config()->clr[cls][col][fbg];
}

void df_window_put_char(WINDOW wnd, int c, int x, int y) {
    if (x < df_window_client_width(wnd) && y < df_window_client_height(wnd))
        df_video_putch(wnd, c, x + df_window_border_adj(wnd), y + df_window_top_border_adj(wnd));
}

void df_window_put_line(WINDOW wnd, void *s, int x, int y) {
    if (x < df_window_client_width(wnd) && y < df_window_client_height(wnd)) {
        if ((int)strlen(s) + x > df_window_client_width(wnd)) {
            /* truncate via a copy - the source may be read-only */
            static char *buf;
            static size_t buf_cap;
            int len = df_window_client_width(wnd) - x;
            buf = df_grow_buf((void **)&buf, &buf_cap, (size_t)len + 1);
            memcpy(buf, s, len);
            buf[len] = '\0';
            s = buf;
        }
        df_video_state()->clip_depth++;
        df_video_puts(wnd, s, x + df_window_border_adj(wnd), y + df_window_top_border_adj(wnd));
        --df_video_state()->clip_depth;
    }
}
