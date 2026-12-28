/* ------------- textbox.c ------------ */

#include "dflat.h"

static void ComputeWindowTop(WINDOW);
static void ComputeWindowLeft(WINDOW);
static int ComputeVScrollBox(WINDOW);
static int ComputeHScrollBox(WINDOW);
static void MoveScrollBox(WINDOW, int);
static char *GetTextLine(WINDOW, int);
static void df_textbox_clear_pointers(WINDOW);

static DF_TextBoxState text_state;

DF_TextBoxState *df_textbox_state(void) {
    return &text_state;
}

/* ------------ ADDTEXT Message -------------- */
static bool AddTextMsg(WINDOW wnd, char *txt) {
    /* --- append text to the textbox's buffer --- */
    unsigned adln = strlen(txt);
    if (wnd->text != NULL) {
        /* ---- appending to existing text ---- */
        unsigned txln = strlen(wnd->text);
        if (txln + adln > wnd->textlen) {
            wnd->text = df_realloc(wnd->text, txln + adln + 3);
            wnd->textlen = txln + adln + 1;
        }
    } else {
        /* ------ 1st text appended ------ */
        wnd->text = df_calloc(1, adln + 3);
        wnd->textlen = adln + 1;
    }
    wnd->TextChanged = true;
    if (wnd->text != NULL) {
        /* ---- append the text ---- */
        strcat(wnd->text, txt);
        strcat(wnd->text, "\n");
        df_textbox_build_pointers(wnd);
        return true;
    }
    return false;
}

/* ------------ DELETETEXT Message -------------- */
static void DeleteTextMsg(WINDOW wnd, int lno) {
    char *cp1 = df_window_text_line(wnd, lno);
    --wnd->wlines;
    if (lno == wnd->wlines)
        *cp1 = '\0';
    else {
        char *cp2 = df_window_text_line(wnd, lno + 1);
        memmove(cp1, cp2, strlen(cp2) + 1);
    }
    df_textbox_build_pointers(wnd);
}

/* ------------ INSERTTEXT Message -------------- */
static void InsertTextMsg(WINDOW wnd, char *txt, int lno) {
    if (AddTextMsg(wnd, txt)) {
        int len = strlen(txt) + 1;
        char *cp2 = df_window_text_line(wnd, lno);
        char *cp1 = cp2 + len;
        memmove(cp1, cp2, strlen(cp2) - len);
        strcpy(cp2, txt);
        *(cp2 + len - 1) = '\n';
        df_textbox_build_pointers(wnd);
        wnd->TextChanged = true;
    }
}

/* ------------ SETTEXT Message -------------- */
static void SetTextMsg(WINDOW wnd, char *txt) {
    /* -- assign new text value to textbox buffer -- */
    unsigned int len = strlen(txt) + 1;
    df_msg_send(wnd, CLEARTEXT, 0, 0);
    wnd->textlen = len;
    wnd->text = df_realloc(wnd->text, len + 2);
    wnd->text[len] = '\0';
    strcpy(wnd->text, txt);
    df_textbox_build_pointers(wnd);
}

/* ------------ CLEARTEXT Message -------------- */
static void ClearTextMsg(WINDOW wnd) {
    /* ----- clear text from textbox ----- */
    if (wnd->text != NULL)
        free(wnd->text);
    wnd->text = NULL;
    wnd->textlen = 0;
    wnd->wlines = 0;
    wnd->textwidth = 0;
    wnd->wtop = wnd->wleft = 0;
    df_window_clear_text_block(wnd);
    df_textbox_clear_pointers(wnd);
}

/* ------------ KEYBOARD Message -------------- */
static int KeyboardMsg(WINDOW wnd, PARAM p1) {
    switch ((int)p1) {
    case UP:
        return df_msg_send(wnd, SCROLL, false, 0);
    case DN:
        return df_msg_send(wnd, SCROLL, true, 0);
    case FWD:
        return df_msg_send(wnd, HORIZSCROLL, true, 0);
    case BS:
        return df_msg_send(wnd, HORIZSCROLL, false, 0);
    case PGUP:
        return df_msg_send(wnd, SCROLLPAGE, false, 0);
    case PGDN:
        return df_msg_send(wnd, SCROLLPAGE, true, 0);
    case CTRL_PGUP:
        return df_msg_send(wnd, HORIZPAGE, false, 0);
    case CTRL_PGDN:
        return df_msg_send(wnd, HORIZPAGE, true, 0);
    case HOME:
        return df_msg_send(wnd, SCROLLDOC, true, 0);
    case END:
        return df_msg_send(wnd, SCROLLDOC, false, 0);
    default:
        break;
    }
    return false;
}

/* ------------ LEFT_BUTTON Message -------------- */
static int LeftButtonMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    int mx = (int)p1 - df_window_left(wnd);
    int my = (int)p2 - df_window_top(wnd);
    if (df_window_test_attrib(wnd, VSCROLLBAR) && mx == df_window_width(wnd) - 1) {
        /* -------- in the right border ------- */
        if (my == 0 || my == df_window_client_height(wnd) + 1)
            /* --- above or below the scroll bar --- */
            return false;
        if (my == 1)
            /* -------- top scroll button --------- */
            return df_msg_send(wnd, SCROLL, false, 0);
        if (my == df_window_client_height(wnd))
            /* -------- bottom scroll button --------- */
            return df_msg_send(wnd, SCROLL, true, 0);
        /* ---------- in the scroll bar ----------- */
        if (!df_textbox_state()->vsliding && my - 1 == wnd->VScrollBox) {
            RECT rc;
            df_textbox_state()->vsliding = true;
            rc.lf = rc.rt = df_window_right(wnd);
            rc.tp = df_window_top(wnd) + 2;
            rc.bt = df_window_bottom(wnd) - 2;
            df_msg_send(NULL, MOUSE_TRAVEL, (PARAM)&rc, 0);
            return true;
        }
        if (my - 1 < wnd->VScrollBox)
            return df_msg_send(wnd, SCROLLPAGE, false, 0);
        if (my - 1 > wnd->VScrollBox)
            return df_msg_send(wnd, SCROLLPAGE, true, 0);
    }
    if (df_window_test_attrib(wnd, HSCROLLBAR) && my == df_window_height(wnd) - 1) {
        /* -------- in the bottom border ------- */
        if (mx == 0 || mx == df_window_client_width(wnd) + 1)
            /* ------  outside the scroll bar ---- */
            return false;
        if (mx == 1)
            return df_msg_send(wnd, HORIZSCROLL, false, 0);
        if (mx == df_window_width(wnd) - 2)
            return df_msg_send(wnd, HORIZSCROLL, true, 0);
        if (!df_textbox_state()->hsliding && mx - 1 == wnd->HScrollBox) {
            /* --- hit the scroll box --- */
            RECT rc;
            rc.lf = df_window_left(wnd) + 2;
            rc.rt = df_window_right(wnd) - 2;
            rc.tp = rc.bt = df_window_bottom(wnd);
            /* - keep the mouse in the scroll bar - */
            df_msg_send(NULL, MOUSE_TRAVEL, (PARAM)&rc, 0);
            df_textbox_state()->hsliding = true;
            return true;
        }
        if (mx - 1 < wnd->HScrollBox)
            return df_msg_send(wnd, HORIZPAGE, false, 0);
        if (mx - 1 > wnd->HScrollBox)
            return df_msg_send(wnd, HORIZPAGE, true, 0);
    }
    return false;
}

/* ------------ MOUSE_MOVED Message -------------- */
static bool MouseMovedMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    int mx = (int)p1 - df_window_left(wnd);
    int my = (int)p2 - df_window_top(wnd);
    if (df_textbox_state()->vsliding) {
        /* ---- dragging the vertical scroll box --- */
        if (my - 1 != wnd->VScrollBox) {
            df_video_state()->foreground = df_window_frame_fg(wnd);
            df_video_state()->background = df_window_frame_bg(wnd);
            df_video_putch(wnd, SCROLLBARCHAR, df_window_width(wnd) - 1, wnd->VScrollBox + 1);
            wnd->VScrollBox = my - 1;
            df_video_putch(wnd, SCROLLBOXCHAR, df_window_width(wnd) - 1, my);
            /* scroll the content with the thumb */
            {
                int otop = wnd->wtop;
                ComputeWindowTop(wnd);
                if (wnd->wtop != otop && df_window_is_visible(wnd))
                    df_msg_send(wnd, PAINT, 0, 0);
            }
        }
        return true;
    }
    if (df_textbox_state()->hsliding) {
        /* --- dragging the horizontal scroll box --- */
        if (mx - 1 != wnd->HScrollBox) {
            df_video_state()->foreground = df_window_frame_fg(wnd);
            df_video_state()->background = df_window_frame_bg(wnd);
            df_video_putch(wnd, SCROLLBARCHAR, wnd->HScrollBox + 1, df_window_height(wnd) - 1);
            wnd->HScrollBox = mx - 1;
            df_video_putch(wnd, SCROLLBOXCHAR, mx, df_window_height(wnd) - 1);
            /* scroll the content with the thumb */
            {
                int oleft = wnd->wleft;
                ComputeWindowLeft(wnd);
                if (wnd->wleft != oleft && df_window_is_visible(wnd))
                    df_msg_send(wnd, PAINT, 0, 0);
            }
        }
        return true;
    }
    return false;
}

/* ------------ BUTTON_RELEASED Message -------------- */
static void ButtonReleasedMsg(WINDOW wnd) {
    if (df_textbox_state()->hsliding || df_textbox_state()->vsliding) {
        /* release the mouse ouside the scroll bar */
        df_msg_send(NULL, MOUSE_TRAVEL, 0, 0);
        df_textbox_state()->vsliding ? ComputeWindowTop(wnd) : ComputeWindowLeft(wnd);
        /* clear the slide state before painting so PaintMsg
           recomputes the scroll box canonically and snaps the
           thumb to its true position */
        df_textbox_state()->vsliding = df_textbox_state()->hsliding = false;
        df_msg_send(wnd, PAINT, 0, 0);
        df_msg_send(wnd, KEYBOARD_CURSOR, 0, 0);
    }
}

/* ------------ SCROLL Message -------------- */
static bool ScrollMsg(WINDOW wnd, PARAM p1) {
    /* ---- vertical scroll one line ---- */
    if (p1) {
        /* ----- scroll one line up ----- */
        if (wnd->wtop + df_window_client_height(wnd) >= wnd->wlines)
            return false;
        wnd->wtop++;
    } else {
        /* ----- scroll one line down ----- */
        if (wnd->wtop == 0)
            return false;
        --wnd->wtop;
    }
    if (df_window_is_visible(wnd)) {
        RECT rc;
        rc = df_rect_clip(wnd, df_rect_client(wnd));
        if (df_rect_valid(rc)) {
            /* ---- scroll the window ----- */
            if (wnd != df_window_state()->focus)
                df_msg_send(wnd, PAINT, 0, 0);
            else {
                df_video_scroll_window(wnd, rc, (int)p1);
                if (!(int)p1)
                    /* -- write top line (down) -- */
                    df_textbox_write_line(wnd, NULL, wnd->wtop, false);
                else {
                    /* -- write bottom line (up) -- */
                    int y = df_rect_bottom(rc) - df_window_client_top(wnd);
                    df_textbox_write_line(wnd, NULL, wnd->wtop + y, false);
                }
            }
        }
        /* ---- reset the scroll box ---- */
        if (df_window_test_attrib(wnd, VSCROLLBAR)) {
            int vscrollbox = ComputeVScrollBox(wnd);
            if (vscrollbox != wnd->VScrollBox)
                MoveScrollBox(wnd, vscrollbox);
        }
    }
    return true;
}

/* ------------ HORIZSCROLL Message -------------- */
static bool HorizScrollMsg(WINDOW wnd, PARAM p1) {
    /* --- horizontal scroll one column --- */
    if (p1) {
        /* --- scroll left --- */
        if (wnd->wleft + df_window_client_width(wnd) - 1 >= wnd->textwidth)
            return false;
        wnd->wleft++;
    } else {
        /* --- scroll right --- */
        if (wnd->wleft == 0)
            return false;
        --wnd->wleft;
    }
    df_msg_send(wnd, PAINT, 0, 0);
    return true;
}

/* ------------  SCROLLPAGE Message -------------- */
static void ScrollPageMsg(WINDOW wnd, PARAM p1) {
    /* --- vertical scroll one page --- */
    if ((int)p1 == false) {
        /* ---- page up ---- */
        if (wnd->wtop)
            wnd->wtop -= df_window_client_height(wnd);
    } else {
        /* ---- page down ---- */
        if (wnd->wtop + df_window_client_height(wnd) < wnd->wlines) {
            wnd->wtop += df_window_client_height(wnd);
            if (wnd->wtop > wnd->wlines - df_window_client_height(wnd))
                wnd->wtop = wnd->wlines - df_window_client_height(wnd);
        }
    }
    if (wnd->wtop < 0)
        wnd->wtop = 0;
    df_msg_send(wnd, PAINT, 0, 0);
}

/* ------------ HORIZSCROLLPAGE Message -------------- */
static void HorizScrollPageMsg(WINDOW wnd, PARAM p1) {
    /* --- horizontal scroll one page --- */
    if ((int)p1 == false)
        /* ---- page left ----- */
        wnd->wleft -= df_window_client_width(wnd);
    else {
        /* ---- page right ----- */
        wnd->wleft += df_window_client_width(wnd);
        if (wnd->wleft > wnd->textwidth - df_window_client_width(wnd))
            wnd->wleft = wnd->textwidth - df_window_client_width(wnd);
    }
    if (wnd->wleft < 0)
        wnd->wleft = 0;
    df_msg_send(wnd, PAINT, 0, 0);
}

/* ------------ MOUSE_SCROLL Message -------------- */
static bool MouseScrollMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    /* wheel deltas arrive as whole text lines: +v scrolls down,
       +h scrolls right. Each line rides the same SCROLL/HORIZSCROLL
       messages the arrow keys and scrollbar buttons use, so scroll
       limits are enforced there; the message is declined only when
       nothing at all could scroll so df_msg_send can bubble it to
       a scrollable ancestor */
    bool handled = false;
    int dv = (int)p1;
    int dh = (int)p2;
    while (dv > 0) {
        if (df_msg_send(wnd, SCROLL, true, 0))
            handled = true;
        dv--;
    }
    while (dv < 0) {
        if (df_msg_send(wnd, SCROLL, false, 0))
            handled = true;
        dv++;
    }
    while (dh > 0) {
        if (df_msg_send(wnd, HORIZSCROLL, true, 0))
            handled = true;
        dh--;
    }
    while (dh < 0) {
        if (df_msg_send(wnd, HORIZSCROLL, false, 0))
            handled = true;
        dh++;
    }
    return handled;
}

/* ------------ SCROLLDOC Message -------------- */
static void ScrollDocMsg(WINDOW wnd, PARAM p1) {
    /* --- scroll to beginning or end of document --- */
    if ((int)p1)
        wnd->wtop = wnd->wleft = 0;
    else if (wnd->wtop + df_window_client_height(wnd) < wnd->wlines) {
        wnd->wtop = wnd->wlines - df_window_client_height(wnd);
        wnd->wleft = 0;
    }
    df_msg_send(wnd, PAINT, 0, 0);
}

/* ------------ PAINT Message -------------- */
static void PaintMsg(WINDOW wnd, PARAM p1, PARAM p2) {
    (void)p2;
    /* ------ paint the client area ----- */
    RECT rc, rcc;
    int y;
    static char *blankline;
    static size_t blankline_cap;

    /* ----- build the rectangle to paint ----- */
    if ((RECT *)p1 == NULL)
        rc = df_rect_relative(wnd, df_window_rect(wnd));
    else
        rc = *(RECT *)p1;
    if (df_window_test_attrib(wnd, HASBORDER) && df_rect_right(rc) >= df_window_width(wnd) - df_window_border_adj(wnd)) {
        if (df_rect_left(rc) >= df_window_width(wnd) - df_window_border_adj(wnd))
            return;
        rc.rt = df_window_width(wnd) - 1 - df_window_border_adj(wnd);
    }
    rcc = df_window_adjust_rectangle(wnd, rc);

    /* full repaints (p2 == true, e.g. SHOW_WINDOW) of a non-focused
       window must still clip against windows above it in z-order:
       paint order alone does not protect them when they repaint
       outside the show cascade (e.g. after a MOVE/SIZE) */
    if (wnd != df_window_state()->focus)
        df_video_state()->clip_depth++;

    /* ----- blank line for padding ----- */
    blankline = df_grow_buf((void **)&blankline, &blankline_cap, (size_t)df_rect_right(rcc) + 2);
    memset(blankline, ' ', (size_t)df_rect_right(rcc) + 1);
    blankline[df_rect_right(rcc) + 1] = '\0';

    /* ------- each line within rectangle ------ */
    for (y = df_rect_top(rc); y <= df_rect_bottom(rc); y++) {
        int yy;
        /* ---- test outside of Client area ---- */
        if (df_window_test_attrib(wnd, HASBORDER | HASTITLEBAR)) {
            if (y < df_window_top_border_adj(wnd))
                continue;
            if (y > df_window_height(wnd) - 2)
                continue;
        }
        yy = y - df_window_top_border_adj(wnd);
        if (yy < wnd->wlines - wnd->wtop)
            /* ---- paint a text line ---- */
            df_textbox_write_line(wnd, &rc, yy + wnd->wtop, false);
        else {
            /* ---- paint a blank line ---- */
            df_config_set_standard(wnd);
            df_window_write_line(wnd, blankline + df_rect_left(rcc), df_rect_left(rcc) + df_window_border_adj(wnd), y, false);
        }
    }
    /* ------- position the scroll box ------- */
    /* during a thumb drag the scroll box position is the input
       (it drives wtop/wleft), so don't recompute it from the text
       origin - that would snap the thumb away from the mouse */
    if (!(df_textbox_state()->vsliding || df_textbox_state()->hsliding) && df_window_test_attrib(wnd, VSCROLLBAR | HSCROLLBAR)) {
        int hscrollbox = ComputeHScrollBox(wnd);
        int vscrollbox = ComputeVScrollBox(wnd);
        if (hscrollbox != wnd->HScrollBox || vscrollbox != wnd->VScrollBox) {
            wnd->HScrollBox = hscrollbox;
            wnd->VScrollBox = vscrollbox;
            df_msg_send(wnd, BORDER, p1, 0);
        }
    }
    if (wnd != df_window_state()->focus)
        --df_video_state()->clip_depth;
}

/* ------------ CLOSE_WINDOW Message -------------- */
static void CloseWindowMsg(WINDOW wnd) {
    /* a window closing mid-drag must not leave the slide state
       or mouse travel clamped for whatever comes next */
    df_textbox_state()->vsliding = df_textbox_state()->hsliding = false;
    df_msg_send(NULL, MOUSE_TRAVEL, 0, 0);
    df_msg_send(wnd, CLEARTEXT, 0, 0);
    if (wnd->TextPointers != NULL) {
        free(wnd->TextPointers);
        wnd->TextPointers = NULL;
    }
}

/* ----------- TEXTBOX Message-processing Module ----------- */
int df_textbox_wndproc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2) {
    switch (msg) {
    case CREATE_WINDOW:
        wnd->HScrollBox = wnd->VScrollBox = 1;
        df_textbox_clear_pointers(wnd);
        break;
    case ADDTEXT:
        return AddTextMsg(wnd, (char *)p1);
    case DELETETEXT:
        DeleteTextMsg(wnd, (int)p1);
        return true;
    case INSERTTEXT:
        InsertTextMsg(wnd, (char *)p1, (int)p2);
        return true;
    case SETTEXT:
        SetTextMsg(wnd, (char *)p1);
        return true;
    case CLEARTEXT:
        ClearTextMsg(wnd);
        break;
    case KEYBOARD:
        if (df_window_state()->moving || df_window_state()->sizing)
            break;
        if (KeyboardMsg(wnd, p1))
            return true;
        break;
    case LEFT_BUTTON:
        if (df_window_state()->sizing || df_window_state()->moving)
            return false;
        if (LeftButtonMsg(wnd, p1, p2))
            return true;
        break;
    case MOUSE_MOVED:
        if (MouseMovedMsg(wnd, p1, p2))
            return true;
        break;
    case BUTTON_RELEASED:
        ButtonReleasedMsg(wnd);
        break;
    case SCROLL:
        return ScrollMsg(wnd, p1);
    case HORIZSCROLL:
        return HorizScrollMsg(wnd, p1);
    case SCROLLPAGE:
        ScrollPageMsg(wnd, p1);
        return true;
    case HORIZPAGE:
        HorizScrollPageMsg(wnd, p1);
        return true;
    case SCROLLDOC:
        ScrollDocMsg(wnd, p1);
        return true;
    case MOUSE_SCROLL:
        return MouseScrollMsg(wnd, p1, p2);
    case PAINT:
        if (df_window_is_visible(wnd)) {
            PaintMsg(wnd, p1, p2);
            return false;
        }
        break;
    case CLOSE_WINDOW:
        CloseWindowMsg(wnd);
        break;
    default:
        break;
    }
    return df_window_base_wndproc(TEXTBOX, wnd, msg, p1, p2);
}

/* ------ compute the vertical scroll box position from
                   the text pointers --------- */
static int ComputeVScrollBox(WINDOW wnd) {
    int pagelen = wnd->wlines - df_window_client_height(wnd);
    int vscrollbox;

    /* linear map: thumb cell -> scroll offset, inverse of
       ComputeWindowTop. Thumb positions run 1..ClientHeight-2 */
    if (pagelen < 1 || df_window_client_height(wnd) - 2 < 1)
        vscrollbox = 1;
    else if (wnd->wtop >= pagelen)
        vscrollbox = df_window_client_height(wnd) - 2;
    else {
        int denom = df_window_client_height(wnd) - 3;
        if (denom < 1)
            denom = 1;
        vscrollbox = 1 + (wnd->wtop * denom + pagelen / 2) / pagelen;
        if (vscrollbox > df_window_client_height(wnd) - 2)
            vscrollbox = df_window_client_height(wnd) - 2;
    }
    return vscrollbox;
}

/* ---- compute top text line from scroll box position ---- */
static void ComputeWindowTop(WINDOW wnd) {
    int pagelen = wnd->wlines - df_window_client_height(wnd);

    /* linear map: thumb cell -> scroll offset. Thumb positions run
       1..ClientHeight-2, so ClientHeight-3 intervals span the whole
       document - each cell moves ~pagelen/(ClientHeight-3) lines */
    if (pagelen < 1)
        wnd->wtop = 0;
    else if (wnd->VScrollBox <= 0)
        wnd->wtop = 0;
    else if (wnd->VScrollBox >= df_window_client_height(wnd) - 2)
        wnd->wtop = pagelen;
    else {
        int denom = df_window_client_height(wnd) - 3;
        if (denom < 1)
            denom = 1;
        wnd->wtop = ((wnd->VScrollBox - 1) * pagelen + denom / 2) / denom;
        if (wnd->wtop > pagelen)
            wnd->wtop = pagelen;
    }
    if (wnd->wtop + df_window_client_height(wnd) > wnd->wlines)
        wnd->wtop = pagelen;
    if (wnd->wtop < 0)
        wnd->wtop = 0;
}

/* ------ compute the horizontal scroll box position from
                   the text pointers --------- */
static int ComputeHScrollBox(WINDOW wnd) {
    int pagewidth = wnd->textwidth - df_window_client_width(wnd);
    int hscrollbox;

    /* linear map, inverse of ComputeWindowLeft */
    if (pagewidth < 1 || df_window_client_width(wnd) - 2 < 1)
        hscrollbox = 1;
    else if (wnd->wleft >= pagewidth)
        hscrollbox = df_window_client_width(wnd) - 2;
    else {
        int denom = df_window_client_width(wnd) - 3;
        if (denom < 1)
            denom = 1;
        hscrollbox = 1 + (wnd->wleft * denom + pagewidth / 2) / pagewidth;
        if (hscrollbox > df_window_client_width(wnd) - 2)
            hscrollbox = df_window_client_width(wnd) - 2;
    }
    return hscrollbox;
}

/* ---- compute left column from scroll box position ---- */
static void ComputeWindowLeft(WINDOW wnd) {
    int pagewidth = wnd->textwidth - df_window_client_width(wnd);

    /* linear map, inverse of ComputeHScrollBox */
    if (pagewidth < 1)
        wnd->wleft = 0;
    else if (wnd->HScrollBox <= 0)
        wnd->wleft = 0;
    else if (wnd->HScrollBox >= df_window_client_width(wnd) - 2)
        wnd->wleft = pagewidth;
    else {
        int denom = df_window_client_width(wnd) - 3;
        if (denom < 1)
            denom = 1;
        wnd->wleft = ((wnd->HScrollBox - 1) * pagewidth + denom / 2) / denom;
        if (wnd->wleft > pagewidth)
            wnd->wleft = pagewidth;
    }
    if (wnd->wleft < 0)
        wnd->wleft = 0;
}

/* ----- get the text to a specified line ----- */
static char *GetTextLine(WINDOW wnd, int selection) {
    char *line;
    int len = 0;
    char *cp, *cp1;
    cp = cp1 = df_window_text_line(wnd, selection);
    while (*cp && *cp != '\n') {
        len++;
        cp++;
    }
    line = df_malloc(len + 7);
    memmove(line, cp1, len);
    line[len] = '\0';
    return line;
}

/* ------- write a line of text to a textbox window ------- */
void df_textbox_write_line(WINDOW wnd, RECT *rcc, int y, bool reverse) {
    int len = 0;
    int dif = 0;
    static char *line;
    static size_t line_cap;
    RECT rc;
    char *lp, *svlp;
    int lnlen;
    int i;
    bool trunc = false;

    /* ------ make sure y is inside the window ----- */
    if (y < wnd->wtop || y >= wnd->wtop + df_window_client_height(wnd))
        return;

    /* ---- build the retangle within which can write ---- */
    if (rcc == NULL) {
        rc = df_rect_relative(wnd, df_window_rect(wnd));
        if (df_window_test_attrib(wnd, HASBORDER) && df_rect_right(rc) >= df_window_width(wnd) - df_window_border_adj(wnd))
            rc.rt = df_window_width(wnd) - 1 - df_window_border_adj(wnd);
    } else
        rc = *rcc;

    /* ----- make sure rectangle is within window ------ */
    if (df_rect_left(rc) >= df_window_width(wnd) - 1)
        return;
    if (df_rect_right(rc) == 0)
        return;
    rc = df_window_adjust_rectangle(wnd, rc);
    if (y - wnd->wtop < df_rect_top(rc) || y - wnd->wtop > df_rect_bottom(rc))
        return;

    /* --- get the text and length of the text line --- */
    lp = svlp = GetTextLine(wnd, y);
    if (svlp == NULL)
        return;
    lnlen = df_window_line_length(lp);

    if (wnd->protect) {
        char *pp = lp;
        while (*pp) {
            if (isprint(*pp))
                *pp = '*';
            pp++;
        }
    }

    /* -------- insert block color change controls ------- */
    if (df_window_text_block_marked(wnd)) {
        int bbl = wnd->BlkBegLine;
        int bel = wnd->BlkEndLine;
        int bbc = wnd->BlkBegCol;
        int bec = wnd->BlkEndCol;
        int by = y;

        /* ----- put lowest marker first ----- */
        if (bbl > bel) {
            df_swap(&bbl, &bel);
            df_swap(&bbc, &bec);
        }
        if (bbl == bel && bbc > bec)
            df_swap(&bbc, &bec);

        if (by >= bbl && by <= bel) {
            /* ------ the block includes this line ----- */
            int blkbeg = 0;
            int blkend = lnlen;
            if (!(by > bbl && by < bel)) {
                /* --- the entire line is not in the block -- */
                if (by == bbl)
                    /* ---- the block begins on this line --- */
                    blkbeg = bbc;
                if (by == bel)
                    /* ---- the block ends on this line ---- */
                    blkend = bec;
            }
            if (blkend == 0 && lnlen == 0) {
                strcpy(lp, " ");
                blkend++;
            }
            /* ----- insert the reset color token ----- */
            memmove(lp + blkend + 1, lp + blkend, strlen(lp + blkend) + 1);
            lp[blkend] = RESETCOLOR;
            /* ----- insert the change color token ----- */
            memmove(lp + blkbeg + 3, lp + blkbeg, strlen(lp + blkbeg) + 1);
            lp[blkbeg] = CHANGECOLOR;
            /* ----- insert the color tokens ----- */
            df_config_set_reverse(wnd);
            lp[blkbeg + 1] = df_video_state()->foreground | 0x80;
            lp[blkbeg + 2] = df_video_state()->background | 0x80;
            lnlen += 4;
        }
    }
    /* - make sure left margin doesn't overlap color change - */
    for (i = 0; i < wnd->wleft + 3; i++) {
        if (*(lp + i) == '\0')
            break;
        if (*(unsigned char *)(lp + i) == RESETCOLOR)
            break;
    }
    if (*(lp + i) && i < wnd->wleft + 3) {
        if (wnd->wleft + 4 > lnlen)
            trunc = true;
        else
            lp += 4;
    } else {
        /* --- it does, shift the color change over --- */
        for (i = 0; i < wnd->wleft; i++) {
            if (*(lp + i) == '\0')
                break;
            if (*(unsigned char *)(lp + i) == CHANGECOLOR) {
                *(lp + wnd->wleft + 2) = *(lp + i + 2);
                *(lp + wnd->wleft + 1) = *(lp + i + 1);
                *(lp + wnd->wleft) = *(lp + i);
                break;
            }
        }
    }
    /* ------ build the line to display --------
       worst case: df_rect_width(rc) padding plus 'dif' trailing bytes
       after the visible line; strlen(lp) bounds dif */
    line = df_grow_buf((void **)&line, &line_cap, (size_t)df_rect_width(rc) + strlen((char *)lp) + 66);
    if (!trunc) {
        if (lnlen < wnd->wleft)
            lnlen = 0;
        else
            lp += wnd->wleft;
        if (lnlen > df_rect_left(rc)) {
            /* ---- the line exceeds the rectangle ---- */
            int ct = df_rect_left(rc);
            char *initlp = lp;
            /* --- point to end of clipped line --- */
            while (ct) {
                if (*(unsigned char *)lp == CHANGECOLOR)
                    lp += 3;
                else if (*(unsigned char *)lp == RESETCOLOR)
                    lp++;
                else
                    lp++, --ct;
            }
            if (df_rect_left(rc)) {
                char *lpp = lp;
                while (*lpp) {
                    if (*(unsigned char *)lpp == CHANGECOLOR)
                        break;
                    if (*(unsigned char *)lpp == RESETCOLOR) {
                        lpp = lp;
                        while (lpp >= initlp) {
                            if (*(unsigned char *)lpp == CHANGECOLOR) {
                                lp -= 3;
                                memmove(lp, lpp, 3);
                                break;
                            }
                            --lpp;
                        }
                        break;
                    }
                    lpp++;
                }
            }
            lnlen = df_window_line_length(lp);
            len = df_min(lnlen, df_rect_width(rc));
            dif = strlen(lp) - lnlen;
            len += dif;
            if (len > 0)
                strncpy((char *)line, (char *)lp, len);
        }
    }
    /* -------- pad the line --------- */
    while (len < df_rect_width(rc) + dif)
        line[len++] = ' ';
    line[len] = '\0';
    dif = 0;
    /* ------ establish the line's main color ----- */
    if (reverse) {
        char *cp = line;
        df_config_set_reverse(wnd);
        while ((cp = strchr(cp, CHANGECOLOR)) != NULL) {
            cp += 2;
            *cp++ = df_video_state()->background | 0x80;
        }
        if (*(unsigned char *)line == CHANGECOLOR)
            dif = 3;
    } else
        df_config_set_standard(wnd);
    /* ------- display the line -------- */
    df_window_write_line(wnd, line + dif, df_rect_left(rc) + df_window_border_adj(wnd), y - wnd->wtop + df_window_top_border_adj(wnd), false);
    free(svlp);
}

void df_textbox_mark_block(WINDOW wnd, int BegLine, int BegCol, int EndLine, int EndCol) {
    wnd->BlkBegLine = BegLine;
    wnd->BlkEndLine = EndLine;
    wnd->BlkBegCol = BegCol;
    wnd->BlkEndCol = EndCol;
}

/* ----- clear and initialize text line pointer array ----- */
static void df_textbox_clear_pointers(WINDOW wnd) {
    wnd->TextPointers = df_realloc(wnd->TextPointers, sizeof(int));
    wnd->TextPointerCap = 1;
    *(wnd->TextPointers) = 0;
}

/* ---- build array of pointers to text lines ----
   TextPointers grows geometrically (doubling) via TextPointerCap;
   the only limit is available memory. */
void df_textbox_build_pointers(WINDOW wnd) {
    char *cp = (char *)wnd->text, *cp1;
    unsigned int off;
    wnd->textwidth = wnd->wlines = 0;
    while (*cp) {
        if (wnd->wlines == wnd->TextPointerCap) {
            wnd->TextPointerCap = wnd->TextPointerCap ? wnd->TextPointerCap * 2 : 16;
            wnd->TextPointers = df_realloc(wnd->TextPointers, (size_t)wnd->TextPointerCap * sizeof(int));
        }
        off = (unsigned int)(cp - (char *)wnd->text);
        *((wnd->TextPointers) + wnd->wlines) = off;
        wnd->wlines++;
        cp1 = cp;
        while (*cp && *cp != '\n')
            cp++;
        wnd->textwidth = df_max(wnd->textwidth, (int)(cp - cp1));
        if (*cp)
            cp++;
    }
    /* ---- hysteresis shrink ----
       TextPointers and wnd->text keep their peak capacity after large
       deletions. Reclaim when capacity exceeds ~4x live demand (64KB
       floor); the 4x headroom prevents realloc thrash on edits. The
       trailing NULs preserve the editbox buffer invariant
       (alloc == textlen+2, guard bytes at textlen-1..textlen+1). */
    if (wnd->wlines < wnd->TextPointerCap / 4 && wnd->TextPointerCap > 256) {
        int ncap = wnd->wlines * 2;
        if (ncap < 16)
            ncap = 16;
        wnd->TextPointers = df_realloc(wnd->TextPointers, (size_t)ncap * sizeof(int));
        wnd->TextPointerCap = ncap;
    }
    if (wnd->text != NULL) {
        size_t content = strlen((char *)wnd->text);
        if (wnd->textlen > 65536 && content + 2 < wnd->textlen / 4 && content < 0x3fffffff) {
            unsigned int nlen = (unsigned int)(content + 2) * 2;
            if (nlen < 256)
                nlen = 256;
            wnd->text = df_realloc(wnd->text, (size_t)nlen + 2);
            wnd->textlen = nlen;
            wnd->text[nlen - 1] = '\0';
            wnd->text[nlen] = '\0';
            wnd->text[nlen + 1] = '\0';
        }
    }
}

static void MoveScrollBox(WINDOW wnd, int vscrollbox) {
    df_video_state()->foreground = df_window_frame_fg(wnd);
    df_video_state()->background = df_window_frame_bg(wnd);
    df_video_putch(wnd, SCROLLBARCHAR, df_window_width(wnd) - 1, wnd->VScrollBox + 1);
    df_video_putch(wnd, SCROLLBOXCHAR, df_window_width(wnd) - 1, vscrollbox + 1);
    wnd->VScrollBox = vscrollbox;
}

int df_textbox_line_number(WINDOW wnd, char *lp) {
    int lineno;
    char *cp;
    for (lineno = 0; lineno < wnd->wlines; lineno++) {
        cp = (char *)wnd->text + *((wnd->TextPointers) + lineno);
        if (cp == lp)
            return lineno;
        if (cp > lp)
            break;
    }
    return lineno - 1;
}
